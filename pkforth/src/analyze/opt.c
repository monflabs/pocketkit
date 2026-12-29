/* opt.c - target-independent IR optimisation.
 *
 *   - inlining of small words (estimated size <= inline_limit bytes) and of words called
 *     only once, when they are not recursive (a word with loops or >R stays out of a
 *     recursive one, when the processor's frames are slow);
 *   - constant folding of literal operands (numbers, and address + number);
 *   - IR peepholes (SWAP DROP -> NIP, DUP DROP -> nothing, LIT 0 + -> nothing, ...);
 *   - merging of consecutive additions of constants (1+ 1+ -> LIT 2 +);
 *   - floating-point words on literal floats, computed as the machine does (fmath.c: IEEE
 *     754 single precision), unless they would throw (F>D);
 *   - BASE @ is 10 when nothing in the program can change BASE, and then the digits of a
 *     number are never letters (the remainder of a division by 10 is at most 9);
 *   - pure calls with literal inputs run at compile time (3 CUBE -> LIT 27);
 *   - static branches, unreachable code after BRANCH/EXIT, unused labels, jumps to the
 *     next instruction.
 * Fewer labels still matter: at a label the back end keeps at most two cells in registers.
 */
#include "analyze.h"
#include "../fmath.h"
#include "../cpu.h"
#include <string.h>
#include <stdlib.h>

/* ---------------------------------------------------------------- size estimate (bytes) */

static int prim_cost(Prim p)
{
    switch (p) {
    case P_FPLUS: case P_FMINUS: case P_FSTAR: case P_FSLASH: return 13;
    case P_FTRUNC: case P_FLOOR: case P_FROUND: case P_DTOF: return 9;
    case P_FTOD: return 12;
    case P_FNEGATE: return 4;
    case P_FABS: return 2;
    case P_DUP: case P_DROP: case P_SWAP: case P_NIP: case P_INC: case P_DEC: case P_TWOSTAR:
    case P_CELLS: case P_CHARPLUS: case P_CHARS: case P_ALIGNED:
        return 1;
    case P_OVER: case P_TUCK: case P_PLUS: case P_INC2: case P_DEC2: case P_CELLPLUS: case P_TWOSLASH:
    case P_CFETCH: case P_CSTORE: case P_TWODROP:
        return 2;
    case P_ROT: case P_MROT: case P_TWODUP: case P_FETCH: case P_STORE: case P_MINUS:
    case P_ZEQ: case P_ZLT: case P_ZNE: case P_EMIT: case P_CR: case P_SPACE:
        return 4;
    default:
        return 8;
    }
}

static int ir_cost(Ir *x)
{
    switch (x->op) {
    case I_LIT: return 3;
    case I_PRIM: return prim_cost((Prim)x->a);
    case I_CALL: return 3;
    case I_LABEL: case I_NOP: case I_UNLOOP: return 0;
    case I_BRANCH: case I_LEAVE: return 3;
    case I_0BRANCH: return 5;
    case I_DO: return 10;
    case I_LOOP: case I_PLOOP: return 14;
    case I_LOOPI: case I_RPUSH: case I_RPOP: case I_RFETCH: return 4;
    case I_SLIT: return 6;
    case I_EXIT: return 0;
    case I_BREAK: return 6;
    default: return 8;
    }
}

int def_cost(Def *d)
{
    int i, n = 0;
    for (i = 0; i < d->code.n; i++) n += ir_cost(&d->code.a[i]);
    return n;
}

/* ---------------------------------------------------------------- inlining */

static int has_op(Def *d, IrOp op)
{
    int i;
    for (i = 0; i < d->code.n; i++) if (d->code.a[i].op == op) return 1;
    return 0;
}

static int can_inline(Word *callee, Word *caller, int limit)
{
    Def *d = callee->def;
    if (callee->kind != W_COLON || !d || callee == caller || callee->recursive) return 0;
    if (has_op(d, I_DOES) || has_op(d, I_COMPILE) || has_op(d, I_COMPLIT) || has_op(d, I_SPECIAL)) return 0;
    {   /* a CODE block that defines a label must appear once */
        int i;
        for (i = 0; i < d->code.n; i++)
            if (d->code.a[i].op == I_CALL && d->code.a[i].w->kind == W_CODE && d->code.a[i].w->code_labels) return 0;
    }
    if (cpu->slow_frames && caller->recursive && (d->nloops || d->nslots)) return 0;
    if (def_cost(d) <= limit) return 1;
    if (callee->ncalls == 1 && !callee->xt_taken && def_cost(d) <= 400) return 1;
    return 0;
}

