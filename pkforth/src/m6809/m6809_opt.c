/* m6809_opt.c - 6809 code generation: the specialised code of the primitives, on the virtual
 * stack (src/gen/vgen.c). D does the arithmetic, on an operand that may be a constant, a cell of
 * memory ("addd v_x", "subd 2,x"), the cell under it on the data stack ("addd ,u++") or another
 * register, through the scratch cell zw; X and Y address memory, with the constant or D that is
 * added to them in the operand ("ldd 4,x", "ldb d,x"), and add constants or D by themselves
 * ("leax 3,x", "leax d,x"). A comparison stays in the flags for the branch that follows. v_prim
 * returns 0 when it has nothing better than the generic code (m6809_prim.c). It may take the IR
 * ops that follow (skip_ops). */
#include "m6809.h"

const char *inv_cc(const char *cc)
{
    static const char *const pairs[][2] = {
        { "eq", "ne" }, { "lt", "ge" }, { "gt", "le" }, { "lo", "hs" }, { "hi", "ls" }, { "mi", "pl" }, { "vs", "vc" },
    };
    size_t i;
    for (i = 0; i < sizeof pairs / sizeof pairs[0]; i++) {
        if (!strcmp(cc, pairs[i][0])) return pairs[i][1];
        if (!strcmp(cc, pairs[i][1])) return pairs[i][0];
    }
    return "eq";
}

static void swap_top2(void) { Item t = vs[nvs - 1]; vs[nvs - 1] = vs[nvs - 2]; vs[nvs - 2] = t; }
static int is_reg(Item *it) { return it->kind == IT_REG; }
static int in_reg(int d, int r) { return nvs > d && top(d)->kind == IT_REG && top(d)->r == r; }

/* a register that holds no item and no loop's index */
static int avail(N *g, int r) { return !refs(r) && !(g->b.reserved & BIT(r)); }

/* the items in register a are in b now */
static void rename_items(int a, int b)
{
    int i;
    for (i = 0; i < nvs; i++) if (vs[i].kind == IT_REG && vs[i].r == a) vs[i].r = b;
}

/* no item in register r: they move to another one, or to memory (the top `keep` items stay in
 * registers). 0 if that cannot be done. */
static int empty_reg(N *g, int r, int keep)
{
    int f;
    if (!refs(r)) return !(g->b.reserved & BIT(r));
    if (g->b.reserved & BIT(r)) return 0;
    f = get_free(g, BIT(r), keep);
    if (!refs(r)) return 1;                     /* spilled */
    if (f < 0) return 0;
    g->b.vops->mov(&g->b, f, r);
    rename_items(r, f);
    return 1;
}

/* the primitive that follows IR op i, or -1; is it an IF? */
static int next_prim(Def *d, int i) { return i + 1 < d->code.n && d->code.a[i + 1].op == I_PRIM ? d->code.a[i + 1].a : -1; }
static int next_branch(Def *d, int i) { return i + 1 < d->code.n && d->code.a[i + 1].op == I_0BRANCH; }

/* ---------------------------------------------------------------- operands */

static Mem mem_abs(Value v) { Mem m; m.kind = M_ABS; m.r = 0; m.v = v; return m; }
static Mem mem_at(int kind, int r) { Mem m; m.kind = kind; m.r = r; m.v = val_num(0); return m; }

/* the operand as text: its cell (part -1), or the cell's high (0) or low (1) byte */
static const char *mt(N *g, const Mem *m, int part)
{
    static Buf t[3];                            /* the last three stay valid */
    static int n;
    Buf *o = &t[n++ % 3];
    Value v = m->v;
    o->n = 0;
    if (m->kind != M_IMM && part == 1) v.n = cell_of(v.n + 1);
    switch (m->kind) {
    case M_IMM:
        if (part < 0) buf_printf(o, "#%s", val_expr(g, v));
        else if (!v.sym) buf_printf(o, "#$%02X", part ? (unsigned)(v.n & 0xFF) : (unsigned)(ucell_of(v.n) >> 8));
        else buf_printf(o, part ? "#(%s)&255" : "#(%s)/256", val_expr(g, v));
        break;
    case M_ABS: buf_puts(o, val_expr(g, v)); break;
    case M_IDX:
        if (v.sym || cell_of(v.n)) buf_puts(o, val_expr(g, v));
        buf_printf(o, ",%s", rn(m->r));
        break;
    case M_DX: buf_printf(o, "d,%s", rn(m->r)); break;
    case M_POP: buf_puts(o, part < 0 ? ",u++" : ",u+"); break;
    default: buf_puts(o, part == 1 ? "zw+1" : "zw"); break;
    }
    return o->s;
}

/* an item as an operand: a register's value goes through zw */
static Mem operand(N *g, Item *it)
{
    Mem m;
    if (it->kind == IT_CONST) { m.kind = M_IMM; m.r = 0; m.v = it->v; return m; }
    ins(g, "st%s     zw", rn(it->r));
    return mem_at(M_ZW, 0);
}

/* The two operands of an operation: one alone in D, the other in *m; both are taken from the
 * virtual stack. Returns 1 when D has the second item and *m the top one, 2 when it is the
 * contrary, 0 when that cannot be done. */
static int alu_args(N *g, Mem *m)
{
    Item *a, *b, it;
    int swapped;
    if (!nvs && !fill(g, 1)) return 0;
    if (nvs == 1 && is_reg(top(0))) {           /* the second is in memory */
        if (!own(g, 0, D)) return 0;
        if (nvs == 1) { vdrop(); *m = mem_at(M_POP, 0); return 2; }
    }
    if (!fill(g, 2)) return 0;
    a = top(1); b = top(0);
    if (is_reg(a) && is_reg(b) && a->r == b->r) {   /* a value and itself */
        ins(g, "st%s     zw", rn(a->r));
        vdrop();
        if (!own(g, 0, D)) return 0;
        vdrop();
        *m = mem_at(M_ZW, 0);
        return 1;
    }
    swapped = is_reg(b) && (!is_reg(a) || (b->r == D && a->r != D));
    if (!own(g, swapped ? 0 : 1, D) || nvs < 2) return 0;
    it = *top(swapped ? 1 : 0);
    if (!in_reg(swapped ? 0 : 1, D) || (it.kind == IT_REG && it.r == D)) return 0;
    *m = operand(g, &it);
    vdrop(); vdrop();
    return 1 + swapped;
}

/* D = D and / or / xor the operand, a byte at a time */
static void logic(N *g, int p, const Mem *m)
{
    const char *op = p == P_AND ? "and" : p == P_OR ? "or" : "eor";
    int k;
    for (k = 0; k < 2; k++) {
        const char *r = k ? "b" : "a";
        if (m->kind == M_IMM && !m->v.sym) {
            int n = k ? (int)(m->v.n & 0xFF) : (int)(ucell_of(m->v.n) >> 8);
            if (n == (p == P_AND ? 0xFF : 0)) continue;
            if (p == P_AND && n == 0) { ins(g, "clr%s", r); continue; }
            if (p == P_XOR && n == 0xFF) { ins(g, "com%s", r); continue; }
        }
        ins(g, "%s%-*s %s", op, 7 - (int)strlen(op), r, mt(g, m, k));
    }
}

