/* m68k_opt.c - 68000 code generation: the specialised code of the primitives, on the virtual
 * stack (src/gen/vgen.c): the operands where they are, a register or a constant (an immediate,
 * or an absolute address), and comparisons left in the flags for the branch that follows.
 * v_prim returns 0 when it has nothing better than the generic code (m68k_prim.c). */
#include "m68k.h"

const char *inv_cc(const char *cc)
{
    static const char *const pairs[][2] = {
        { "eq", "ne" }, { "lt", "ge" }, { "gt", "le" }, { "cs", "cc" }, { "hi", "ls" }, { "mi", "pl" }, { "vs", "vc" },
    };
    size_t i;
    for (i = 0; i < sizeof pairs / sizeof pairs[0]; i++) {
        if (!strcmp(cc, pairs[i][0])) return pairs[i][1];
        if (!strcmp(cc, pairs[i][1])) return pairs[i][0];
    }
    return "eq";
}

const char *opnd(M *m, Item *it)
{
    static Buf t[3];                            /* the last three stay valid */
    static int n;
    Buf *o = &t[n++ % 3];
    o->n = 0;
    if (it->kind == IT_REG) buf_printf(o, "d%d", it->r);
    else buf_printf(o, "#%s", val_expr(m, it->v));
    return o->s;
}

/* an absolute address, as an operand */
static const char *addr(M *m, Item *it)
{
    static Buf t[2];
    static int n;
    Buf *o = &t[n++ & 1];
    o->n = 0;
    buf_puts(o, val_expr(m, it->v));
    return o->s;
}

static void swap_top2(void) { Item t = vs[nvs - 1]; vs[nvs - 1] = vs[nvs - 2]; vs[nvs - 2] = t; }

/* a commutative operation of two registers works in the one that is D7 alone, where the result
 * is needed next (a call, a flush) */
static void target_tos(void)
{
    Item *a = top(1), *b = top(0);
    if (a->kind == IT_REG && b->kind == IT_REG && b->r == TOS && a->r != TOS && refs(TOS) == 1) swap_top2();
}

/* dR += n */
static void add_n(M *m, int r, int32_t n)
{
    if (n >= 1 && n <= 8) ins(m, "addq.l  #%d,d%d", (int)n, r);
    else if (n >= -8 && n <= -1) ins(m, "subq.l  #%d,d%d", (int)-n, r);
    else if (n) ins(m, "add.l   #%ld,d%d", (long)n, r);
}

/* dR shifted by k (1..31) with op (lsl, lsr, asr) */
static void shift_k(M *m, const char *op, int r, int k)
{
    if (k <= 8) ins(m, "%s.l   #%d,d%d", op, k, r);
    else { ins(m, "moveq   #%d,d0", k); ins(m, "%s.l   d0,d%d", op, r); }
}

/* ---------------------------------------------------------------- arithmetic and logic */

static int v_add(M *m, int neg)
{
    Item *a, *b;
    int r;
    if (!fill(m, 2)) return 0;
    if (!neg && top(1)->kind == IT_CONST && top(0)->kind != IT_CONST) swap_top2();
    if (!neg) target_tos();
    a = top(1); b = top(0);
    if (b->kind == IT_CONST && !b->v.sym) {
        int32_t n = (int32_t)cell_of(neg ? -(long)num(b) : num(b));
        if (a->kind == IT_CONST) { a->v.n = cell_of(a->v.n + n); vdrop(); return 1; }     /* an address + n */
        r = own_any(m, 1);
        if (r < 0) return 0;
        add_n(m, r, n);
        vdrop();
        return 1;
    }
    r = own_any(m, 1);
    if (r < 0) return 0;
    ins(m, "%-7s %s,d%d", neg ? "sub.l" : "add.l", opnd(m, top(0)), r);
    vdrop();
    return 1;
}

static int v_logic(M *m, Prim p)
{
    const char *op = p == P_AND ? "and.l" : p == P_OR ? "or.l" : "eor.l";
    int r;
    if (!fill(m, 2)) return 0;
    if (top(1)->kind == IT_CONST && top(0)->kind != IT_CONST) swap_top2();
    target_tos();
    if (is_num(top(0))) {
        int32_t n = num(top(0));
        if ((p == P_AND && n == -1) || (p != P_AND && n == 0)) { vdrop(); return 1; }
    }
    r = own_any(m, 1);
    if (r < 0) return 0;
    ins(m, "%-7s %s,d%d", op, opnd(m, top(0)), r);
    vdrop();
    return 1;
}