/* Return-stack depth (cells pushed by >R) before instruction `at`. The branches of an IF
   may each do their own R>, so the walk follows the paths: a label takes the depth of the
   jumps to it when the code before it cannot fall through. */
static int rdepth_at(Def *d, int at)
{
    int *lab = malloc(sizeof(int) * (size_t)(d->nlabels + 1)), i, r = 0, dead = 0;
    for (i = 0; i <= d->nlabels; i++) lab[i] = -1;
    for (i = 0; i < at; i++) {
        Ir *x = &d->code.a[i];
        switch (x->op) {
        case I_RPUSH: r = x->a + 1; break;
        case I_RPOP: r = x->a; break;
        case I_LABEL:
            if (dead && x->a >= 0 && x->a <= d->nlabels && lab[x->a] >= 0) r = lab[x->a];
            dead = 0;
            break;
        case I_BRANCH: case I_0BRANCH:
            if (!dead && x->a >= 0 && x->a <= d->nlabels) lab[x->a] = r;
            if (x->op == I_BRANCH) dead = 1;
            break;
        case I_DO: case I_LEAVE:
            if (!dead && x->c >= 0 && x->c <= d->nlabels) lab[x->c] = r;
            if (x->op == I_LEAVE) dead = 1;
            break;
        case I_EXIT: dead = 1; break;
        default: break;
        }
    }
    free(lab);
    return r;
}

/* An op of the callee may come from a word inlined there before: the same words, now under `to`.
 * old and new: those already made, for the ops of one copy to share them. */
typedef VEC(Inlined *) Copies;
static Inlined *inlined_under(Inlined *in, Inlined *to, Copies *old, Copies *new)
{
    Inlined *c;
    int i;
    if (!in) return to;
    for (i = 0; i < old->n; i++) if (old->a[i] == in) return new->a[i];
    c = xcalloc(1, sizeof *c);
    c->w = in->w;
    c->up = inlined_under(in->up, to, old, new);
    VEC_PUSH(*old, in);
    VEC_PUSH(*new, c);
    return c;
}

/* Replace the call at index `at` in caller by the body of callee. */
static void inline_at(Def *cd, int at, Word *callee)
{
    Def *d = callee->def;
    int lab_off = cd->nlabels, loop_off = cd->nloops, end_label, rdepth = 0, i, n = d->code.n;
    VEC(Ir) out = { 0 };
    Copies old = { 0 }, new = { 0 };
    Inlined *copy = xcalloc(1, sizeof *copy);
    copy->w = callee;
    copy->up = cd->code.a[at].in;
    rdepth = rdepth_at(cd, at);
    end_label = lab_off + d->nlabels;
    cd->nlabels = end_label + 1;
    cd->nloops += d->nloops;
    if (rdepth + d->nslots > cd->nslots) cd->nslots = rdepth + d->nslots;
    if (d->rsplit) cd->rsplit = 1;
    for (i = 0; i < at; i++) VEC_PUSH(out, cd->code.a[i]);
    for (i = 0; i < n; i++) {
        Ir x = d->code.a[i];
        x.in = inlined_under(x.in, copy, &old, &new);
        switch (x.op) {
        case I_LABEL: case I_BRANCH: case I_0BRANCH: x.a += lab_off; break;
        case I_DO: x.a += loop_off; x.c += lab_off; break;
        case I_LOOP: case I_PLOOP: x.a += loop_off; x.b += lab_off; x.c += lab_off; break;
        case I_LEAVE: case I_UNLOOP: x.a += loop_off; x.c += lab_off; break;
        case I_LOOPI: x.a += loop_off; break;
        case I_RPUSH: case I_RPOP: case I_RFETCH: x.a += rdepth; break;
        case I_EXIT:
            if (i == n - 1) { x.op = I_NOP; break; }
            x.op = I_BRANCH;
            x.a = end_label;
            break;
        default: break;
        }
        VEC_PUSH(out, x);
    }
    {
        Ir l;
        memset(&l, 0, sizeof l);
        l.op = I_LABEL;
        l.a = end_label;
        l.loc = cd->code.a[at].loc;
        l.in = cd->code.a[at].in;
        VEC_PUSH(out, l);
    }
    free(old.a);
    free(new.a);
    for (i = at + 1; i < cd->code.n; i++) VEC_PUSH(out, cd->code.a[i]);
    free(cd->code.a);
    cd->code.a = out.a;
    cd->code.n = out.n;
    cd->code.cap = out.cap;
    free(cd->labpos);
    cd->labpos = NULL;
}

/* ---------------------------------------------------------------- folding */

static int is_num(Ir *x) { return x->op == I_LIT && !x->v.sym; }
static int num(Ir *x) { return cell_of(x->v.n); }