/* n added to register r, into register to (r and to are both X or Y, or both D) */
static void add_n(N *g, int to, int r, int n)
{
    if (r == D) {
        if (n < 0 && n != -32768) ins(g, "subd    #%d", -n); else if (n) ins(g, "addd    #%d", n);
    } else if (n || to != r) { if (n) ins(g, "lea%s    %d,%s", rn(to), n, rn(r)); else ins(g, "lea%s    ,%s", rn(to), rn(r)); }
}

/* D shifted by k (1..15): op 'l' left, 'r' right unsigned, 'a' right signed. By 7 and more, the
 * bytes move first. */
static void shift_k(N *g, int op, int k)
{
    if (k == 7) {
        if (op == 'l') { ins(g, "lsra"); ins(g, "rorb"); ins(g, "tfr     b,a"); ins(g, "ldb     #0"); ins(g, "rorb"); }
        else {
            ins(g, "aslb"); ins(g, "rola"); ins(g, "tfr     a,b"); ins(g, "lda     #0");
            ins(g, op == 'r' ? "rola" : "sbca    #0");
        }
        return;
    }
    if (k >= 8) {
        if (op == 'l') { ins(g, "tfr     b,a"); ins(g, "clrb"); }
        else { ins(g, "tfr     a,b"); ins(g, op == 'r' ? "clra" : "sex"); }
        for (k -= 8; k > 0; k--) ins(g, op == 'l' ? "asla" : op == 'r' ? "lsrb" : "asrb");
        return;
    }
    for (; k > 0; k--) {
        if (op == 'l') { ins(g, "aslb"); ins(g, "rola"); }
        else { ins(g, op == 'r' ? "lsra" : "asra"); ins(g, "rorb"); }
    }
}

/* the condition of a OP b after a comparison of a with b, and after one of b with a (swapped) */
static const char *cmp_cc(int p, int swapped)
{
    switch (p) {
    case P_EQ: return "eq";
    case P_NE: return "ne";
    case P_LT: return swapped ? "gt" : "lt";
    case P_GT: return swapped ? "lt" : "gt";
    case P_ULT: return swapped ? "hi" : "lo";
    case P_UGT: return swapped ? "lo" : "hi";
    default: return NULL;
    }
}

/* MAX MIN UMAX UMIN: the condition, after a comparison of a with b, for a to be the result */
static const char *keep_cc(int p) { return p == P_MAX ? "ge" : p == P_MIN ? "le" : p == P_UMAX ? "hs" : p == P_UMIN ? "ls" : NULL; }

/* register r compared with an operand; when D's value is needed no more (its item is dropped by
 * the caller), a subtraction is shorter */
static void cmp_reg(N *g, int r, int dies, const char *m) { ins(g, "%s%-*s %s", r == D && dies ? "sub" : "cmp", 4, rn(r), m); }

/* ---------------------------------------------------------------- memory operands */

static int is_mem_prim(int p) { return p == P_FETCH || p == P_CFETCH || p == P_STORE || p == P_CSTORE || p == P_PSTORE; }

/* the items that primitive p of is_mem_prim takes under the address */
static int mem_args(int p) { return p == P_FETCH || p == P_CFETCH ? 0 : 1; }

static int takes_address(int p)
{
    return is_mem_prim(p) || p == P_COUNT || p == P_TWOFETCH || p == P_TWOSTORE || p == P_ON || p == P_OFF;
}

/* is what the IR op j fetches (@ C@) only tested? */
static int tested(Def *d, int j)
{
    int p = d->code.a[j].a, q = next_prim(d, j);
    return (p == P_FETCH || p == P_CFETCH) && (next_branch(d, j) || q == P_ZEQ || q == P_ZNE);
}

/* The register where the value of the IR op j is best: X for one that is an address at once, or
 * after the addition of a constant, else D */
static int prefers(Def *d, int j)
{
    int p = next_prim(d, j);
    if (takes_address(p)) return X;
    if ((p == P_INC || p == P_DEC || p == P_CELLPLUS || p == P_CHARPLUS || p == P_INC2 || p == P_DEC2 || p == P_DUP)
        && takes_address(next_prim(d, j + 1))) return X;
    if (j + 3 < d->code.n && d->code.a[j + 1].op == I_LIT && d->code.a[j + 2].op == I_PRIM && d->code.a[j + 2].a == P_PLUS
        && takes_address(next_prim(d, j + 2))) return X;
    return D;
}

/* the item on top in X or Y, to address memory: which, or -1. keep: a copy of it stays in D */
static int index_reg(N *g, int keep)
{
    int f;
    if (!nvs) {
        f = avail(g, X) ? X : avail(g, Y) ? Y : -1;
        if (f < 0) return -1;
        g->b.vops->pop(&g->b, f);
        vpush_reg(f);
        return f;
    }
    if (!is_reg(top(0))) return to_reg(g, 0, X) ? X : -1;
    if (top(0)->r != D) return top(0)->r;
    f = avail(g, X) ? X : avail(g, Y) ? Y : -1;
    if (f < 0) return to_reg(g, 0, X) ? X : -1;
    g->b.vops->mov(&g->b, f, D);                /* its other copies too: D is free for what is loaded */
    if (keep || g->keep_copies) top(0)->r = f; else rename_items(D, f);
    return f;
}

/* the item on top as an address, taken from the virtual stack; 0 if that cannot be done */
static int address(N *g, Mem *m, int keep)
{
    int r;
    if (nvs && top(0)->kind == IT_CONST) { *m = mem_abs(top(0)->v); vdrop(); return 1; }
    r = index_reg(g, keep);
    if (r < 0) return 0;
    *m = mem_at(M_IDX, r);
    vdrop();
    return 1;
}

/* the item on top into the cell m, and dropped */
static void store(N *g, const Mem *m)
{
    Item *x = top(0);
    int r;
    if (x->kind == IT_REG) { ins(g, "st%s     %s", rn(x->r), mt(g, m, -1)); vdrop(); return; }
    r = get_free(g, 0, 1);
    if (r < 0) {                                /* (Y is a loop's, X an address, D an item) */
        ins(g, "pshs    d"); ins(g, "ldd     #%s", val_expr(g, top(0)->v));
        ins(g, "std     %s", mt(g, m, -1)); ins(g, "puls    d");
    } else { g->b.vops->ld_const(&g->b, r, top(0)->v); ins(g, "st%s     %s", rn(r), mt(g, m, -1)); }
    vdrop();
}

/* a register for a value that is loaded: pref (D or X) when it is free. base: a register that
 * is locked, but free once its address is used, or -1 */
static int dest(N *g, int pref, int base, int saved)
{
    int other = pref == D ? X : D, r;
#define FREE(r) (avail(g, r) || ((r) == base && !refs(r) && !(saved & BIT(r))))
    if (FREE(pref)) return pref;
    if (pref == X && FREE(Y)) return Y;
    if (FREE(other)) return other;
    if (FREE(Y)) return Y;
#undef FREE
    r = get_free(g, 0, 0);
    return r;
}