/* the condition of a OP b after "cmp b,a" (the flags of a - b), and after "cmp a,b" (swapped) */
static const char *cmp_cc(Prim p, int swapped)
{
    switch (p) {
    case P_EQ: return "eq";
    case P_NE: return "ne";
    case P_LT: return swapped ? "gt" : "lt";
    case P_GT: return swapped ? "lt" : "gt";
    case P_ULT: return swapped ? "hi" : "cs";
    case P_UGT: return swapped ? "cs" : "hi";
    default: return NULL;
    }
}

static int v_compare(M *m, Prim p)
{
    Item *a, *b;
    const char *cc;
    if (p == P_ZEQ || p == P_ZNE || p == P_ZLT || p == P_ZGT) {
        if (!fill(m, 1)) return 0;
        if (top(0)->kind == IT_COND) {
            if (p == P_ZEQ) { top(0)->cc = inv_cc(top(0)->cc); return 1; }
            if (p == P_ZNE) return 1;
            materialize(m);
        }
        if (top(0)->kind != IT_REG) return 0;
        ins(m, "tst.l   d%d", top(0)->r);
        vdrop();
        vpush_cond(p == P_ZEQ ? "eq" : p == P_ZNE ? "ne" : p == P_ZLT ? "mi" : "gt");
        return 1;
    }
    if (!fill(m, 2)) return 0;
    a = top(1); b = top(0);
    if (b->kind == IT_REG || a->kind != IT_REG) {
        if (a->kind == IT_CONST && b->kind == IT_REG) {         /* cmp #a,b: swapped */
            cc = cmp_cc(p, 1);
            ins(m, "cmp.l   %s,d%d", opnd(m, a), b->r);
            vdrop(); vdrop();
            vpush_cond(cc);
            return 1;
        }
        if (a->kind != IT_REG && own_any(m, 1) < 0) return 0;
        a = top(1); b = top(0);
    }
    cc = cmp_cc(p, 0);
    if (is_num(b) && num(b) == 0) ins(m, "tst.l   d%d", a->r);
    else ins(m, "cmp.l   %s,d%d", opnd(m, b), a->r);
    vdrop(); vdrop();
    vpush_cond(cc);
    return 1;
}

static int v_unary(M *m, Prim p)
{
    int r, k;
    if (!fill(m, 1)) return 0;
    if (top(0)->kind == IT_COND) {
        if (p == P_INVERT) { top(0)->cc = inv_cc(top(0)->cc); return 1; }
        materialize(m);
    }
    switch (p) {
    case P_INC: case P_DEC: case P_INC2: case P_DEC2: case P_CELLPLUS: case P_CHARPLUS: {
        int n = p == P_INC || p == P_CHARPLUS ? 1 : p == P_DEC ? -1 : p == P_DEC2 ? -2 : p == P_CELLPLUS ? 4 : 2;
        if (top(0)->kind == IT_CONST) { top(0)->v.n = cell_of(top(0)->v.n + n); return 1; }
        r = own_any(m, 0);
        if (r < 0) return 0;
        add_n(m, r, n);
        return 1;
    }
    case P_CHARS: return 1;
    case P_ALIGNED:
        r = own_any(m, 0);
        if (r < 0) return 0;
        if (cpu->align > 1) { ins(m, "addq.l  #%d,d%d", cpu->align - 1, r); ins(m, "and.l   #%d,d%d", -cpu->align, r); }
        return 1;
    default: break;
    }
    r = own_any(m, 0);
    if (r < 0) return 0;
    switch (p) {
    case P_TWOSTAR: ins(m, "add.l   d%d,d%d", r, r); return 1;
    case P_CELLS: ins(m, "lsl.l   #2,d%d", r); return 1;
    case P_TWOSLASH: ins(m, "asr.l   #1,d%d", r); return 1;
    case P_NEGATE: ins(m, "neg.l   d%d", r); return 1;
    case P_INVERT: ins(m, "not.l   d%d", r); return 1;
    case P_ABS:
        k = newk(m);
        ins(m, "tst.l   d%d", r); bk(m, "pl", k); ins(m, "neg.l   d%d", r); klabel(m, k);
        return 1;
    default: return 0;
    }
}