int fold2(Prim p, Value a, Value b, Value *r)
{
    int64_t x = cell_of(a.n), y = cell_of(b.n);
    uint64_t ux = ucell_of(x), uy = ucell_of(y);
    if (p == P_PLUS) {
        if (a.sym && b.sym) return 0;
        *r = a.sym ? a : b;
        r->n = cell_of(x + y);
        return 1;
    }
    if (p == P_MINUS) {
        if (b.sym) return 0;
        *r = a;
        r->n = cell_of(x - y);
        return 1;
    }
    if (a.sym || b.sym) return 0;
    r->sym = NULL;
    switch (p) {
    case P_STAR: r->n = cell_of(x * y); return 1;
    case P_AND: r->n = cell_of(x & y); return 1;
    case P_OR: r->n = cell_of(x | y); return 1;
    case P_XOR: r->n = cell_of(x ^ y); return 1;
    case P_LSHIFT: r->n = y >= cell_bits || y < 0 ? 0 : cell_of((int64_t)(ux << y)); return 1;
    case P_RSHIFT: r->n = y >= cell_bits || y < 0 ? 0 : cell_of((int64_t)(ux >> y)); return 1;
    case P_EQ: r->n = x == y ? -1 : 0; return 1;
    case P_NE: r->n = x != y ? -1 : 0; return 1;
    case P_LT: r->n = x < y ? -1 : 0; return 1;
    case P_GT: r->n = x > y ? -1 : 0; return 1;
    case P_ULT: r->n = ux < uy ? -1 : 0; return 1;
    case P_UGT: r->n = ux > uy ? -1 : 0; return 1;
    case P_MAX: r->n = cell_of(x > y ? x : y); return 1;
    case P_MIN: r->n = cell_of(x < y ? x : y); return 1;
    case P_UMAX: r->n = cell_of((int64_t)(ux > uy ? ux : uy)); return 1;
    case P_UMIN: r->n = cell_of((int64_t)(ux < uy ? ux : uy)); return 1;
    case P_SLASH: if (!y) return 0; r->n = cell_of(x / y); return 1;
    case P_MOD: if (!y) return 0; r->n = cell_of(x % y); return 1;
    default: return 0;
    }
}

int fold1(Prim p, Value a, Value *r)
{
    int64_t x = cell_of(a.n);
    *r = a;
    switch (p) {
    case P_INC: case P_CHARPLUS: r->n = cell_of(x + 1); return 1;
    case P_DEC: r->n = cell_of(x - 1); return 1;
    case P_INC2: r->n = cell_of(x + 2); return 1;
    case P_CELLPLUS: r->n = cell_of(x + cell_bytes()); return 1;
    case P_DEC2: r->n = cell_of(x - 2); return 1;
    case P_CHARS: return 1;
    case P_ALIGNED:                 /* the data space starts aligned; other areas may not */
        if (cpu->align == 1) return 1;
        if (a.sym && a.sym->kind != SYM_DATA) return 0;
        r->n = cell_of(x + (cpu->align - (int64_t)(ucell_of(x) % (ucell)cpu->align)) % cpu->align);
        return 1;
    default: break;
    }
    if (a.sym) return 0;
    switch (p) {
    case P_NEGATE: r->n = cell_of(-x); return 1;
    case P_INVERT: r->n = cell_of(~x); return 1;
    case P_ABS: r->n = cell_of(x < 0 ? -x : x); return 1;
    case P_TWOSTAR: r->n = cell_of(x * 2); return 1;
    case P_CELLS: r->n = cell_of(x * cell_bytes()); return 1;
    case P_TWOSLASH: r->n = cell_of(x < 0 ? ~(~x >> 1) : x >> 1); return 1;
    case P_ZEQ: r->n = x == 0 ? -1 : 0; return 1;
    case P_ZNE: r->n = x != 0 ? -1 : 0; return 1;
    case P_ZLT: r->n = x < 0 ? -1 : 0; return 1;
    case P_ZGT: r->n = x > 0 ? -1 : 0; return 1;
    default: return 0;
    }
}

/* ---------------------------------------------------------------- local rewriting */

static void nop(Ir *x) { x->op = I_NOP; }

/* Remove NOPs; returns the new length. */
static void compact(Def *d)
{
    int i, j = 0;
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        if (x->op != I_NOP) { d->code.a[j++] = *x; continue; }
        /* a removed op on the same line as the previous kept op: remember its source column
         * there, so the code comment still shows the Forth words folded away */
        if (j > 0) {
            Ir *k = &d->code.a[j - 1];
            if (k->loc.file == x->loc.file && k->loc.line == x->loc.line && x->loc.col > k->loc.col) {
                int xe = x->ecol > x->loc.col ? x->ecol : x->loc.col;
                if (xe > k->ecol) k->ecol = xe;
            }
        }
    }
    d->code.n = j;
}