/* The primitive p (is_mem_prim), at IR op j, on the memory operand m; its address is no longer
 * on the stack. A value that is fetched only for the operation or the test that follows is not
 * loaded: the operation takes it from memory. Returns the IR ops after j that it took. */
static int mem_op1(N *g, Def *d, int j, Prim p, Mem *m, int saved)
{
    int r, q = next_prim(d, j), base = m->kind == M_IDX && m->r <= Y ? m->r : m->kind == M_DX ? m->r : -1;
    int byte = p == P_CFETCH, lit;
    if (p == P_FETCH || p == P_CFETCH) {
        int test = next_branch(d, j) || q == P_ZEQ || q == P_ZNE;
        if (byte && test && refs(D)) { ins(g, "tst     %s", mt(g, m, -1)); vpush_cond("ne"); return 0; }
        if (test || (q == P_ZLT && !byte && next_branch(d, j + 1))) {
            r = byte ? D : dest(g, D, base, saved);
            ins(g, "ld%s     %s", byte ? "b" : rn(r), mt(g, m, -1));
            vpush_cond(q == P_ZLT ? "mi" : "ne");
            return q == P_ZLT;
        }
        if (byte && q == P_EMIT && empty_reg(g, D, 0)) {
            ins(g, "ldb     %s", mt(g, m, -1));
            call(g, "rt_emit");
            return 1;
        }
        lit = byte && j + 2 < d->code.n && d->code.a[j + 1].op == I_LIT && d->code.a[j + 2].op == I_PRIM
            && !d->code.a[j + 1].v.sym && cell_of(d->code.a[j + 1].v.n) >= 0 && cell_of(d->code.a[j + 1].v.n) <= 255;
        if (lit && cmp_cc(d->code.a[j + 2].a, 0) && empty_reg(g, D, 0)) {      /* a byte compared with a constant */
            int n = cell_of(d->code.a[j + 1].v.n), q2 = d->code.a[j + 2].a;
            ins(g, "ldb     %s", mt(g, m, -1));
            if (n || (q2 != P_EQ && q2 != P_NE)) ins(g, "cmpb    #%d", n);
            vpush_cond(cmp_cc(q2 == P_LT ? P_ULT : q2 == P_GT ? P_UGT : q2, 0));
            return 2;
        }
        if (lit && d->code.a[j + 2].a == P_AND && empty_reg(g, D, 0)) {        /* some bits of a byte */
            int q3 = next_prim(d, j + 2);
            ins(g, "ldb     %s", mt(g, m, -1));
            ins(g, "andb    #%d", (int)cell_of(d->code.a[j + 1].v.n));
            if (next_branch(d, j + 2) || q3 == P_ZEQ || q3 == P_ZNE) vpush_cond("ne");
            else { ins(g, "clra"); vpush_reg(D); }
            return 2;
        }
        /* the other operand in D, or free to go there */
        if (m->kind != M_DX && (q == P_PLUS || q == P_MINUS || q == P_AND || q == P_OR || q == P_XOR)) {
            if (!nvs && avail(g, D)) fill(g, 1);
            if (q == P_PLUS && !byte && prefers(d, j + 1) == X && nvs && is_reg(top(0)) && top(0)->r != D && refs(top(0)->r) == 1
                && !(saved & BIT(top(0)->r)) && avail(g, D)) {                  /* an address */
                r = top(0)->r;
                ins(g, "ldd     %s", mt(g, m, -1));
                ins(g, "lea%s    d,%s", rn(r), rn(r));
                return 1;
            }
            if (nvs && is_reg(top(0)) && (top(0)->r == D || avail(g, D)) && own(g, 0, D)) {
                if (byte) {
                    ins(g, "%s    %s", q == P_PLUS ? "addb" : q == P_MINUS ? "subb" : q == P_AND ? "andb" : q == P_OR ? "orb " : "eorb", mt(g, m, -1));
                    if (q == P_PLUS) ins(g, "adca    #0");
                    else if (q == P_MINUS) ins(g, "sbca    #0");
                    else if (q == P_AND) ins(g, "clra");
                } else if (q == P_PLUS || q == P_MINUS) ins(g, "%s    %s", q == P_PLUS ? "addd" : "subd", mt(g, m, -1));
                else logic(g, q, m);
                return 1;
            }
        }
        if (m->kind != M_DX && !byte && keep_cc(q)) {           /* the larger or the smaller */
            if (!nvs && avail(g, D)) fill(g, 1);
            if (nvs && is_reg(top(0)) && (top(0)->r == D || avail(g, D)) && own(g, 0, D)) {
                int k = newk(g);
                ins(g, "cmpd    %s", mt(g, m, -1));
                jk(g, keep_cc(q), k);
                ins(g, "ldd     %s", mt(g, m, -1));
                klabel(g, k);
                return 1;
            }
        }
        if (m->kind != M_DX && !byte && cmp_cc(q, 0)) {
            if (!nvs) fill(g, 1);
            if (nvs && is_reg(top(0))) {
                r = top(0)->r;
                cmp_reg(g, r, refs(r) == 1, mt(g, m, -1));
                vdrop();
                vpush_cond(cmp_cc(q, 0));
                return 1;
            }
        }
        if (byte) {
            if (!empty_reg(g, D, 0)) { flush(g); push_tos(g); nvs = 0; }
            ins(g, "ldb     %s", mt(g, m, -1));
            ins(g, "clra");
            vpush_reg(D);
            return 0;
        }
        r = dest(g, prefers(d, j), base, saved);
        ins(g, "ld%s     %s", rn(r), mt(g, m, -1));
        vpush_reg(r);
        return 0;
    }
    if (p == P_STORE) store(g, m);
    else if (p == P_CSTORE) {
        Item *x = top(0);
        if (x->kind == IT_CONST) {
            int c = num(x) & 255;
            if (!c && m->kind == M_ABS && m->v.sym && (refs(D) || g->b.p->opt_size)) ins(g, "clr     %s", mt(g, m, -1));
            else {                              /* (CLR reads the byte first: not at the address of a device) */
                int busy = refs(D);
                if (busy) ins(g, "pshs    b");
                ins(g, "ldb     #%d", c);
                ins(g, "stb     %s", mt(g, m, -1));
                if (busy) ins(g, "puls    b");
            }
        } else if (x->r == D) ins(g, "stb     %s", mt(g, m, -1));
        else if (avail(g, D)) { ins(g, "tfr     %s,d", rn(x->r)); ins(g, "stb     %s", mt(g, m, -1)); }
        else {                                  /* exchanged with what D holds, which stays there */
            int s = x->r, i;
            ins(g, "exg     d,%s", rn(s));
            ins(g, "stb     %s", mt(g, m, -1));
            if (refs(s) > 1 || saved & BIT(s) || g->b.reserved & BIT(s)) ins(g, "exg     d,%s", rn(s));
            else for (i = 0; i < nvs; i++) if (vs[i].kind == IT_REG && vs[i].r == D) vs[i].r = s;
        }
        vdrop();
    } else {                                    /* +! */
        Item *x = top(0);
        if (is_num(x) && num(x) == 1) {
            int k = newk(g);
            ins(g, "inc     %s", mt(g, m, 1)); jk(g, "ne", k); ins(g, "inc     %s", mt(g, m, 0)); klabel(g, k);
            vdrop();
        } else if (is_reg(x) && x->r != D && avail(g, D) && refs(x->r) == 1 && !(saved & BIT(x->r))) {
            r = x->r;
            ins(g, "ldd     %s", mt(g, m, -1)); ins(g, "lea%s    d,%s", rn(r), rn(r)); ins(g, "st%s     %s", rn(r), mt(g, m, -1));
            vdrop();
        } else {
            Value v = x->v;
            int k = is_reg(x) ? -1 : 0;
            if (k < 0) {
                if (!own(g, 0, D)) { ins(g, "%%push %s", rn(top(0)->r)); ins(g, "%%pop d"); }
                vdrop();
                ins(g, "addd    %s", mt(g, m, -1));
            } else {
                vdrop();
                if (!empty_reg(g, D, 0)) { flush(g); push_tos(g); nvs = 0; }
                ins(g, "ldd     %s", mt(g, m, -1));
                if (v.sym) ins(g, "addd    #%s", val_expr(g, v)); else add_n(g, D, D, (int)cell_of(v.n));
            }
            ins(g, "std     %s", mt(g, m, -1));
        }
    }
    return 0;
}