/* MAX MIN UMAX UMIN: keep a when cc holds after cmp b,a */
static int v_keep_if(M *m, const char *cc)
{
    int r, k;
    if (!fill(m, 2)) return 0;
    r = own_any(m, 1);
    if (r < 0) return 0;
    k = newk(m);
    ins(m, "cmp.l   %s,d%d", opnd(m, top(0)), r);
    bk(m, cc, k);
    ins(m, "move.l  %s,d%d", opnd(m, top(0)), r);
    klabel(m, k);
    vdrop();
    return 1;
}

/* x * c with a constant c = mm * 2^t (mm odd, with at most 3 more bits set) by shifts and
 * additions, instead of rt_mul */
static int v_star(M *m)
{
    uint32_t c;
    int t = 0, b, k, adds = 0, r;
    if (!fill(m, 2)) return 0;
    if (is_num(top(1)) && !is_num(top(0))) swap_top2();
    if (!is_num(top(0)) || top(1)->kind == IT_CONST) return 0;
    c = (uint32_t)num(top(0));
    if (c < 2 || c > 0xFFFF) return 0;
    while (!(c & 1)) { c >>= 1; t++; }
    for (b = 0; c >> (b + 1); b++) ;                /* the top bit of c */
    for (k = 0; k < b; k++) if (c >> k & 1) adds++;
    if (adds > 3) return 0;
    r = own_any(m, 1);
    if (r < 0) return 0;
    vdrop();
    if (b) ins(m, "move.l  d%d,d1", r);
    for (k = b - 1; k >= 0; k--) {
        ins(m, "add.l   d%d,d%d", r, r);
        if (c >> k & 1) ins(m, "add.l   d1,d%d", r);
    }
    if (t) shift_k(m, "lsl", r, t);
    return 1;
}

/* dR = dR / 2^k, rounded toward zero (an arithmetic shift rounds down: a negative n gets
 * 2^k - 1 added first) */
static void quot_pow2(M *m, int r, int k)
{
    int j = newk(m);
    ins(m, "tst.l   d%d", r); bk(m, "pl", j);
    add_n(m, r, (int32_t)((1L << k) - 1));
    klabel(m, j);
    shift_k(m, "asr", r, k);
}

/* n / 2^k, n MOD 2^k, n 2^k /MOD for k = 1..30, without rt_slash; the remainder is
 * n - (n / 2^k) * 2^k, of n's sign */
static int v_div(M *m, Prim p)
{
    int32_t c;
    int k, r, q;
    if (!fill(m, 2) || !is_num(top(0)) || top(1)->kind == IT_CONST) return 0;
    c = num(top(0));
    for (k = 1; k <= 30 && c != (int32_t)(1L << k); k++) ;
    if (k > 30) return 0;
    r = own_any(m, 1);
    if (r < 0) return 0;
    if (p == P_SLASH) { vdrop(); quot_pow2(m, r, k); return 1; }
    q = get_free(m, 1 << r, 2);
    if (q < 0) return 0;
    r = top(1)->r;                              /* spilling may have moved the stack */
    vdrop();
    ins(m, "move.l  d%d,d%d", r, q);
    quot_pow2(m, q, k);
    ins(m, "move.l  d%d,d1", q);
    shift_k(m, "lsl", 1, k);
    ins(m, "sub.l   d1,d%d", r);                /* the remainder */
    if (p == P_SLMOD) vpush_reg(q);
    return 1;
}

/* x n LSHIFT / RSHIFT with a constant n */
static int v_shift(M *m, Prim p)
{
    uint32_t n;
    int r;
    if (!fill(m, 2) || !is_num(top(0)) || top(1)->kind == IT_CONST) return 0;
    n = (uint32_t)num(top(0));
    if (n >= 32) { vdrop(); vdrop(); vpush_const(val_num(0)); return 1; }
    r = own_any(m, 1);
    if (r < 0) return 0;
    vdrop();
    if (n) shift_k(m, p == P_LSHIFT ? "lsl" : "lsr", r, (int)n);
    return 1;
}

/* ---------------------------------------------------------------- memory and output */

static int v_fetch(M *m, int byte)
{
    int r;
    if (!fill(m, 1)) return 0;
    if (top(0)->kind == IT_CONST) {
        Item a;
        r = get_free(m, 0, 1);
        if (r < 0) return 0;
        a = *top(0);
        vdrop();
        if (byte) { ins(m, "moveq   #0,d%d", r); ins(m, "move.b  %s,d%d", addr(m, &a), r); }
        else ins(m, "move.l  %s,d%d", addr(m, &a), r);
        vpush_reg(r);
        return 1;
    }
    r = own_any(m, 0);
    if (r < 0) return 0;
    ins(m, "move.l  d%d,a0", r);
    if (byte) { ins(m, "moveq   #0,d%d", r); ins(m, "move.b  (a0),d%d", r); }
    else ins(m, "move.l  (a0),d%d", r);
    return 1;
}