static int is_prim(Ir *x, Prim p) { return x->op == I_PRIM && x->a == (int)p; }

/* Does the code at a add a constant to the top of the stack? Returns the number of ops
 * (1 for 1+ 1- 2+ 2- CELL+ CHAR+, 2 for LIT n + / LIT n -) and the amount in *n. */
static int add_const(Ir *a, Ir *b, int *n)
{
    if (a->op == I_PRIM)
        switch (a->a) {
        case P_INC: case P_CHARPLUS: *n = 1; return 1;
        case P_DEC: *n = -1; return 1;
        case P_INC2: *n = 2; return 1;
        case P_CELLPLUS: *n = cell_bytes(); return 1;
        case P_DEC2: *n = -2; return 1;
        default: return 0;
        }
    if (b && is_num(a) && is_prim(b, P_PLUS)) { *n = num(a); return 2; }
    if (b && is_num(a) && is_prim(b, P_MINUS)) { *n = -num(a); return 2; }
    return 0;
}

/* A floating-point word on float operands (in[]: the cells, the top last; a float is two
 * cells of 16 bits, fmath.h); 0 if it is not one, or if it would throw (then it stays, to
 * throw at run time). */
static int foldf(Prim p, const cell *in, cell *out)
{
    uint32_t x = float_make(in[1], in[0]), r;
    switch (p) {
    case P_FPLUS: case P_FMINUS: case P_FSTAR: case P_FSLASH: {
        uint32_t r2 = float_make(in[3], in[2]);       /* r1 r2 (the top last): x is r1 */
        r = p == P_FPLUS ? f32_add(x, r2) : p == P_FMINUS ? f32_sub(x, r2) : p == P_FSTAR ? f32_mul(x, r2) : f32_div(x, r2);
        break;
    }
    case P_FTRUNC: r = f32_trunc(x); break;
    case P_FLOOR: r = f32_floor(x); break;
    case P_FROUND: r = f32_round(x); break;
    case P_FNEGATE: r = x ^ 0x80000000u; break;
    case P_FABS: r = x & 0x7FFFFFFFu; break;
    case P_DTOF: r = f32_from_i64(dcell_make(in[1], in[0])); break;
    case P_FTOD: {                  /* a double of the cell width */
        int64_t i;
        uint64_t d;
        if (f32_to_i64(x, 2 * cell_bits, &i)) return 0;
        d = (uint64_t)i;
        out[0] = dcell_lo(d);
        out[1] = dcell_hi(d);
        return 1;
    }
    default:
        return 0;
    }
    out[0] = cell_of(float_lo(r));
    out[1] = cell_of(float_hi(r));
    return 1;
}