/* the same, with the operand's register locked meanwhile */
static int mem_op(N *g, Def *d, int j, Prim p, Mem *m)
{
    int saved = g->b.reserved, n;
    if ((m->kind == M_IDX || m->kind == M_DX) && m->r <= Y) g->b.reserved |= BIT(m->r);
    n = mem_op1(g, d, j, p, m, saved);
    g->b.reserved = saved;
    return n;
}

/* what C! would store is an address: no byte of it is known here */
static int bad_byte(int p, int d) { return p == P_CSTORE && nvs > d && top(d)->kind == IT_CONST && top(d)->v.sym; }

/* The address is register r, or r + v, and IR op i + 1 uses it: @ C@ ! C! +!. The item r is on top. */
static int offset_mem(N *g, Def *d, int i, Value v)
{
    int p = next_prim(d, i), a, saved = g->b.reserved;
    Mem m;
    if (!is_mem_prim(p) || (nvs && !is_reg(top(0)))) return 0;
    a = mem_args(p);
    if (a && bad_byte(p, 1)) return 0;
    if (!a && v.sym && in_reg(0, D) && refs(D) == 1 && (avail(g, X) || avail(g, Y))) {     /* ldd d,x */
        m = mem_at(M_DX, avail(g, X) ? X : Y);
        ins(g, "ld%s     #%s", rn(m.r), val_expr(g, v));
        vdrop();
        g->b.skip_ops = 1 + mem_op(g, d, i + 1, (Prim)p, &m);
        return 1;
    }
    if (!address(g, &m, tested(d, i + 1))) return 0;
    m.v = v;
    g->b.reserved |= BIT(m.r);
    if (!fill(g, a)) { g->b.reserved = saved; vpush_reg(m.r); return 0; }
    g->b.reserved = saved;
    g->b.skip_ops = 1 + mem_op(g, d, i + 1, (Prim)p, &m);
    return 1;
}

/* I of a loop whose index is Y: the item is Y itself, until something changes it, or, when it is
 * the address, or the index of a table of bytes, whose element is used at once, that element. */
int v_loop_index(N *g, Def *d, int i)
{
    Value base = { 0 };
    int scale, used = 0, kind = 0, p;
    Mem m = mem_at(M_IDX, Y);
    if (nvs >= VS_MAX - 1) return 0;
    if (d->code.a[i].op != I_LOOPI || g->loops[d->code.a[i].a].step) p = next_prim(d, i);
    else {
        kind = ptr_use(d, i, &base, &scale, &used);
        p = next_prim(d, i + used);
        if (!kind || scale != 1 || (kind == 2 && !(nvs && top(0)->kind == IT_CONST && top(0)->v.sym == base.sym && top(0)->v.n == base.n))) {
            kind = used = 0;
            p = next_prim(d, i);
            base = val_num(0);
        }
    }
    if (is_mem_prim(p)) {
        if (kind == 2) vdrop();
        if ((!mem_args(p) || fill(g, 1)) && !(mem_args(p) && bad_byte(p, 0))) {
            m.v = base;
            g->b.skip_ops = used + 1 + mem_op(g, d, i + used + 1, (Prim)p, &m);
            return 1;
        }
        if (kind == 2) vpush_const(base);
    }
    vpush_reg(Y);
    return 1;
}

int v_fetch_cell(N *g, Def *d, int i, int off)
{
    Mem m = mem_at(M_IDX, S);
    m.v = val_num(off);
    g->used[off / 2] = 1;
    return mem_op(g, d, i, P_FETCH, &m);
}

void v_store_cell(N *g, const char *cell)
{
    int r;
    if (top(0)->kind == IT_CONST) {
        r = get_free(g, 0, 1);
        if (r < 0) r = D;                       /* (never: the constant is the only item then) */
        g->b.vops->ld_const(&g->b, r, top(0)->v);
    } else r = top(0)->r;
    ins(g, "st%s     %s", rn(r), cell);
    vdrop();
}

/* ---------------------------------------------------------------- arithmetic and logic */

/* the item on top + v */
static int add_const(N *g, Def *d, int i, Value v)
{
    int r, to;
    if (nvs && top(0)->kind == IT_CONST) {
        if (v.sym && top(0)->v.sym) return 0;
        if (v.sym) { v.n = cell_of(v.n + top(0)->v.n); top(0)->v = v; }
        else top(0)->v.n = cell_of(top(0)->v.n + v.n);
        return 1;
    }
    if (offset_mem(g, d, i, v)) return 1;
    if (!fill(g, 1)) return 0;
    r = top(0)->r;
    if (r == D && !v.sym && refs(D) > 1 && prefers(d, i) == X && avail(g, X)) {     /* a copy that will be an address */
        g->b.vops->mov(&g->b, X, D);
        top(0)->r = r = X;
    }
    if (r != D && !v.sym) {
        to = refs(r) == 1 && !(g->b.reserved & BIT(r)) ? r : avail(g, X) ? X : avail(g, Y) ? Y : -1;
        if (to < 0) { to = own_any(g, 0); if (to < 0) return 0; r = top(0)->r; }
        if (to != D && r != D) { add_n(g, to, r, (int)cell_of(v.n)); top(0)->r = to; return 1; }
    }
    if (r != D && refs(r) == 1 && !(g->b.reserved & BIT(r)) && prefers(d, i) == X) {     /* an index + a table's address */
        ins(g, "lea%s    %s,%s", rn(r), val_expr(g, v), rn(r));
        return 1;
    }
    if (!own(g, 0, D)) return 0;
    if (v.sym) ins(g, "addd    #%s", val_expr(g, v)); else add_n(g, D, D, (int)cell_of(v.n));
    return 1;
}