/* ( x addr -- ): ! and C! */
static int v_store(M *m, int byte)
{
    Item *x, *a;
    const char *dst;
    if (!fill(m, 2)) return 0;
    x = top(1); a = top(0);
    if (byte && x->kind == IT_CONST && x->v.sym) return 0;
    if (a->kind == IT_CONST) dst = addr(m, a);
    else { ins(m, "move.l  d%d,a0", a->r); dst = "(a0)"; }
    if (byte) {
        if (x->kind == IT_CONST) ins(m, "move.b  #%d,%s", (int)(num(x) & 255), dst);
        else ins(m, "move.b  d%d,%s", x->r, dst);
    } else if (is_num(x) && num(x) == 0) ins(m, "clr.l   %s", dst);
    else ins(m, "move.l  %s,%s", opnd(m, x), dst);
    vdrop(); vdrop();
    return 1;
}

/* ( n addr -- ) */
static int v_plus_store(M *m)
{
    Item *n, *a;
    const char *dst;
    if (!fill(m, 2)) return 0;
    n = top(1); a = top(0);
    if (a->kind == IT_CONST) dst = addr(m, a);
    else { ins(m, "move.l  d%d,a0", a->r); dst = "(a0)"; }
    if (is_num(n) && num(n) >= 1 && num(n) <= 8) ins(m, "addq.l  #%d,%s", (int)num(n), dst);
    else if (is_num(n) && num(n) >= -8 && num(n) <= -1) ins(m, "subq.l  #%d,%s", (int)-num(n), dst);
    else ins(m, "add.l   %s,%s", opnd(m, n), dst);
    vdrop(); vdrop();
    return 1;
}

/* C@ at IR op i, of the byte at ea, followed by a byte test: = <> < > U< U> with 0 to 255, 0=, 0<>,
 * or IF. The byte is compared where it is, the result in the flags. */
int v_cfetch_test(M *m, Def *d, int i, const char *ea)
{
    Ir *n1 = i + 1 < d->code.n ? &d->code.a[i + 1] : NULL, *n2 = i + 2 < d->code.n ? &d->code.a[i + 2] : NULL;
    const char *cc = NULL;
    int k = 0, used = 0;
    if (!n1) return -1;
    if (n1->op == I_LIT && !n1->v.sym && n2 && n2->op == I_PRIM) {
        k = (int)cell_of(n1->v.n);
        if (k < 0 || k > 255) return -1;
        used = 2;
        cc = n2->a == P_LT ? "cs" : n2->a == P_GT ? "hi" : cmp_cc((Prim)n2->a, 0);      /* 0 to 255 */
    } else if (n1->op == I_PRIM && (n1->a == P_ZEQ || n1->a == P_ZNE)) { used = 1; cc = n1->a == P_ZEQ ? "eq" : "ne"; }
    else if (n1->op == I_0BRANCH) cc = "ne";
    if (!cc) return -1;
    if (k) ins(m, "cmp.b   #%d,%s", k, ea);
    else ins(m, "tst.b   %s", ea);               /* (C is clear: U< 0 is false, U> 0 is not 0) */
    vpush_cond(cc);
    return used;
}

/* An address base + register that the next op reads or writes: "table index + @", CELL+ ! and so
 * on, by the processor's addressing, the register unchanged. A table's address goes into A0, the
 * register is the index: 0(a0,dN.l); an offset of 16 bits: n(a0), with the register in A0. */