static int peephole(Def *d)
{
    int i, changed = 0;
    for (i = 0; i < d->code.n; i++) {
        Ir *a = &d->code.a[i], *b = i + 1 < d->code.n ? a + 1 : NULL, *c = i + 2 < d->code.n ? a + 2 : NULL;
        Value r;
        if (!b) break;
        /* LIT LIT binop */
        if (c && a->op == I_LIT && b->op == I_LIT && c->op == I_PRIM && fold2((Prim)c->a, a->v, b->v, &r)) {
            a->v = r; nop(b); nop(c); changed = 1; continue;
        }
        /* floats: LIT LIT (LIT LIT) fop -> LIT LIT */
        if (b->op == I_LIT) {
            int k, n = 0;
            cell in[4], out[2];
            while (n < 4 && i + n < d->code.n && is_num(a + n)) { in[n] = cell_of(num(a + n)); n++; }
            for (k = 2; k <= n && k <= 4; k += 2)
                if (i + k < d->code.n && a[k].op == I_PRIM && prim_info[a[k].a].in == k && prim_info[a[k].a].out == 2
                    && foldf((Prim)a[k].a, in, out)) {
                    a[0].v.n = out[0]; a[1].v.n = out[1];
                    if (k == 4) { nop(a + 2); nop(a + 3); }
                    nop(a + k);
                    changed = 1;
                    break;
                }
            if (k <= n && k <= 4) continue;
        }
        /* LIT unop */
        if (a->op == I_LIT && b->op == I_PRIM && fold1((Prim)b->a, a->v, &r)) {
            a->v = r; nop(b); changed = 1; continue;
        }
        /* LIT 0 + / LIT 0 - / LIT 0 OR / LIT 0 XOR / LIT 1 * */
        if (is_num(a) && b->op == I_PRIM &&
            ((num(a) == 0 && (b->a == P_PLUS || b->a == P_MINUS || b->a == P_OR || b->a == P_XOR || b->a == P_LSHIFT
                              || b->a == P_RSHIFT)) ||
             (num(a) == 1 && (b->a == P_STAR || b->a == P_SLASH)) || (num(a) == -1 && b->a == P_AND))) {
            nop(a); nop(b); changed = 1; continue;
        }
        /* two additions of constants in a row: 1+ 1+ -> LIT 2 + ; LIT a + LIT b - -> LIT a-b + */
        {
            int n1, n2, l1 = add_const(a, b, &n1), l2;
            if (l1 && i + l1 < d->code.n) {
                Ir *e = a + l1, *f = i + l1 + 1 < d->code.n ? e + 1 : NULL;
                l2 = add_const(e, f, &n2);
                if (l2) {
                    Ir *last = l2 == 2 ? f : e;
                    cell sum = cell_of((int64_t)n1 + n2);
                    int k;
                    for (k = 0; k < l1 + l2; k++) nop(a + k);
                    if (sum) {                      /* reuse the first two slots */
                        a->op = I_LIT; a->v.sym = NULL; a->v.n = sum;
                        a[1].op = I_PRIM; a[1].a = P_PLUS;
                        a->ecol = last->loc.line == a->loc.line ? last->loc.col : a->ecol;
                        a[1].loc = a->loc;
                        a[1].in = a->in;
                    }
                    changed = 1;
                    continue;
                }
            }
        }
        /* LIT x DUP -> LIT x LIT x ; LIT a LIT b SWAP -> LIT b LIT a */
        if (a->op == I_LIT && is_prim(b, P_DUP)) { b->op = I_LIT; b->v = a->v; changed = 1; continue; }
        if (c && a->op == I_LIT && b->op == I_LIT && is_prim(c, P_SWAP)) {
            Value t = a->v; a->v = b->v; b->v = t; nop(c); changed = 1; continue;
        }
        /* LIT x DROP, DUP DROP, SWAP SWAP, OVER DROP */
        if ((a->op == I_LIT || is_prim(a, P_DUP) || is_prim(a, P_OVER)) && is_prim(b, P_DROP)) {
            nop(a); nop(b); changed = 1; continue;
        }
        if (is_prim(a, P_SWAP) && is_prim(b, P_SWAP)) { nop(a); nop(b); changed = 1; continue; }
        if (is_prim(a, P_SWAP) && is_prim(b, P_DROP)) { a->a = P_NIP; nop(b); changed = 1; continue; }
        if (is_prim(a, P_ROT) && is_prim(b, P_ROT) && c && is_prim(c, P_ROT)) { nop(a); nop(b); nop(c); changed = 1; continue; }
        if (is_prim(a, P_ROT) && is_prim(b, P_ROT)) { a->a = P_MROT; nop(b); changed = 1; continue; }
        if (is_prim(a, P_ZEQ) && is_prim(b, P_ZEQ)) { a->a = P_ZNE; nop(b); changed = 1; continue; }
        if (is_prim(a, P_ZNE) && b->op == I_0BRANCH) { nop(a); changed = 1; continue; }
        if (is_prim(a, P_INVERT) && is_prim(b, P_INVERT)) { nop(a); nop(b); changed = 1; continue; }
        if (is_prim(a, P_NEGATE) && is_prim(b, P_NEGATE)) { nop(a); nop(b); changed = 1; continue; }
        /* DUP + -> 2*,  LIT 2 * -> 2*  (the back end turns small constant additions into inc/dec) */
        if (is_prim(a, P_DUP) && is_prim(b, P_PLUS)) { a->a = P_TWOSTAR; nop(b); changed = 1; continue; }
        if (is_num(a) && is_prim(b, P_STAR) && num(a) == 2) { a->op = I_PRIM; a->a = P_TWOSTAR; nop(b); changed = 1; continue; }
        /* LIT n UM/MOD SWAP DUP LIT k >: false when k >= n - 1, as the remainder is below n */
        if (is_num(a) && num(a) > 0 && is_prim(b, P_UMSLMOD) && i + 5 < d->code.n && is_prim(a + 2, P_SWAP)
            && is_prim(a + 3, P_DUP) && is_num(a + 4) && is_prim(a + 5, P_GT) && num(a + 4) >= num(a) - 1) {
            nop(a + 3); a[4].v.n = 0; nop(a + 5); changed = 1; continue;
        }
        /* static branches */
        if (is_num(a) && b->op == I_0BRANCH) {
            if (num(a)) { nop(a); nop(b); }
            else { nop(a); b->op = I_BRANCH; }
            changed = 1;
            continue;
        }
        if (a->op == I_LIT && a->v.sym && b->op == I_0BRANCH) { nop(a); nop(b); changed = 1; continue; }
    }
    compact(d);
    return changed;
}