static int v_add(N *g, Def *d, int i, int neg)
{
    Mem m;
    int s;
    if (nvs >= 2 && !neg && top(1)->kind == IT_CONST && (top(0)->kind != IT_CONST || !top(1)->v.sym)) swap_top2();
    if (nvs && top(0)->kind == IT_CONST && (!top(0)->v.sym || !neg)) {
        Value v = top(0)->v;
        if (neg) v.n = cell_of(-(long)v.n);
        vdrop();
        if (add_const(g, d, i, v)) return 1;
        vpush_const(top(0)->v);                 /* (cannot happen: no register) */
        return 0;
    }
    if (!neg && (prefers(d, i) == X || (nvs >= 2 && in_reg(0, D) != in_reg(1, D)))) {
        /* X + D is an address, or the operand of @ and C@ ("ldd d,x") */
        int a, r, p = next_prim(d, i);
        if (!fill(g, 2)) return 0;
        if (prefers(d, i) == X && avail(g, D) && is_reg(top(0)) && is_reg(top(1)) && top(0)->r != top(1)->r) {      /* X + Y */
            a = in_reg(1, Y) ? 1 : 0;
            g->b.vops->mov(&g->b, D, Y);
            top(a)->r = D;
        }
        if (is_reg(top(0)) && is_reg(top(1)) && top(0)->r != top(1)->r && (in_reg(0, D) || in_reg(1, D))) {
            a = in_reg(0, D) ? 1 : 0;           /* the depth of the one in X or Y */
            r = top(a)->r;
            if ((p == P_FETCH || p == P_CFETCH) && refs(D) == 1) {
                m = mem_at(M_DX, r);
                vdrop(); vdrop();
                g->b.skip_ops = 1 + mem_op(g, d, i + 1, (Prim)p, &m);
                return 1;
            }
            if (prefers(d, i) == X) {
                int to = refs(r) == 1 && !(g->b.reserved & BIT(r)) ? r : avail(g, X) ? X : avail(g, Y) ? Y : -1;
                if (to >= 0) {
                    ins(g, "lea%s    d,%s", rn(to), rn(r));
                    vdrop(); vdrop();
                    vpush_reg(to);
                    return 1;
                }
            }
        }
    }
    if (neg && nvs >= 2 && top(1)->kind == IT_CONST && own(g, 0, D)) {     /* c - x = (-1 - x) + (c + 1) */
        m.kind = M_IMM; m.r = 0; m.v = top(1)->v;
        m.v.n = cell_of((long)m.v.n + 1);
        ins(g, "coma"); ins(g, "comb");
        if (m.v.sym || m.v.n) ins(g, "addd    %s", mt(g, &m, -1));
        vdrop(); vdrop();
        vpush_reg(D);
        return 1;
    }
    s = alu_args(g, &m);
    if (!s) return 0;
    ins(g, "%s    %s", neg ? "subd" : "addd", mt(g, &m, -1));
    if (neg && s == 2) negate_d(g);
    vpush_reg(D);
    return 1;
}

/* - for the count of a loop: no IR op follows it (0: not done) */
int v_minus(N *g) { return v_add(g, g->d, g->d->code.n, 1); }

static int v_logic(N *g, Def *d, int i, Prim p)
{
    int q = next_prim(d, i);
    Mem m;
    if (nvs >= 2 && top(1)->kind == IT_CONST && top(0)->kind != IT_CONST) swap_top2();
    if (nvs && is_num(top(0))) {
        int n = num(top(0));
        if ((p == P_AND && n == -1) || (p != P_AND && n == 0)) { vdrop(); return 1; }
        if (p == P_AND && (next_branch(d, i) || q == P_ZEQ || q == P_ZNE) && (!(n & 0xFF00) || !(n & 0xFF))) {      /* only tested */
            if (!fill(g, 2) || !to_reg(g, 1, D)) return 0;
            if (n & 0xFF00) ins(g, "bita    #$%02X", (n >> 8) & 0xFF); else ins(g, "bitb    #$%02X", n);
            vdrop(); vdrop();
            vpush_cond("ne");
            return 1;
        }
    }
    if (!alu_args(g, &m)) return 0;
    logic(g, p, &m);
    vpush_reg(D);
    return 1;
}

/* D, X or Y against zero: the flags for EQ and NE */
static void test_reg(Gen *g, int r)
{
    if (r == D) gen_ins(g, g->p->opt_size ? "std     zw" : "subd    #0"); else gen_ins(g, "lea%s    ,%s", rn(r), rn(r));
}

/* 0= 0<> 0< 0> of the item on top, which is in a register */
static int zero_test(N *g, Prim p, int branch)
{
    int r = top(0)->r, alone = refs(r) == 1;
    const char *cc = p == P_ZEQ ? "eq" : p == P_ZNE ? "ne" : p == P_ZLT ? "mi" : "gt";
    if (p == P_ZEQ || p == P_ZNE) {
        if (branch) test_reg(&g->b, r);
        else {                                  /* a carry is made a value at once */
            cmp_reg(g, r, alone, "#1");
            cc = p == P_ZEQ ? "lo" : "hs";
        }
    } else if (p == P_ZLT && branch) {
        if (r == D) ins(g, "tsta"); else cmp_reg(g, r, alone, "#0");
    } else if (p == P_ZLT) {
        if (r == D && alone) { ins(g, "asla"); cc = "lo"; }
        else { cmp_reg(g, r, 0, "#$8000"); cc = "hs"; }
    } else if (r == D) ins(g, "subd    #0");
    else cmp_reg(g, r, 0, "#0");
    vdrop();
    vpush_cond(cc);
    return 1;
}

static int v_compare(N *g, Def *d, int i, Prim p)
{
    Item *a, *b;
    int r, branch = next_branch(d, i), s = 0;
    Mem m;
    if (p == P_ZEQ || p == P_ZNE || p == P_ZLT || p == P_ZGT) {
        if (!fill(g, 1)) return 0;
        if (top(0)->kind == IT_COND) {
            if (p == P_ZEQ) { top(0)->cc = inv_cc(top(0)->cc); return 1; }
            if (p == P_ZNE) return 1;
            materialize(g);
        }
        return top(0)->kind == IT_REG && zero_test(g, p, branch);
    }
    if (!nvs && !fill(g, 1)) return 0;
    if (nvs == 1 && is_reg(top(0))) {           /* the second is in memory */
        r = top(0)->r;
        cmp_reg(g, r, 1, ",u++");
        vdrop();
        vpush_cond(cmp_cc(p, 1));
        return 1;
    }
    if (!fill(g, 2)) return 0;
    if (!is_reg(top(1)) && !is_reg(top(0)) && own_any(g, 1) < 0) return 0;
    a = top(1); b = top(0);
    if (is_reg(a) && is_reg(b) && a->r == b->r) { vdrop(); vdrop(); vpush_const(val_num(p == P_EQ ? -1 : 0)); return 1; }
    if (!is_reg(a) || (is_reg(b) && b->r == X)) { Item *t = a; a = b; b = t; s = 1; }     /* X compares fastest */
    if (is_num(b) && num(b) == 0 && !s && (p == P_EQ || p == P_NE || p == P_LT || p == P_GT)) {
        vdrop();
        return zero_test(g, p == P_EQ ? P_ZEQ : p == P_NE ? P_ZNE : p == P_LT ? P_ZLT : P_ZGT, branch);
    }
    m = operand(g, b);
    cmp_reg(g, a->r, refs(a->r) == 1, mt(g, &m, -1));
    vdrop(); vdrop();
    vpush_cond(cmp_cc(p, s));
    return 1;
}