int v_indexed(M *m, Def *d, int i)
{
    Prim p = (Prim)d->code.a[i].a, q;
    Item *x = NULL, base, idx;
    char ea[24];
    int r, used;
    if ((p != P_PLUS && p != P_CELLPLUS) || i + 1 >= d->code.n || d->code.a[i + 1].op != I_PRIM) return 0;
    q = (Prim)d->code.a[i + 1].a;
    if (q != P_FETCH && q != P_CFETCH && q != P_STORE && q != P_CSTORE && q != P_PSTORE) return 0;
    materialize(m);
    if (p == P_CELLPLUS) {
        if (!fill(m, 1) || top(0)->kind != IT_REG) return 0;
        idx = *top(0);
        base.kind = IT_CONST; base.v = val_num(4);
    } else {
        if (!fill(m, 2)) return 0;
        if (top(1)->kind == IT_CONST) { base = *top(1); idx = *top(0); } else { base = *top(0); idx = *top(1); }
        if (base.kind != IT_CONST || idx.kind != IT_REG) return 0;
    }
    if (q != P_FETCH && q != P_CFETCH) {        /* the value under the address: it stays where it is */
        if (!fill(m, p == P_PLUS ? 3 : 2)) return 0;
        x = top(p == P_PLUS ? 2 : 1);
        if (q == P_CSTORE && x->kind == IT_CONST && x->v.sym) return 0;
        idx = *top(0);
        if (p == P_PLUS && idx.kind == IT_CONST) idx = *top(1);
    }
    vdrop();
    if (p == P_PLUS) vdrop();
    if (is_num(&base) && num(&base) >= -32768 && num(&base) <= 32767) {
        ins(m, "move.l  d%d,a0", idx.r);
        snprintf(ea, sizeof ea, "%d(a0)", (int)num(&base));
    } else {
        ins(m, "move.l  %s,a0", opnd(m, &base));
        snprintf(ea, sizeof ea, "0(a0,d%d.l)", idx.r);
    }
    m->b.skip_ops = 1;
    if (q == P_CFETCH && (used = v_cfetch_test(m, d, i + 1, ea)) >= 0) { m->b.skip_ops += used; return 1; }
    if (x) {
        x = top(0);
        if (q == P_CSTORE && x->kind == IT_CONST) {
            if (num(x) & 255) ins(m, "move.b  #%d,%s", (int)(num(x) & 255), ea); else ins(m, "clr.b   %s", ea);
        } else if (q == P_CSTORE) ins(m, "move.b  d%d,%s", x->r, ea);
        else if (q == P_STORE && is_num(x) && num(x) == 0) ins(m, "clr.l   %s", ea);
        else if (q == P_STORE) ins(m, "move.l  %s,%s", opnd(m, x), ea);
        else if (is_num(x) && num(x) >= 1 && num(x) <= 8) ins(m, "addq.l  #%d,%s", (int)num(x), ea);
        else if (is_num(x) && num(x) >= -8 && num(x) <= -1) ins(m, "subq.l  #%d,%s", (int)-num(x), ea);
        else ins(m, "add.l   %s,%s", opnd(m, x), ea);
        vdrop();
        return 1;
    }
    r = get_free(m, q == P_CFETCH ? 1 << idx.r : 0, 0);      /* (a byte's register is cleared first) */
    if (q == P_CFETCH) { ins(m, "moveq   #0,d%d", r); ins(m, "move.b  %s,d%d", ea, r); }
    else ins(m, "move.l  %s,d%d", ea, r);
    vpush_reg(r);
    return 1;
}

/* rt_emit takes the character in D0 and keeps every register: the stack stays where it is */
static int v_emit(M *m)
{
    Item *t;
    if (!fill(m, 1)) return 0;
    t = top(0);
    if (t->kind == IT_CONST) {
        if (t->v.sym) return 0;
        if (num(t) >= -128 && num(t) <= 127) ins(m, "moveq   #%d,d0", (int)num(t));
        else ins(m, "move.l  #%ld,d0", (long)num(t));
    } else ins(m, "move.l  d%d,d0", t->r);
    ins(m, "jsr     rt_emit");
    vdrop();
    return 1;
}

/* rt_typer takes the address in A0 and the length in D1, and keeps every other register but D0:
 * the operands go there from where they are, and the stack under them stays. With an
 * operand still in memory, the generic code (rt_type, on the canonical stack) is shorter. */
static int v_type(M *m)
{
    Item *a, *n;
    if (nvs < 2 || top(0)->kind == IT_COND || top(1)->kind == IT_COND) return 0;
    a = top(1); n = top(0);
    ins(m, "move.l  %s,a0", opnd(m, a));
    if (is_num(n) && num(n) >= -128 && num(n) <= 127) ins(m, "moveq   #%d,d1", (int)num(n));
    else ins(m, "move.l  %s,d1", opnd(m, n));
    ins(m, "jsr     rt_typer");
    vdrop(); vdrop();
    return 1;
}

static int push_value(Value v)
{
    if (nvs >= VS_MAX - 1) return 0;
    vpush_const(v);
    return 1;
}

/* ---------------------------------------------------------------- doubles */