/* unreachable code, jumps to the next instruction, unused labels */
static int flow(Def *d)
{
    int i, changed = 0;
    char *used = xcalloc((size_t)d->nlabels + 1, 1);
    /* jumps whose target label follows immediately (only labels/NOPs between) */
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        int j;
        if (x->op != I_BRANCH) continue;
        for (j = i + 1; j < d->code.n && d->code.a[j].op == I_LABEL; j++)
            if (d->code.a[j].a == x->a) { nop(x); changed = 1; break; }
    }
    /* unreachable: after BRANCH / EXIT / LEAVE until the next label */
    for (i = 0; i < d->code.n; i++) {
        IrOp op = d->code.a[i].op;
        if (op == I_BRANCH || op == I_EXIT || op == I_LEAVE) {
            int j;
            for (j = i + 1; j < d->code.n && d->code.a[j].op != I_LABEL; j++) {
                if (d->code.a[j].op == I_NOP) continue;
                if (j == d->code.n - 1 && d->code.a[j].op == I_EXIT) break;   /* keep the final EXIT */
                nop(&d->code.a[j]);
                changed = 1;
            }
        }
    }
    /* labels used by branches / loops */
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        switch (x->op) {
        case I_BRANCH: case I_0BRANCH: used[x->a] = 1; break;
        case I_DO: used[x->c] = 1; break;
        case I_LOOP: case I_PLOOP: used[x->b] = 1; used[x->c] = 1; break;
        case I_LEAVE: used[x->c] = 1; break;
        default: break;
        }
    }
    for (i = 0; i < d->code.n; i++)
        if (d->code.a[i].op == I_LABEL && !used[d->code.a[i].a]) { nop(&d->code.a[i]); changed = 1; }
    free(used);
    compact(d);
    /* a final EXIT is always there */
    if (!d->code.n || d->code.a[d->code.n - 1].op != I_EXIT) {
        Ir e;
        memset(&e, 0, sizeof e);
        e.op = I_EXIT;
        if (d->code.n) e.loc = d->code.a[d->code.n - 1].loc;
        VEC_PUSH(d->code, e);
    }
    return changed;
}

static void simplify(Def *d)
{
    int n = 0;
    while ((peephole(d) | flow(d)) && ++n < 50) ;
    free(d->labpos);
    d->labpos = NULL;
}

/* ---------------------------------------------------------------- pure calls
 *
 * A call whose inputs are all literals is run here, at compile time, when the callee
 * turns out to be pure: it only computes on the stack (arithmetic, logic, comparisons,
 * stack shuffles, branches, DO loops, >R R>, calls to other pure words). Any other
 * operation (memory, output, EXECUTE, THROW, addresses...) makes the attempt fail and
 * the call stays. A step limit stops endless loops. The literals and the call are
 * replaced by the results: "3 CUBE" -> "LIT 27".
 */
#define PURE_STACK 64
#define PURE_STEPS 200000

typedef struct { cell st[PURE_STACK]; int sp, min, steps; } Pure;

static int p_pop(Pure *m, cell *x)
{
    if (m->sp <= 0) return 0;
    *x = m->st[--m->sp];
    if (m->sp < m->min) m->min = m->sp;
    return 1;
}

static int p_push(Pure *m, int64_t x)
{
    if (m->sp >= PURE_STACK) return 0;
    m->st[m->sp++] = cell_of(x);
    return 1;
}