/* ( n lo hi -- flag ): (n-lo) U< (hi-lo), with constant bounds */
static int v_within(N *g)
{
    int lo, w;
    if (nvs < 2 || !is_num(top(0)) || !is_num(top(1)) || !fill(g, 3) || !is_reg(top(2))) return 0;
    lo = num(top(1)); w = cell_of((long)num(top(0)) - lo);
    vdrop(); vdrop();
    if (top(0)->r != D && !refs(D) && refs(top(0)->r) == 1 && !(g->b.reserved & BIT(top(0)->r))) {
        add_n(g, top(0)->r, top(0)->r, cell_of(-(long)lo));
        ins(g, "cmp%s    #%d", rn(top(0)->r), w);
    } else {
        if (!own(g, 0, D)) { vpush_const(val_num(lo)); vpush_const(val_num(cell_of((long)w + lo))); return 0; }
        add_n(g, D, D, cell_of(-(long)lo));
        ins(g, "subd    #%d", w);
    }
    vdrop();
    vpush_cond("lo");
    return 1;
}

static int v_unary(N *g, Def *d, int i, Prim p)
{
    int k;
    if (p == P_CHARS || p == P_ALIGNED) return 1;
    if (nvs && top(0)->kind == IT_COND) {
        if (p == P_INVERT) { top(0)->cc = inv_cc(top(0)->cc); return 1; }
        materialize(g);
    }
    switch (p) {
    case P_INC: case P_CHARPLUS: return add_const(g, d, i, val_num(1));
    case P_DEC: return add_const(g, d, i, val_num(-1));
    case P_DEC2: return add_const(g, d, i, val_num(-2));
    case P_INC2: case P_CELLPLUS: return add_const(g, d, i, val_num(2));
    default: break;
    }
    if (!fill(g, 1) || !own(g, 0, D)) return 0;
    switch (p) {
    case P_TWOSTAR: case P_CELLS: shift_k(g, 'l', 1); return 1;
    case P_TWOSLASH: shift_k(g, 'a', 1); return 1;
    case P_NEGATE: negate_d(g); return 1;
    case P_INVERT: ins(g, "coma"); ins(g, "comb"); return 1;
    case P_ABS: k = newk(g); ins(g, "tsta"); jk(g, "pl", k); negate_d(g); klabel(g, k); return 1;
    default: return 0;
    }
}

/* MAX MIN UMAX UMIN: keep D when cc holds after cmpd M */
static int v_keep_if(N *g, const char *cc)
{
    int k;
    Mem m;
    if (!alu_args(g, &m)) return 0;
    k = newk(g);
    ins(g, "cmpd    %s", mt(g, &m, -1));
    jk(g, cc, k);
    if (m.kind == M_POP) ins(g, "ldd     -2,u"); else ins(g, "ldd     %s", mt(g, &m, -1));
    klabel(g, k);
    vpush_reg(D);
    return 1;
}

/* the second item in X and the top one in D, each alone there, for a runtime routine: both are
 * taken from the virtual stack. The others stay where they are: Y, which the routine keeps. */
static int args2(N *g, int commutes)
{
    if (!fill(g, 2)) return 0;
    if (commutes && (in_reg(0, X) || in_reg(1, D) || (top(0)->kind == IT_CONST && !in_reg(1, X)))) swap_top2();
    if (is_reg(top(0)) && is_reg(top(1)) && top(0)->r == top(1)->r) {      /* a value and itself */
        int r = top(0)->r;
        if (r == X) { if (!empty_reg(g, D, 2)) return 0; g->b.vops->mov(&g->b, D, X); top(0)->r = D; }
        else { if (!empty_reg(g, X, 2)) return 0; g->b.vops->mov(&g->b, X, r); top(1)->r = X; }
    }
    if (!own(g, 1, X) || !own(g, 0, D) || !in_reg(1, X) || refs(X) != 1 || refs(D) != 1) return 0;
    vdrop(); vdrop();
    return 1;
}

/* x * a constant c: by shifts and additions, or a subtraction (c = mm * 2^t, mm odd), or by two
 * or three MULs, or by the routine: what takes the fewest cycles, or with --size bytes. */
static int v_star(N *g)
{
    if (nvs >= 2 && is_num(top(1)) && !is_num(top(0))) swap_top2();
    if (nvs && is_num(top(0))) {
        int full = num(top(0)), neg = 0, t = 0, b, k, n = 0, sub, cost, size = g->b.p->opt_size, u = full & 0xFFFF;
        uint32_t c = (uint32_t)u;
        if (!fill(g, 2)) return 0;
        if (c == 0) { vdrop(); vdrop(); vpush_const(val_num(0)); return 1; }
        if (c >= 0x8001) { c = 0x10000 - c; neg = 1; }
        while (!(c & 1)) { c >>= 1; t++; }
        for (b = 0; c >> (b + 1); b++) ;                /* the top bit of c */
        sub = b >= 2 && !(c & (c + 1));                 /* 2^(b+1) - 1 */
        for (k = 0; k < b; k++) n += (int)(c >> k & 1);
        if (sub) { n = 1; b++; }
        if (size) cost = 2 * (b != 0) + 2 * b + 2 * n + (t < 7 ? 2 * t : 6) + 4 * neg;
        else cost = 5 * (b != 0) + 4 * b + 6 * n + (t < 7 ? 4 * t : 4 + 2 * t) + 6 * neg;
        if (cost <= (size ? 6 : u < 256 ? 42 : 67)) {
            vdrop();
            if (!own(g, 0, D)) { vpush_const(val_num(full)); return 0; }
            if (b) ins(g, "std     zw");
            for (k = b - 1; k >= 0; k--) {
                shift_k(g, 'l', 1);
                if (!sub && c >> k & 1) ins(g, "addd    zw");
            }
            if (sub) ins(g, "subd    zw");
            if (t) shift_k(g, 'l', t);
            if (neg) negate_d(g);
            return 1;
        }
        if (!size) {                                    /* xh:xl * ch:cl = xl*cl + (xh*cl + xl*ch) * 256 */
            vdrop();
            if (!own(g, 0, D)) { vpush_const(val_num(full)); return 0; }
            ins(g, "stb     zw+1"); ins(g, "ldb     #%d", u & 255); ins(g, "mul"); ins(g, "stb     zw");
            if (u > 255) { ins(g, "lda     zw+1"); ins(g, "ldb     #%d", u >> 8); ins(g, "mul"); ins(g, "addb    zw"); ins(g, "stb     zw"); }
            ins(g, "lda     zw+1"); ins(g, "ldb     #%d", u & 255); ins(g, "mul"); ins(g, "adda    zw");
            return 1;
        }
    }
    if (!args2(g, 1)) return 0;
    call(g, "rt_star");
    vpush_reg(D);
    return 1;
}