/* D0= D0< S>D DABS, in registers */
static int v_double(M *m, Prim p)
{
    int k, r, s;
    if (p == P_DZEQ || p == P_DZLT) {
        int how = vg_dtest(&m->b, &p);
        if (how != 2) return how == 1 ? v_compare(m, p) : how;
        ins(m, "move.l  d%d,d0", top(1)->r); ins(m, "or.l    d%d,d0", top(0)->r);
        vdrop(); vdrop();
        vpush_cond("eq");
        return 1;
    }
    if (p == P_STOD) {
        if (!fill(m, 1) || top(0)->kind != IT_REG || nvs >= VS_MAX - 1) return 0;
        s = get_free(m, 0, 1);
        if (s < 0) return 0;
        r = top(0)->r;
        ins(m, "move.l  d%d,d%d", r, s); ins(m, "add.l   d%d,d%d", s, s); ins(m, "subx.l  d%d,d%d", s, s);
        vpush_reg(s);
        return 1;
    }
    if (m->b.p->opt_size || !fill(m, 2) || (s = own_any(m, 1)) < 0 || (r = own_any(m, 0)) < 0) return 0;
    s = top(1)->r;
    k = newk(m);
    ins(m, "tst.l   d%d", r); ins(m, "bpl.s   %s__k%d", m->b.wl, k);
    ins(m, "neg.l   d%d", s); ins(m, "negx.l  d%d", r);
    klabel(m, k);
    return 1;
}

/* ---------------------------------------------------------------- the choice */

int v_test_zero(Gen *gb)
{
    if (!nvs || top(0)->kind != IT_REG) return 0;
    gen_ins(gb, "tst.l   d%d", top(0)->r);
    vdrop();
    return 1;
}

int v_prim(M *m, Prim p)
{
    /* a pending condition can only be consumed by these; everything else needs a value */
    if (p != P_ZEQ && p != P_ZNE && p != P_INVERT && p != P_DROP) materialize(m);
    if (vg_fold(p)) return 1;
    switch (p) {
    case P_DUP: case P_DROP: case P_SWAP: case P_OVER: case P_NIP: case P_TUCK: case P_ROT:
    case P_MROT: case P_TWODUP: case P_TWODROP:
        return vg_stackop(&m->b, p);
    case P_DZEQ: case P_DZLT: case P_STOD: case P_DABS: return v_double(m, p);
    case P_PLUS: return v_add(m, 0);
    case P_MINUS: return v_add(m, 1);
    case P_AND: case P_OR: case P_XOR: return v_logic(m, p);
    case P_STAR: return v_star(m);
    case P_SLASH: case P_MOD: case P_SLMOD: return v_div(m, p);
    case P_LSHIFT: case P_RSHIFT: return v_shift(m, p);
    case P_MAX: return v_keep_if(m, "ge");
    case P_MIN: return v_keep_if(m, "le");
    case P_UMAX: return v_keep_if(m, "cc");
    case P_UMIN: return v_keep_if(m, "ls");
    case P_EQ: case P_NE: case P_LT: case P_GT: case P_ULT: case P_UGT:
    case P_ZEQ: case P_ZNE: case P_ZLT: case P_ZGT:
        return v_compare(m, p);
    case P_INC: case P_DEC: case P_INC2: case P_DEC2: case P_CELLPLUS: case P_CHARPLUS: case P_CHARS:
    case P_ALIGNED: case P_TWOSTAR: case P_CELLS: case P_TWOSLASH: case P_NEGATE: case P_INVERT: case P_ABS:
        return v_unary(m, p);
    case P_FETCH: return v_fetch(m, 0);
    case P_CFETCH: return v_fetch(m, 1);
    case P_STORE: return v_store(m, 0);
    case P_CSTORE: return v_store(m, 1);
    case P_PSTORE: return v_plus_store(m);
    case P_EMIT: return v_emit(m);
    case P_TYPE: return v_type(m);
    case P_CR: case P_SPACE: case P_PAGE:
        ins(m, "moveq   #%d,d0", p == P_CR ? 10 : p == P_SPACE ? 32 : 12);
        ins(m, "jsr     rt_emit");
        return 1;
    case P_PAD: case P_TIB: {
        int a = p == P_PAD ? m->b.p->plat->pad : m->b.p->plat->tib;
        return push_value(a ? val_num(a) : val_addr(sym_rt(m->b.p, p == P_PAD ? "rt_pad" : "rt_tib"), 0));
    }
    case P_BASE: return push_value(val_addr(sym_rt(m->b.p, "rt_base"), 0));
    default:
        return 0;
    }
}