static int pure_prim(Pure *m, Prim p)
{
    cell a, b, c, e;
    Value va, vb, r;
    switch (p) {
    case P_DUP: return p_pop(m, &a) && p_push(m, a) && p_push(m, a);
    case P_DROP: return p_pop(m, &a);
    case P_SWAP: return p_pop(m, &b) && p_pop(m, &a) && p_push(m, b) && p_push(m, a);
    case P_OVER: return p_pop(m, &b) && p_pop(m, &a) && p_push(m, a) && p_push(m, b) && p_push(m, a);
    case P_NIP: return p_pop(m, &b) && p_pop(m, &a) && p_push(m, b);
    case P_TUCK: return p_pop(m, &b) && p_pop(m, &a) && p_push(m, b) && p_push(m, a) && p_push(m, b);
    case P_ROT: return p_pop(m, &c) && p_pop(m, &b) && p_pop(m, &a) && p_push(m, b) && p_push(m, c) && p_push(m, a);
    case P_MROT: return p_pop(m, &c) && p_pop(m, &b) && p_pop(m, &a) && p_push(m, c) && p_push(m, a) && p_push(m, b);
    case P_QDUP: return p_pop(m, &a) && p_push(m, a) && (!a || p_push(m, a));
    case P_TWODUP: return p_pop(m, &b) && p_pop(m, &a) && p_push(m, a) && p_push(m, b) && p_push(m, a) && p_push(m, b);
    case P_TWODROP: return p_pop(m, &a) && p_pop(m, &b);
    case P_TWOSWAP:
        return p_pop(m, &e) && p_pop(m, &c) && p_pop(m, &b) && p_pop(m, &a)
            && p_push(m, c) && p_push(m, e) && p_push(m, a) && p_push(m, b);
    case P_TWOOVER:
        return p_pop(m, &e) && p_pop(m, &c) && p_pop(m, &b) && p_pop(m, &a) && p_push(m, a) && p_push(m, b)
            && p_push(m, c) && p_push(m, e) && p_push(m, a) && p_push(m, b);
    case P_WITHIN: {            /* (x - lo) u< (hi - lo) */
        ucell d1, d2;
        if (!(p_pop(m, &c) && p_pop(m, &b) && p_pop(m, &a))) return 0;
        d1 = ucell_of((int64_t)a - b); d2 = ucell_of((int64_t)c - b);
        return p_push(m, d1 < d2 ? -1 : 0);
    }
    default: break;
    }
    if (prim_info[p].out == 2 && (prim_info[p].in == 2 || prim_info[p].in == 4) && p >= P_FPLUS && p <= P_FTOD) {
        cell in[4], out[2];
        int k, n = prim_info[p].in;
        if (m->sp < n) return 0;
        for (k = 0; k < n; k++) in[k] = m->st[m->sp - n + k];
        if (!foldf(p, in, out)) return 0;
        for (k = 0; k < n; k++) p_pop(m, &a);
        return p_push(m, out[0]) && p_push(m, out[1]);
    }
    va.sym = vb.sym = NULL;
    if (prim_info[p].in == 2 && prim_info[p].out == 1) {
        if (!(p_pop(m, &b) && p_pop(m, &a))) return 0;
        va.n = a; vb.n = b;
        return fold2(p, va, vb, &r) && p_push(m, r.n);
    }
    if (prim_info[p].in == 1 && prim_info[p].out == 1) {
        if (!p_pop(m, &a)) return 0;
        va.n = a;
        return fold1(p, va, &r) && p_push(m, r.n);
    }
    return 0;
}

static int pure_run(Pure *m, Word *w, int depth)
{
    Def *d = w->def;
    cell slots[16];
    struct { cell idx, lim; } lp[16];
    int *lab, pc = 0, ok = 1, i;
    if (w->kind != W_COLON || !d || depth > 40 || d->nslots > 16 || d->nloops > 16) return 0;
    lab = xcalloc((size_t)d->nlabels + 1, sizeof(int));
    for (i = 0; i < d->code.n; i++) if (d->code.a[i].op == I_LABEL) lab[d->code.a[i].a] = i;
    while (ok && pc < d->code.n) {
        Ir *x = &d->code.a[pc++];
        cell a, b;
        if (++m->steps > PURE_STEPS) { ok = 0; break; }
        switch (x->op) {
        case I_LIT: ok = !x->v.sym && p_push(m, x->v.n); break;
        case I_PRIM: ok = pure_prim(m, (Prim)x->a); break;
        case I_CALL: ok = pure_run(m, x->w, depth + 1); break;
        case I_LABEL: case I_NOP: case I_BREAK: case I_UNLOOP: break;
        case I_BRANCH: pc = lab[x->a]; break;
        case I_0BRANCH: ok = p_pop(m, &a); if (ok && !a) pc = lab[x->a]; break;
        case I_DO:
            ok = p_pop(m, &a) && p_pop(m, &b);          /* a = index, b = limit */
            if (!ok) break;
            if (x->b && a == b) { pc = lab[x->c]; break; }
            lp[x->a].idx = a; lp[x->a].lim = b;
            break;
        case I_LOOP:
            lp[x->a].idx = cell_of((int64_t)lp[x->a].idx + 1);
            if (lp[x->a].idx != lp[x->a].lim) pc = lab[x->b];
            break;
        case I_PLOOP: {
            int dd, crossed;
            int64_t r;
            ok = p_pop(m, &a);
            if (!ok) break;
            dd = cell_of((int64_t)lp[x->a].idx - lp[x->a].lim);
            r = (int64_t)dd + a;
            crossed = a >= 0 ? (dd < 0 && r >= 0) : (dd >= 0 && r < 0);
            lp[x->a].idx = cell_of((int64_t)lp[x->a].idx + a);
            if (!crossed) pc = lab[x->b];
            break;
        }
        case I_LEAVE: pc = lab[x->c]; break;
        case I_LOOPI: ok = p_push(m, lp[x->a].idx); break;
        case I_RPUSH: ok = p_pop(m, &a); slots[x->a] = a; break;
        case I_RPOP: case I_RFETCH: ok = p_push(m, slots[x->a]); break;
        case I_EXIT: pc = d->code.n; break;
        default: ok = 0; break;
        }
    }
    free(lab);
    return ok;
}