/* a routine that takes X and D: the values it leaves in X (under) and D (on top) */
static int v_call2(N *g, const char *rt, int commutes, int in_x, int in_d)
{
    if (!args2(g, commutes)) return 0;
    call(g, rt);
    if (in_x) vpush_reg(X);
    if (in_d) vpush_reg(D);
    return 1;
}

/* / MOD /MOD. By 2^k: shifts, a negative n getting 2^k - 1 added first, as an arithmetic shift
 * rounds down; n MOD 2^k is ((n + b) AND (2^k - 1)) - b, with b that same number. */
static int v_div(N *g, Prim p)
{
    int c, k, j, e;
    if (nvs && is_num(top(0)) && p != P_SLMOD && !g->b.p->opt_size) {
        c = num(top(0));
        for (k = 1; k < 15 && c != 1 << k; k++) ;
        if (k < 15 && fill(g, 2)) {
            Mem m;
            m.kind = M_IMM; m.r = 0; m.v = val_num(c - 1);
            vdrop();
            if (!own(g, 0, D)) { vpush_const(val_num(c)); return 0; }
            j = newk(g);
            ins(g, "tsta"); jk(g, "pl", j);
            ins(g, "addd    #%d", c - 1);
            if (p == P_MOD) {
                e = newk(g);
                logic(g, P_AND, &m); ins(g, "subd    #%d", c - 1); jk(g, NULL, e);
                klabel(g, j); logic(g, P_AND, &m); klabel(g, e);
            } else { klabel(g, j); shift_k(g, 'a', k); }
            return 1;
        }
    }
    return v_call2(g, "rt_divmod", 0, p != P_SLASH, p != P_MOD);
}

static int v_shift(N *g, Prim p)
{
    ucell n;
    if (nvs && is_num(top(0))) {
        n = ucell_of(num(top(0)));
        if (!fill(g, 2)) return 0;
        vdrop();
        if (n >= 16) { vdrop(); vpush_const(val_num(0)); return 1; }
        if (!n) return 1;
        if (!own(g, 0, D)) { vpush_const(val_num((long)n)); return 0; }
        shift_k(g, p == P_LSHIFT ? 'l' : 'r', (int)n);
        return 1;
    }
    return v_call2(g, p == P_LSHIFT ? "rt_lshift" : "rt_rshift", 0, 0, 1);
}

/* S>D: the sign in D, the number in another register */
static int v_stod(N *g)
{
    int f;
    if (nvs > VS_MAX - 2 || !fill(g, 1) || !is_reg(top(0))) return 0;
    if (top(0)->r == D) {
        f = get_free(g, BIT(D), 1);
        if (f < 0) return 0;
        g->b.vops->mov(&g->b, f, D);
        top(0)->r = f;
        if (refs(D)) return 0;
        ins(g, "asla");
        vpush_cond("lo");
    } else {
        if (!empty_reg(g, D, 1)) return 0;
        cmp_reg(g, top(0)->r, 0, "#$8000");
        vpush_cond("hs");
    }
    materialize(g);
    return 1;
}

/* ---------------------------------------------------------------- memory and output */

/* @ C@ ! C! +! */
static int v_mem(N *g, Def *d, int i, Prim p)
{
    Mem m;
    int saved = g->b.reserved;
    if (mem_args(p) && bad_byte(p, 1)) return 0;
    if (nvs && top(0)->kind == IT_CONST && top(0)->v.sym && top(0)->v.sym->kind == SYM_WORD) return 0;
    if (!address(g, &m, tested(d, i))) return 0;
    if (m.kind == M_IDX) g->b.reserved |= BIT(m.r);
    if (!fill(g, mem_args(p))) { flush(g); push_tos(g); nvs = 0; fill(g, 1); }
    g->b.reserved = saved;
    g->b.skip_ops = mem_op(g, d, i, p, &m);
    return 1;
}

/* the address on top in *m for two cells, its register locked (reserved, to be restored) */
static int address2(N *g, Mem *m)
{
    if (!address(g, m, 0)) return 0;
    if (m->kind == M_IDX) g->b.reserved |= BIT(m->r);
    return 1;
}

/* 2@ ( addr -- lo hi ), the high cell first in memory */
static int v_twofetch(N *g)
{
    Mem m, lo;
    int saved = g->b.reserved, r;
    if (!address2(g, &m)) return 0;
    lo = m;
    lo.v.n = cell_of(lo.v.n + 2);
    if (!empty_reg(g, D, 0)) { flush(g); push_tos(g); nvs = 0; }
    g->b.reserved |= BIT(D);
    r = dest(g, X, m.kind == M_IDX ? m.r : -1, saved);
    g->b.reserved = saved;
    if (r < 0) { ins(g, "ldd     %s", mt(g, &lo, -1)); push_tos(g); ins(g, "ldd     %s", mt(g, &m, -1)); vpush_reg(D); return 1; }
    ins(g, "ldd     %s", mt(g, &m, -1));
    ins(g, "ld%s     %s", rn(r), mt(g, &lo, -1));
    vpush_reg(r);
    vpush_reg(D);
    return 1;
}

/* 2! ( lo hi addr -- ) */
static int v_twostore(N *g)
{
    Mem m;
    int saved = g->b.reserved, k;
    if (!address2(g, &m)) return 0;
    for (k = 0; k < 2; k++) {                   /* hi, then lo */
        if (!fill(g, 1)) { flush(g); }
        store(g, &m);
        m.v.n = cell_of(m.v.n + 2);
    }
    g->b.reserved = saved;
    return 1;
}

/* ON OFF: n stored at the address on top */
static int v_set(N *g, Def *d, int i, int n)
{
    Mem m;
    if (nvs >= VS_MAX - 1 || !address(g, &m, 0)) return 0;
    vpush_const(val_num(n));
    mem_op(g, d, i, P_STORE, &m);
    return 1;
}

static int v_count(N *g)
{
    int r;
    if (nvs && top(0)->kind == IT_CONST && !to_reg(g, 0, X)) return 0;
    r = index_reg(g, 0);
    if (r < 0) return 0;
    if (g->b.reserved & BIT(r) || refs(r) > 1) { r = own_any(g, 0); if (r < 0) return 0; r = index_reg(g, 0); if (r < 0 || refs(r) > 1) return 0; }
    if (!empty_reg(g, D, 1)) return 0;
    ins(g, "ldb     ,%s+", rn(r));
    ins(g, "clra");
    vpush_reg(D);
    return 1;
}

/* rt_emit takes the character in B and keeps every register: the stack stays where it is */
static int v_emit(N *g)
{
    if (!fill(g, 1)) return 0;
    if (top(0)->kind == IT_CONST) {
        int c = num(top(0)) & 255;
        if (top(0)->v.sym) return 0;
        vdrop();
        if (!empty_reg(g, D, 0)) { vpush_const(val_num(c)); return 0; }
        ins(g, "ldb     #%d", c);
    } else { if (!to_reg(g, 0, D)) return 0; vdrop(); }
    call(g, "rt_emit");
    return 1;
}

/* EXECUTE: the word's address in X, the stack under it canonical */
static int v_execute(N *g)
{
    int saved = g->b.reserved;
    if (nvs && top(0)->kind == IT_CONST && top(0)->v.sym) {
        Value v = top(0)->v;
        vdrop();
        flush(g);
        ins(g, "bsr     %s", val_expr(g, v));
        nvs = 0; vpush_reg(TOS);
        return 1;
    }
    if (nvs && !is_reg(top(0))) return 0;
    if (!nvs) { g->b.vops->pop(&g->b, X); vpush_reg(X); }
    else if (!to_reg(g, 0, X)) return 0;
    vdrop();
    if (refs(X) && !empty_reg(g, X, 0)) return 0;
    /* (a copy of X that moved to another register: X has the value still) */
    g->b.reserved |= BIT(X);
    flush(g);
    g->b.reserved = saved;
    ins(g, "jsr     ,x");
    nvs = 0;
    vpush_reg(TOS);
    return 1;
}

static int push_value(Value v)
{
    if (nvs >= VS_MAX - 1) return 0;
    vpush_const(v);
    return 1;
}

/* D0= D0<, in registers */
static int v_double(N *g, Def *d, int i, Prim p)
{
    int how = vg_dtest(&g->b, &p);
    Mem m;
    if (how != 2) return how == 1 ? v_compare(g, d, i, p) : how;
    if (!alu_args(g, &m)) return 0;
    logic(g, P_OR, &m);
    vpush_reg(D);
    return zero_test(g, P_ZEQ, next_branch(d, i));
}

/* n PICK, n a constant: a copy of an item, or a cell of the stack in memory */
static int copy_item(N *g, Def *d, int i, int n)
{
    Mem m = mem_at(M_IDX, U);
    if (n < nvs) { vs[nvs] = *top(n); nvs++; return 1; }
    if (vg_free_reg(&g->b, 0) < 0 || (i + 1 < d->code.n && d->code.a[i + 1].op == I_CALL)) {    /* as a call needs it, or D for what is loaded */
        n -= nvs;
        while (nvs) { vg_spill_bottom(&g->b); n++; }
        m.v = val_num(2 * n);
        ins(g, "ldd     %s", mt(g, &m, -1));
        vpush_reg(D);
        return 1;
    }
    m.v = val_num(2 * (n - nvs));
    /* (an operation that takes the cell itself would first pop its other operand) */
    if (!nvs) { int r = dest(g, prefers(d, i), -1, 0); ins(g, "ld%s     %s", rn(r), mt(g, &m, -1)); vpush_reg(r); return 1; }
    g->b.skip_ops = mem_op(g, d, i, P_FETCH, &m);
    return 1;
}

static int v_pick(N *g, Def *d, int i)
{
    int n;
    if (!nvs || !is_num(top(0))) return 0;
    n = num(top(0));
    if (n < 0 || n > 1000) return 0;
    vdrop();
    return copy_item(g, d, i, n);
}

/* ---------------------------------------------------------------- the choice */

int v_test_zero(Gen *gb)
{
    if (!nvs || top(0)->kind != IT_REG) return 0;
    test_reg(gb, top(0)->r);
    vdrop();
    return 1;
}

int v_prim(N *g, Def *d, int i)
{
    Prim p = (Prim)d->code.a[i].a;
    /* a pending condition can only be consumed by these; everything else needs a value */
    if (p != P_ZEQ && p != P_ZNE && p != P_INVERT && p != P_DROP) materialize(g);
    if (vg_fold(p)) return 1;
    switch (p) {
    case P_OVER:
        if (g->copy_over && nvs < 2) return copy_item(g, d, i, 1);
        return vg_stackop(&g->b, p);
    case P_DUP: case P_DROP: case P_SWAP: case P_NIP: case P_TUCK: case P_ROT:
    case P_MROT: case P_TWODUP: case P_TWODROP:
        return vg_stackop(&g->b, p);
    case P_PLUS: return v_add(g, d, i, 0);
    case P_MINUS: return v_add(g, d, i, 1);
    case P_AND: case P_OR: case P_XOR: return v_logic(g, d, i, p);
    case P_STAR: return v_star(g);
    case P_MSTAR: return v_call2(g, "rt_mstar", 1, 1, 1);
    case P_UMSTAR: return v_call2(g, "rt_umstar", 1, 1, 1);
    case P_SLASH: case P_MOD: case P_SLMOD: return v_div(g, p);
    case P_LSHIFT: case P_RSHIFT: return v_shift(g, p);
    case P_STOD: return v_stod(g);
    case P_DZEQ: case P_DZLT: return v_double(g, d, i, p);
    case P_MAX: case P_MIN: case P_UMAX: case P_UMIN: return v_keep_if(g, keep_cc(p));
    case P_PICK: return v_pick(g, d, i);
    case P_EQ: case P_NE: case P_LT: case P_GT: case P_ULT: case P_UGT:
    case P_ZEQ: case P_ZNE: case P_ZLT: case P_ZGT:
        return v_compare(g, d, i, p);
    case P_WITHIN: return v_within(g);
    case P_INC: case P_DEC: case P_INC2: case P_DEC2: case P_CELLPLUS: case P_CHARPLUS: case P_CHARS:
    case P_ALIGNED: case P_TWOSTAR: case P_CELLS: case P_TWOSLASH: case P_NEGATE: case P_INVERT: case P_ABS:
        return v_unary(g, d, i, p);
    case P_FETCH: case P_CFETCH: case P_STORE: case P_CSTORE: case P_PSTORE: return v_mem(g, d, i, p);
    case P_TWOFETCH: return v_twofetch(g);
    case P_TWOSTORE: return v_twostore(g);
    case P_ON: return v_set(g, d, i, -1);
    case P_OFF: return v_set(g, d, i, 0);
    case P_COUNT: return v_count(g);
    case P_EMIT: return v_emit(g);
    case P_TYPE: return nvs >= 2 ? v_call2(g, "rt_type", 0, 0, 0) : 0;
    case P_CR: case P_SPACE: case P_PAGE:
        if (!empty_reg(g, D, 0)) return 0;
        ins(g, "ldb     #%d", p == P_CR ? 10 : p == P_SPACE ? 32 : 12);
        call(g, "rt_emit");
        return 1;
    case P_EXECUTE: return v_execute(g);
    case P_PAD: case P_TIB: {
        int a = p == P_PAD ? g->b.p->plat->pad : g->b.p->plat->tib;
        return push_value(a ? val_num(a) : val_addr(sym_rt(g->b.p, p == P_PAD ? "rt_pad" : "rt_tib"), 0));
    }
    case P_BASE: return push_value(val_addr(sym_rt(g->b.p, "rt_base"), 0));
    default:
        return 0;
    }
}