/* Try to replace the call at index at (preceded by literals) by its results. */
static int fold_call(Def *d, int at)
{
    Ir *call = &d->code.a[at];
    Pure m;
    int k = 0, first, i, keep, nres;
    VEC(Ir) out = { 0 };
    Ir lit;
    if (call->w->kind != W_COLON || !call->w->def) return 0;
    while (k < 8 && at - k - 1 >= 0 && is_num(&d->code.a[at - k - 1])) k++;
    first = at - k;
    memset(&m, 0, sizeof m);
    for (i = 0; i < k; i++) m.st[i] = cell_of(d->code.a[first + i].v.n);
    m.sp = m.min = k;
    if (!pure_run(&m, call->w, 0)) return 0;
    keep = m.min;                                   /* literals the call never touched */
    nres = m.sp - keep;
    if (nres > 8) return 0;
    memset(&lit, 0, sizeof lit);
    lit.op = I_LIT;
    lit.loc = d->code.a[first + keep < at ? first + keep : at].loc;
    lit.in = d->code.a[first + keep < at ? first + keep : at].in;
    if (call->loc.file == lit.loc.file && call->loc.line == lit.loc.line && call->loc.col > lit.loc.col)
        lit.ecol = call->loc.col;
    for (i = 0; i < first + keep; i++) VEC_PUSH(out, d->code.a[i]);
    for (i = 0; i < nres; i++) { lit.v.n = m.st[keep + i]; VEC_PUSH(out, lit); }
    for (i = at + 1; i < d->code.n; i++) VEC_PUSH(out, d->code.a[i]);
    free(d->code.a);
    d->code.a = out.a; d->code.n = out.n; d->code.cap = out.cap;
    return 1;
}

static int fold_calls(Def *d)
{
    int i, changed = 0;
    for (i = 0; i < d->code.n; i++)
        if (d->code.a[i].op == I_CALL && fold_call(d, i)) { changed = 1; i = -1; }
    return changed;
}

/* ---------------------------------------------------------------- BASE */

static int is_base(Value v) { return v.sym && v.sym->kind == SYM_RT && !strcmp(v.sym->name, "rt_base"); }

/* BASE is 10 when the program starts. When its code only reads it (BASE @), and its address is
 * nowhere else (a literal, the data, a CODE block), it is always 10. */
static void fold_base(Program *p, Analysis *a)
{
    int i, j;
    for (i = 0; i < p->codes.n; i++) if (strstr(p->codes.a[i]->code, "rt_base")) return;
    for (i = 0; i < p->dsize; i++) if (p->dreloc[i] && p->dreloc[i]->kind == SYM_RT) return;
    for (i = 0; i < a->code.n; i++) {
        Def *d = a->code.a[i]->def;
        for (j = 0; j < d->code.n; j++) {
            Ir *x = &d->code.a[j];
            if ((x->op == I_LIT || x->op == I_SLIT) && is_base(x->v)) return;
            if (is_prim(x, P_BASE) && !(j + 1 < d->code.n && is_prim(x + 1, P_FETCH))) return;
        }
    }
    for (i = 0; i < a->code.n; i++) {
        Def *d = a->code.a[i]->def;
        for (j = 0; j < d->code.n; j++) {
            Ir *x = &d->code.a[j];
            if (!is_prim(x, P_BASE)) continue;
            memset(&x->v, 0, sizeof x->v);
            x->op = I_LIT;
            x->v.n = 10;
            x->w = NULL;
            nop(x + 1);
        }
    }
}

/* ---------------------------------------------------------------- driver */

void optimize(Program *p, Analysis *a, int inline_limit)
{
    int i, j;
    fold_base(p, a);
    for (i = 0; i < a->code.n; i++) {               /* callees are usually defined first */
        Word *w = a->code.a[i];
        Def *d = w->def;
        int budget = 200;                           /* inlined calls per word */
        simplify(d);
        for (j = 0; j < d->code.n && budget > 0; j++) {
            Ir *x = &d->code.a[j];
            if (x->op == I_CALL && can_inline(x->w, w, inline_limit)) {
                inline_at(d, j, x->w);
                j--;                                /* look at the inlined code again */
                budget--;
            }
        }
        simplify(d);
        if (fold_calls(d)) simplify(d);
    }
}
