/* i86_opt.c - 8086 code generation: the specialised code of the primitives, on the virtual
 * stack (src/gen/vgen.c): the operands where they are, a register or a constant, addresses
 * computed by the operand itself ([bx+2], [di+v_table]), an operation on a variable without
 * loading it (add bx,[v_x], cmp word [v_x],5), and comparisons left in the flags for the
 * branch that follows. v_prim returns 0 when it has nothing better than the generic code
 * (i86_prim.c). It may take the IR ops that follow (skip_ops). */
#include "i86.h"

static const char *const r8[4] = { "al", "cl", "dl", "bl" };    /* the low bytes of AX, CX, DX and BX */
static const char *const r8h[4] = { "ah", "ch", "dh", "bh" };

#define n16(r) i86_r16[r]

const char *inv_cc(const char *cc)
{
    static const char *const pairs[][2] = {
        { "e", "ne" }, { "l", "ge" }, { "g", "le" }, { "b", "ae" }, { "a", "be" }, { "s", "ns" }, { "o", "no" },
    };
    size_t i;
    for (i = 0; i < sizeof pairs / sizeof pairs[0]; i++) {
        if (!strcmp(cc, pairs[i][0])) return pairs[i][1];
        if (!strcmp(cc, pairs[i][1])) return pairs[i][0];
    }
    return "e";
}

const char *opnd(I *g, Item *it)
{
    static Buf t[3];                            /* the last three stay valid */
    static int n;
    Buf *o = &t[n++ % 3];
    o->n = 0;
    buf_puts(o, it->kind == IT_REG ? n16(it->r) : val_expr(g, it->v));
    return o->s;
}

static void swap_top2(void) { Item t = vs[nvs - 1]; vs[nvs - 1] = vs[nvs - 2]; vs[nvs - 2] = t; }

/* a commutative operation of two registers works in the one that is BX alone, where the result
 * is needed next (a call, a flush) */
static void target_tos(void)
{
    Item *a = top(1), *b = top(0);
    if (a->kind == IT_REG && b->kind == IT_REG && b->r == TOS && a->r != TOS && refs(TOS) == 1) swap_top2();
}

/* Move the items below the top n that are in register r to another one, for an instruction
 * that changes r. 0 if there is no register. */
static int clear_below(I *g, int r, int n)
{
    int i, f, hit = 0;
    for (i = 0; i < nvs - n; i++) if (vs[i].kind == IT_REG && vs[i].r == r) hit = 1;
    if (!hit) return 1;
    f = get_free(g, BIT(r) | BIT(DX), n);
    for (hit = 0, i = 0; i < nvs - n; i++) if (vs[i].kind == IT_REG && vs[i].r == r) hit = 1;    /* spilled? */
    if (!hit) return 1;
    if (f < 0) return 0;
    ins(g, "mov     %s,%s", n16(f), n16(r));
    for (i = 0; i < nvs - n; i++) if (vs[i].kind == IT_REG && vs[i].r == r) vs[i].r = f;
    return 1;
}

/* the primitive that follows IR op i, or -1; is it an IF? */
static int next_prim(Def *d, int i) { return i + 1 < d->code.n && d->code.a[i + 1].op == I_PRIM ? d->code.a[i + 1].a : -1; }
static int next_branch(Def *d, int i) { return i + 1 < d->code.n && d->code.a[i + 1].op == I_0BRANCH; }

/* r += n */
static void add_n(I *g, int r, int n)
{
    if (n == 1 || n == 2) { ins(g, "inc     %s", n16(r)); if (n == 2) ins(g, "inc     %s", n16(r)); }
    else if (n == -1 || n == -2) { ins(g, "dec     %s", n16(r)); if (n == -2) ins(g, "dec     %s", n16(r)); }
    else if (n == 128) ins(g, "sub     %s,-128", n16(r));
    else if (n) ins(g, "add     %s,%d", n16(r), n);
}

/* r shifted by k (1..15) with op (shl, shr, sar). The 80186 shifts by a constant; the 8086 by 1,
 * or by CL, which may hold an item: saved in AX then. 8 and more start with a move of bytes. */
void shift_k(I *g, const char *op, int r, int k)
{
    int cx_free = r != CX && !refs(CX);
    if (k == 1) { ins(g, "%s     %s,1", op, n16(r)); return; }
    if (is186() && k < 8) { ins(g, "%s     %s,%d", op, n16(r), k); return; }
    if (k >= 8 && r <= BX) {
        if (op[0] == 's' && op[1] == 'a') {
            ins(g, "mov     al,%s", r8h[r]);
            ins(g, "cbw");
            if (r != AX) ins(g, "mov     %s,ax", n16(r));
        } else {
            int left = op[2] == 'l';
            ins(g, "mov     %s,%s", left ? r8h[r] : r8[r], left ? r8[r] : r8h[r]);
            ins(g, "mov     %s,0", left ? r8[r] : r8h[r]);
        }
        k -= 8;
        if (k) shift_k(g, op, r, k);
        return;
    }
    if (is186()) { ins(g, "%s     %s,%d", op, n16(r), k); return; }
    if (k == 2 || (!cx_free && k <= 4)) { while (k--) ins(g, "%s     %s,1", op, n16(r)); return; }
    if (cx_free) { ins(g, "mov     cl,%d", k); ins(g, "%s     %s,cl", op, n16(r)); return; }
    if (r == AX) { ins(g, "push    cx"); ins(g, "mov     cl,%d", k); ins(g, "%s     ax,cl", op); ins(g, "pop     cx"); return; }
    ins(g, "mov     ax,cx");
    ins(g, "mov     cl,%d", k);
    ins(g, "%s     %s,cl", op, r == CX ? "ax" : n16(r));
    ins(g, "mov     cx,ax");
}

/* ---------------------------------------------------------------- memory operands */

/* the register that addresses memory for r: BX, DI, or BP with r's value */
static const char *base_reg(I *g, int r)
{
    if (r == BX || r == DI) return n16(r);
    ins(g, "mov     bp,%s", n16(r));
    g->bp_ok = 0;
    return "bp";
}

/* the operand [base + v], base a register's name or NULL */
static const char *mem_text(I *g, const char *base, Value v)
{
    static Buf t[2];
    static int n;
    Buf *o = &t[n++ & 1];
    o->n = 0;
    buf_putc(o, '[');
    if (!base) buf_puts(o, val_expr(g, v));
    else {
        buf_puts(o, base);
        if (v.sym) buf_printf(o, "+%s", val_expr(g, v));
        else if (cell_of(v.n)) buf_printf(o, "%+d", (int)cell_of(v.n));
    }
    buf_putc(o, ']');
    return o->s;
}

/* the item as a memory operand */
static const char *mem(I *g, Item *a, int off)
{
    if (a->kind == IT_CONST) { Value v = a->v; v.n += off; return mem_text(g, NULL, v); }
    return mem_text(g, base_reg(g, a->r), val_num(off));
}

/* the condition of a OP b after "cmp a,b", and after "cmp b,a" (swapped) */
static const char *cmp_cc(int p, int swapped)
{
    switch (p) {
    case P_EQ: return "e";
    case P_NE: return "ne";
    case P_LT: return swapped ? "g" : "l";
    case P_GT: return swapped ? "l" : "g";
    case P_ULT: return swapped ? "a" : "b";
    case P_UGT: return swapped ? "b" : "a";
    default: return NULL;
    }
}

static int is_mem_prim(int p) { return p == P_FETCH || p == P_CFETCH || p == P_STORE || p == P_CSTORE || p == P_PSTORE; }

/* the items that primitive p of is_mem_prim takes under the address */
static int mem_args(int p) { return p == P_FETCH || p == P_CFETCH ? 0 : 1; }

/* The primitive p (is_mem_prim), at IR op j, on the memory operand m; its address is no longer
 * on the stack, and what it stores is in a register or a constant. A value that is fetched only
 * for the operation or the test that follows is not loaded: the operation takes it from
 * memory. Returns the IR ops after j that it took. */
static int mem_op(I *g, Def *d, int j, Prim p, const char *m)
{
    int r, q = next_prim(d, j);
    if (p == P_FETCH || p == P_CFETCH) {
        const char *size = p == P_FETCH ? "word" : "byte";
        if (next_branch(d, j) || q == P_ZEQ || q == P_ZNE) {            /* tested for 0 */
            ins(g, "cmp     %s %s,0", size, m);
            vpush_cond("ne");
            return 0;
        }
        if (j + 2 < d->code.n && d->code.a[j + 1].op == I_LIT && d->code.a[j + 2].op == I_PRIM
            && cmp_cc(d->code.a[j + 2].a, 0)) {                         /* compared with a constant */
            Value k = d->code.a[j + 1].v;
            int n = cell_of(k.n);
            const char *cc = cmp_cc(d->code.a[j + 2].a, 0);
            if (p == P_FETCH || (!k.sym && n >= 0 && n <= 255)) {
                if (p == P_CFETCH) cc = !strcmp(cc, "l") ? "b" : !strcmp(cc, "g") ? "a" : cc;
                ins(g, "cmp     %s %s,%s", size, m, val_expr(g, k));
                vpush_cond(cc);
                return 2;
            }
        }
        /* (an item alone in its register: a copy could go to the one that m uses) */
        if (p == P_FETCH && nvs && top(0)->kind == IT_REG && refs(top(0)->r) == 1
            && (q == P_PLUS || q == P_MINUS || q == P_AND || q == P_OR || q == P_XOR)) {
            r = own_any(g, 0);
            if (r >= 0) {
                ins(g, "%-7s %s,%s", q == P_PLUS ? "add" : q == P_MINUS ? "sub" : q == P_AND ? "and" : q == P_OR ? "or" : "xor", n16(r), m);
                return 1;
            }
        }
        if (p == P_FETCH && nvs && top(0)->kind == IT_REG && cmp_cc(q, 0)) {
            ins(g, "cmp     %s,%s", n16(top(0)->r), m);
            vdrop();
            vpush_cond(cmp_cc(q, 0));
            return 1;
        }
        r = get_free(g, 0, 0);
        if (p == P_FETCH) ins(g, "mov     %s,%s", n16(r), m);
        else if (r <= BX) { ins(g, "mov     %s,%s", r8[r], m); ins(g, "mov     %s,0", r8h[r]); }
        else { ins(g, "mov     al,%s", m); ins(g, "mov     ah,0"); ins(g, "mov     %s,ax", n16(r)); }
        vpush_reg(r);
        return 0;
    }
    {
        Item *x = top(0);
        if (p == P_STORE) ins(g, "mov     %s%s,%s", x->kind == IT_CONST ? "word " : "", m, opnd(g, x));
        else if (p == P_CSTORE) {
            if (x->kind == IT_CONST) ins(g, "mov     byte %s,%d", m, num(x) & 255);
            else {
                if (x->r > BX) ins(g, "mov     ax,%s", n16(x->r));
                ins(g, "mov     %s,%s", m, x->r > BX ? "al" : r8[x->r]);
            }
        } else if (is_num(x) && num(x) == 1) ins(g, "inc     word %s", m);
        else if (is_num(x) && num(x) == -1) ins(g, "dec     word %s", m);
        else ins(g, "add     %s%s,%s", x->kind == IT_CONST ? "word " : "", m, opnd(g, x));
        vdrop();
    }
    return 0;
}

/* what C! would store is an address: no byte of it is known here */
static int bad_byte(int p, int d) { return p == P_CSTORE && top(d)->kind == IT_CONST && top(d)->v.sym; }

/* The address is register r + v, and IR op i + 1 uses it: @ C@ ! C! +!. The item r is on top. */
static int offset_mem(I *g, Def *d, int i, Value v)
{
    int p = next_prim(d, i), a;
    const char *m;
    if (!is_mem_prim(p) || !fill(g, 1 + mem_args(p)) || top(0)->kind != IT_REG) return 0;
    a = mem_args(p);
    if (a && bad_byte(p, 1)) return 0;
    m = mem_text(g, base_reg(g, top(0)->r), v);
    vdrop();
    g->b.skip_ops = 1 + mem_op(g, d, i + 1, (Prim)p, m);
    return 1;
}

/* I of a loop whose index is DI: the item is DI itself, until something changes it, or, when it
 * is the index of a table of bytes or cells whose element is used at once, that element. */
int v_loop_index(I *g, Def *d, int i)
{
    Value base;
    int scale, used, kind = ptr_use(d, i, &base, &scale, &used), p;
    if (nvs >= VS_MAX - 1) return 0;
    if (g->loops[d->code.a[i].a].step) {                        /* a loop on an address */
        if (is_mem_prim(p = next_prim(d, i)) && (!mem_args(p) || fill(g, 1)) && !(mem_args(p) && bad_byte(p, 0)))
            g->b.skip_ops = 1 + mem_op(g, d, i + 1, (Prim)p, "[di]");
        else vpush_reg(DI);
        return 1;
    }
    if (kind && (scale == 1 || scale == 2) && is_mem_prim(p = next_prim(d, i + used))
        && (kind == 1 || (nvs && top(0)->kind == IT_CONST && top(0)->v.sym == base.sym && top(0)->v.n == base.n))) {
        const char *b = "di";
        if (kind == 2) vdrop();
        if ((!mem_args(p) || fill(g, 1)) && !(mem_args(p) && bad_byte(p, 0))) {
            if (scale == 2) { ins(g, "mov     bp,di"); ins(g, "shl     bp,1"); g->bp_ok = 0; b = "bp"; }
            g->b.skip_ops = used + 1 + mem_op(g, d, i + used + 1, (Prim)p, mem_text(g, b, base));
            return 1;
        }
        if (kind == 2) vpush_const(base);
    }
    vpush_reg(DI);
    return 1;
}

/* ---------------------------------------------------------------- arithmetic and logic */

static int v_add(I *g, Def *d, int i, int neg)
{
    Item *a, *b;
    int r;
    if (!fill(g, 2)) return 0;
    if (!neg && top(1)->kind == IT_CONST && (top(0)->kind != IT_CONST || !top(1)->v.sym)) swap_top2();
    if (!neg) target_tos();
    a = top(1); b = top(0);
    if (b->kind == IT_CONST && (!b->v.sym || !neg)) {
        Value v = b->v;
        if (neg) v.n = cell_of(-(long)v.n);
        if (a->kind == IT_CONST) {
            if (v.sym) return 0;
            a->v.n = cell_of(a->v.n + v.n);                     /* an address + n */
            vdrop();
            return 1;
        }
        vdrop();
        if (offset_mem(g, d, i, v)) return 1;
        r = own_any(g, 0);
        if (r < 0) { vpush_const(v); return 0; }
        if (v.sym) ins(g, "add     %s,%s", n16(r), val_expr(g, v)); else add_n(g, r, v.n);
        return 1;
    }
    /* [bx+di], [bp+di]: the address of an element of an array */
    if (!neg && a->kind == IT_REG && b->kind == IT_REG && a->r != b->r && (a->r == DI || b->r == DI)
        && is_mem_prim(next_prim(d, i))) {
        int p = next_prim(d, i);
        if (fill(g, 2 + mem_args(p)) && !(mem_args(p) && bad_byte(p, 2))) {
            Buf t = { 0 };
            const char *s;
            r = top(1)->r == DI ? top(0)->r : top(1)->r;
            s = base_reg(g, r);
            buf_printf(&t, "[%s+di]", s);
            vdrop(); vdrop();
            g->b.skip_ops = 1 + mem_op(g, d, i + 1, (Prim)p, t.s);
            buf_free(&t);
            return 1;
        }
    }
    r = own_any(g, 1);
    if (r < 0) return 0;
    ins(g, "%-7s %s,%s", neg ? "sub" : "add", n16(r), opnd(g, top(0)));
    vdrop();
    return 1;
}

/* - for the count of a loop: no IR op follows it (0: not done) */
int v_minus(I *g) { return v_add(g, g->d, g->d->code.n, 1); }

static int v_logic(I *g, Def *d, int i, Prim p)
{
    const char *op = p == P_AND ? "and" : p == P_OR ? "or" : "xor";
    int r, q = next_prim(d, i);
    if (!fill(g, 2)) return 0;
    if (top(1)->kind == IT_CONST && top(0)->kind != IT_CONST) swap_top2();
    if (p == P_AND && top(1)->kind == IT_REG && (next_branch(d, i) || q == P_ZEQ || q == P_ZNE)) {
        Item *a = top(1), *b = top(0);                          /* only tested */
        if (is_num(b) && num(b) >= 0 && num(b) <= 255 && a->r <= BX) ins(g, "test    %s,%d", r8[a->r], num(b));
        else ins(g, "test    %s,%s", n16(a->r), opnd(g, b));
        vdrop(); vdrop();
        vpush_cond("ne");
        return 1;
    }
    target_tos();
    if (is_num(top(0))) {
        int n = num(top(0));
        if ((p == P_AND && n == -1) || (p != P_AND && n == 0)) { vdrop(); return 1; }
    }
    r = own_any(g, 1);
    if (r < 0) return 0;
    if (p == P_AND && is_num(top(0)) && num(top(0)) == 0xFF && r <= BX) ins(g, "mov     %s,0", r8h[r]);
    else ins(g, "%-7s %s,%s", op, n16(r), opnd(g, top(0)));
    vdrop();
    return 1;
}

static int v_compare(I *g, Def *d, int i, Prim p)
{
    Item *a, *b;
    int r, branch = next_branch(d, i);
    if (p == P_ZEQ || p == P_ZNE || p == P_ZLT || p == P_ZGT) {
        if (!fill(g, 1)) return 0;
        if (top(0)->kind == IT_COND) {
            if (p == P_ZEQ) { top(0)->cc = inv_cc(top(0)->cc); return 1; }
            if (p == P_ZNE) return 1;
            materialize(g);
        }
        if (top(0)->kind != IT_REG) return 0;
        r = top(0)->r;
        if (!branch && (p == P_ZEQ || p == P_ZNE)) {            /* a borrow is made a value at once */
            ins(g, "cmp     %s,1", n16(r));
            vdrop();
            vpush_cond(p == P_ZEQ ? "b" : "ae");
            return 1;
        }
        if (!branch && p == P_ZLT) {
            r = own_any(g, 0);
            if (r < 0) return 0;
            ins(g, "add     %s,%s", n16(r), n16(r));
            vdrop();
            vpush_cond("b");
            return 1;
        }
        ins(g, "test    %s,%s", n16(r), n16(r));
        vdrop();
        vpush_cond(p == P_ZEQ ? "e" : p == P_ZNE ? "ne" : p == P_ZLT ? "s" : "g");
        return 1;
    }
    if (!fill(g, 2)) return 0;
    a = top(1); b = top(0);
    if (a->kind == IT_CONST && b->kind == IT_REG) {             /* cmp b,#a: swapped */
        ins(g, "cmp     %s,%s", n16(b->r), opnd(g, a));
        vdrop(); vdrop();
        vpush_cond(cmp_cc(p, 1));
        return 1;
    }
    if (a->kind != IT_REG && own_any(g, 1) < 0) return 0;
    a = top(1); b = top(0);
    if (is_num(b) && num(b) == 0) ins(g, "test    %s,%s", n16(a->r), n16(a->r));
    else ins(g, "cmp     %s,%s", n16(a->r), opnd(g, b));
    vdrop(); vdrop();
    vpush_cond(cmp_cc(p, 0));
    return 1;
}

/* ( n lo hi -- flag ): (n-lo) U< (hi-lo) */
static int v_within(I *g)
{
    int r;
    if (!fill(g, 3)) return 0;
    if (is_num(top(0)) && is_num(top(1))) {
        int lo = num(top(1)), w = cell_of(num(top(0)) - lo);
        if (top(2)->kind != IT_REG || (r = own_any(g, 2)) < 0) return 0;
        add_n(g, r, cell_of(-(long)lo));
        ins(g, "cmp     %s,%d", n16(r), w);
    } else {
        if (own_any(g, 2) < 0 || (r = own_any(g, 0)) < 0 || nvs < 3 || top(2)->kind != IT_REG || top(2)->r == r) return 0;
        ins(g, "sub     %s,%s", n16(r), opnd(g, top(1)));
        ins(g, "sub     %s,%s", n16(top(2)->r), opnd(g, top(1)));
        ins(g, "cmp     %s,%s", n16(top(2)->r), n16(r));
    }
    vdrop(); vdrop(); vdrop();
    vpush_cond("b");
    return 1;
}

static int v_unary(I *g, Def *d, int i, Prim p)
{
    int r, k;
    if (!fill(g, 1)) return 0;
    if (top(0)->kind == IT_COND) {
        if (p == P_INVERT) { top(0)->cc = inv_cc(top(0)->cc); return 1; }
        materialize(g);
    }
    switch (p) {
    case P_INC: case P_DEC: case P_INC2: case P_DEC2: case P_CELLPLUS: case P_CHARPLUS: {
        int n = p == P_INC || p == P_CHARPLUS ? 1 : p == P_DEC ? -1 : p == P_DEC2 ? -2 : 2;
        if (top(0)->kind == IT_CONST) { top(0)->v.n = cell_of(top(0)->v.n + n); return 1; }
        if (offset_mem(g, d, i, val_num(n))) return 1;
        r = own_any(g, 0);
        if (r < 0) return 0;
        add_n(g, r, n);
        return 1;
    }
    case P_CHARS: case P_ALIGNED: return 1;
    default: break;
    }
    r = own_any(g, 0);
    if (r < 0) return 0;
    switch (p) {
    case P_TWOSTAR: case P_CELLS: ins(g, "shl     %s,1", n16(r)); return 1;
    case P_TWOSLASH: ins(g, "sar     %s,1", n16(r)); return 1;
    case P_NEGATE: ins(g, "neg     %s", n16(r)); return 1;
    case P_INVERT: ins(g, "not     %s", n16(r)); return 1;
    case P_ABS:
        k = newk(g);
        ins(g, "test    %s,%s", n16(r), n16(r)); jk(g, "ns", k); ins(g, "neg     %s", n16(r)); klabel(g, k);
        return 1;
    default: return 0;
    }
}

/* MAX MIN UMAX UMIN: keep a when cc holds after cmp a,b */
static int v_keep_if(I *g, const char *cc)
{
    int r, k;
    if (!fill(g, 2)) return 0;
    r = own_any(g, 1);
    if (r < 0) return 0;
    k = newk(g);
    ins(g, "cmp     %s,%s", n16(r), opnd(g, top(0)));
    jk(g, cc, k);
    ins(g, "mov     %s,%s", n16(r), opnd(g, top(0)));
    klabel(g, k);
    vdrop();
    return 1;
}

/* AX = the item at depth 1, multiplied by the one on top (in a register): DX:AX. Both dropped. */
static int mul_ax(I *g, const char *op)
{
    if (!fill(g, 2)) return 0;
    if (top(0)->kind == IT_CONST) swap_top2();
    if (top(0)->kind != IT_REG || !clear_below(g, DX, 2)) return 0;
    ins(g, "mov     ax,%s", opnd(g, top(1)));
    ins(g, "%-7s %s", op, n16(top(0)->r));
    vdrop(); vdrop();
    return 1;
}

/* x * a constant c, by shifts and additions when they are few (c = mm * 2^t, mm odd); the
 * 80186 multiplies by a constant otherwise. The other cases: MUL. */
static int v_star(I *g)
{
    int r;
    if (!fill(g, 2)) return 0;
    if (is_num(top(1)) && !is_num(top(0))) swap_top2();
    if (is_num(top(0)) && top(1)->kind == IT_REG) {
        int full = num(top(0)), neg = 0, t = 0, b, k, n = 0;
        uint32_t c = (uint32_t)full & 0xFFFF;
        if (c == 0) { vdrop(); vdrop(); vpush_const(val_num(0)); return 1; }
        if (c >= 0x8001 && !is186()) { c = 0x10000 - c; neg = 1; }
        while (!(c & 1)) { c >>= 1; t++; }
        for (b = 0; c >> (b + 1); b++) ;                /* the top bit of c */
        for (k = 0; k < b; k++) n += 1 + (int)(c >> k & 1);
        if (n + neg <= (is186() ? 2 : 8)) {
            r = own_any(g, 1);
            if (r < 0) return 0;
            vdrop();
            if (b) ins(g, "mov     ax,%s", n16(r));
            for (k = b - 1; k >= 0; k--) {
                ins(g, "shl     %s,1", n16(r));
                if (c >> k & 1) ins(g, "add     %s,ax", n16(r));
            }
            if (t) shift_k(g, "shl", r, t);
            if (neg) ins(g, "neg     %s", n16(r));
            return 1;
        }
        if (is186()) {
            r = own_any(g, 1);
            if (r < 0) return 0;
            vdrop();
            ins(g, "imul    %s,%s,%d", n16(r), n16(r), full);
            return 1;
        }
    }
    if (!mul_ax(g, "mul")) return 0;
    r = get_free(g, 0, 0);
    ins(g, "mov     %s,ax", n16(r));
    vpush_reg(r);
    return 1;
}

/* M* UM*: the double product */
static int v_mstar(I *g, const char *op)
{
    int r;
    if (!mul_ax(g, op)) return 0;
    r = get_free(g, BIT(DX), 0);
    ins(g, "mov     %s,ax", n16(r));
    vpush_reg(r);
    vpush_reg(DX);
    return 1;
}

/* / MOD /MOD by a constant c, |c| > 1 (its quotient always fits, so IDIV cannot trap; by 0, 1 and
 * -1 it is rt_slash). By 2^k: shifts, a negative n getting 2^k - 1 added first, as an arithmetic
 * shift rounds down; n MOD 2^k is ((n + b) AND (2^k - 1)) - b, with b that same number. */
static int v_div(I *g, Prim p)
{
    int c, k, r;
    if (!fill(g, 2) || !is_num(top(0)) || top(1)->kind != IT_REG) return 0;
    c = num(top(0));
    if (c >= -1 && c <= 1) return 0;
    for (k = 1; k < 15 && c != 1 << k; k++) ;
    if (k < 15 && p == P_SLASH) {
        int j;
        r = own_any(g, 1);
        if (r < 0) return 0;
        vdrop();
        j = newk(g);
        ins(g, "test    %s,%s", n16(r), n16(r)); jk(g, "ns", j);
        add_n(g, r, (1 << k) - 1);
        klabel(g, j);
        shift_k(g, "sar", r, k);
        return 1;
    }
    if (!clear_below(g, DX, 2)) return 0;
    ins(g, "mov     ax,%s", n16(top(1)->r));
    vdrop(); vdrop();
    ins(g, "cwd");
    if (k < 15 && p == P_MOD) {
        r = get_free(g, BIT(DX), 0);
        ins(g, "and     dx,%d", c - 1); ins(g, "add     ax,dx"); ins(g, "and     ax,%d", c - 1); ins(g, "sub     ax,dx");
        ins(g, "mov     %s,ax", n16(r));
        vpush_reg(r);
        return 1;
    }
    r = get_free(g, BIT(DX), 0);
    ins(g, "mov     %s,%d", n16(r), c);
    ins(g, "idiv    %s", n16(r));
    if (p != P_SLASH) vpush_reg(DX);
    if (p != P_MOD) { ins(g, "mov     %s,ax", n16(r)); vpush_reg(r); }
    return 1;
}

/* x n LSHIFT / RSHIFT with a constant n */
static int v_shift(I *g, Prim p)
{
    int r;
    ucell n;
    if (!fill(g, 2) || !is_num(top(0)) || top(1)->kind == IT_CONST) return 0;
    n = ucell_of(num(top(0)));
    if (n >= 16) { vdrop(); vdrop(); vpush_const(val_num(0)); return 1; }
    r = own_any(g, 1);
    if (r < 0) return 0;
    vdrop();
    if (n) shift_k(g, p == P_LSHIFT ? "shl" : "shr", r, (int)n);
    return 1;
}

/* S>D: the sign in DX */
static int v_stod(I *g)
{
    if (!fill(g, 1) || top(0)->kind != IT_REG || !clear_below(g, DX, 0) || !nvs) return 0;
    ins(g, "mov     ax,%s", n16(top(0)->r));
    ins(g, "cwd");
    vpush_reg(DX);
    return 1;
}

/* ---------------------------------------------------------------- memory and output */

/* @ C@ ! C! +! */
static int v_mem(I *g, Def *d, int i, Prim p)
{
    Item a;
    const char *m;
    if (!fill(g, 1 + mem_args(p))) return 0;
    if (mem_args(p) && bad_byte(p, 1)) return 0;
    a = *top(0);
    if (a.kind == IT_CONST && a.v.sym && a.v.sym->kind == SYM_WORD) return 0;
    m = mem(g, &a, 0);
    vdrop();
    g->b.skip_ops = mem_op(g, d, i, p, m);
    return 1;
}

/* 2@ ( addr -- lo hi ), the high cell first in memory */
static int v_twofetch(I *g)
{
    Item a;
    int lo, hi;
    if (!fill(g, 1)) return 0;
    a = *top(0);
    lo = get_free(g, a.kind == IT_REG ? BIT(a.r) : 0, 1);
    if (lo < 0) return 0;
    if (a.kind == IT_REG && refs(a.r) == 1) hi = a.r;
    else hi = get_free(g, BIT(lo) | (a.kind == IT_REG ? BIT(a.r) : 0), 1);
    if (hi < 0) return 0;
    if (a.kind == IT_REG && a.r != BX && a.r != DI) { base_reg(g, a.r); a.r = BP; }
    vdrop();
    if (a.kind == IT_CONST) { ins(g, "mov     %s,%s", n16(lo), mem(g, &a, 2)); ins(g, "mov     %s,%s", n16(hi), mem(g, &a, 0)); }
    else {
        ins(g, "mov     %s,%s", n16(lo), mem_text(g, n16(a.r), val_num(2)));
        ins(g, "mov     %s,%s", n16(hi), mem_text(g, n16(a.r), val_num(0)));
    }
    vpush_reg(lo);
    vpush_reg(hi);
    return 1;
}

/* 2! ( lo hi addr -- ) */
static int v_twostore(I *g)
{
    Item a;
    int k;
    if (!fill(g, 3)) return 0;
    a = *top(0);
    if (a.kind == IT_REG && a.r != BX && a.r != DI) { base_reg(g, a.r); a.r = BP; }
    for (k = 0; k < 2; k++) {                   /* hi, then lo */
        Item *x = top(1 + k);
        const char *m = a.kind == IT_CONST ? mem(g, &a, 2 * k) : mem_text(g, n16(a.r), val_num(2 * k));
        ins(g, "mov     %s%s,%s", x->kind == IT_CONST ? "word " : "", m, opnd(g, x));
    }
    vdrop(); vdrop(); vdrop();
    return 1;
}

/* ON OFF */
static int v_set(I *g, int v)
{
    if (!fill(g, 1)) return 0;
    ins(g, "mov     word %s,%d", mem(g, top(0), 0), v);
    vdrop();
    return 1;
}

/* rt_emit takes the character in AL and keeps every register: the stack stays where it is */
static int v_emit(I *g)
{
    Item *t;
    if (!fill(g, 1)) return 0;
    t = top(0);
    if (t->kind == IT_CONST) {
        if (t->v.sym) return 0;
        ins(g, "mov     al,%d", num(t) & 255);
    } else ins(g, "mov     ax,%s", n16(t->r));
    vdrop();
    ins(g, "call    rt_emit");
    return 1;
}

/* rt_typer takes the address in AX and the length in BP, which hold no item, and keeps every
 * other register: the stack under the operands stays where it is. With an
 * operand still in memory, the generic code (rt_type, on the canonical stack) is shorter. */
static int v_type(I *g)
{
    if (nvs < 2 || top(0)->kind == IT_COND || top(1)->kind == IT_COND) return 0;
    ins(g, "mov     ax,%s", opnd(g, top(1)));
    ins(g, "mov     bp,%s", opnd(g, top(0)));
    g->bp_ok = 0;
    vdrop(); vdrop();
    ins(g, "call    rt_typer");
    return 1;
}

/* @L C@L ( seg off -- x ), !L C!L ( x seg off -- ) */
static int v_long(I *g, Prim p)
{
    int store = p == P_LSTORE || p == P_LCSTORE, r;
    Item *s, *a, *x;
    const char *base, *off;
    Buf m = { 0 };
    if (!fill(g, 2 + store)) return 0;
    s = top(1); a = top(0);
    if (store && bad_byte(p == P_LCSTORE ? P_CSTORE : P_STORE, 2)) return 0;
    if (s->kind == IT_CONST) { ins(g, "mov     ax,%s", opnd(g, s)); ins(g, "mov     es,ax"); }
    else ins(g, "mov     es,%s", n16(s->r));
    if (a->kind == IT_CONST) { base = ""; off = val_expr(g, a->v); } else { base = base_reg(g, a->r); off = ""; }
    buf_printf(&m, "[es:%s%s]", base, off);
    vdrop(); vdrop();
    if (!store) {
        r = get_free(g, 0, 0);
        if (p == P_LFETCH) ins(g, "mov     %s,%s", n16(r), m.s);
        else { ins(g, "mov     al,%s", m.s); ins(g, "mov     ah,0"); ins(g, "mov     %s,ax", n16(r)); }
        vpush_reg(r);
    } else {
        x = top(0);
        if (p == P_LSTORE) ins(g, "mov     %s%s,%s", x->kind == IT_CONST ? "word " : "", m.s, opnd(g, x));
        else if (x->kind == IT_CONST) ins(g, "mov     byte %s,%d", m.s, num(x) & 255);
        else { if (x->r > BX) ins(g, "mov     ax,%s", n16(x->r)); ins(g, "mov     %s,%s", m.s, x->r > BX ? "al" : r8[x->r]); }
        vdrop();
    }
    buf_free(&m);
    return 1;
}

static int push_value(Value v)
{
    if (nvs >= VS_MAX - 1) return 0;
    vpush_const(v);
    return 1;
}

/* ---------------------------------------------------------------- doubles */

/* D0= D0< DABS, in registers */
static int v_double(I *g, Def *d, int i, Prim p)
{
    int k, r, s;
    if (p == P_DZEQ || p == P_DZLT) {
        int how = vg_dtest(&g->b, &p);
        if (how != 2) return how == 1 ? v_compare(g, d, i, p) : how;
        ins(g, "mov     ax,%s", n16(top(1)->r)); ins(g, "or      ax,%s", n16(top(0)->r));
        vdrop(); vdrop();
        vpush_cond("e");
        return 1;
    }
    if (g->b.p->opt_size || !fill(g, 2) || (s = own_any(g, 1)) < 0 || (r = own_any(g, 0)) < 0) return 0;
    s = top(1)->r;
    k = newk(g);
    ins(g, "test    %s,%s", n16(r), n16(r)); jk(g, "ns", k);
    ins(g, "neg     %s", n16(s)); ins(g, "adc     %s,0", n16(r)); ins(g, "neg     %s", n16(r));
    klabel(g, k);
    return 1;
}

/* ---------------------------------------------------------------- the choice */

int v_test_zero(Gen *gb)
{
    if (!nvs || top(0)->kind != IT_REG) return 0;
    gen_ins(gb, "test    %s,%s", n16(top(0)->r), n16(top(0)->r));
    vdrop();
    return 1;
}

int v_prim(I *g, Def *d, int i)
{
    Prim p = (Prim)d->code.a[i].a;
    int r;
    /* a pending condition can only be consumed by these; everything else needs a value */
    if (p != P_ZEQ && p != P_ZNE && p != P_INVERT && p != P_DROP) materialize(g);
    if (vg_fold(p)) return 1;
    switch (p) {
    case P_DUP: case P_DROP: case P_SWAP: case P_OVER: case P_NIP: case P_TUCK: case P_ROT:
    case P_MROT: case P_TWODUP: case P_TWODROP:
        return vg_stackop(&g->b, p);
    case P_PLUS: return v_add(g, d, i, 0);
    case P_MINUS: return v_add(g, d, i, 1);
    case P_AND: case P_OR: case P_XOR: return v_logic(g, d, i, p);
    case P_STAR: return v_star(g);
    case P_MSTAR: return v_mstar(g, "imul");
    case P_UMSTAR: return v_mstar(g, "mul");
    case P_SLASH: case P_MOD: case P_SLMOD: return v_div(g, p);
    case P_LSHIFT: case P_RSHIFT: return v_shift(g, p);
    case P_STOD: return v_stod(g);
    case P_DZEQ: case P_DZLT: case P_DABS: return v_double(g, d, i, p);
    case P_MAX: return v_keep_if(g, "ge");
    case P_MIN: return v_keep_if(g, "le");
    case P_UMAX: return v_keep_if(g, "ae");
    case P_UMIN: return v_keep_if(g, "be");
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
    case P_ON: return v_set(g, -1);
    case P_OFF: return v_set(g, 0);
    case P_LFETCH: case P_LCFETCH: case P_LSTORE: case P_LCSTORE: return v_long(g, p);
    case P_DSFETCH: case P_CSFETCH:
        r = get_free(g, 0, 0);
        if (r < 0 || nvs >= VS_MAX - 1) return 0;
        ins(g, "mov     %s,%s", n16(r), p == P_DSFETCH ? "ds" : "cs");
        vpush_reg(r);
        return 1;
    case P_EMIT: return v_emit(g);
    case P_TYPE: return v_type(g);
    case P_CR: case P_SPACE: case P_PAGE:
        ins(g, "mov     al,%d", p == P_CR ? 10 : p == P_SPACE ? 32 : 12);
        ins(g, "call    rt_emit");
        return 1;
    case P_PAD: case P_TIB: {
        int a = p == P_PAD ? g->b.p->plat->pad : g->b.p->plat->tib;
        return push_value(a ? val_num(a) : val_addr(sym_rt(g->b.p, p == P_PAD ? "rt_pad" : "rt_tib"), 0));
    }
    case P_BASE: return push_value(val_addr(sym_rt(g->b.p, "rt_base"), 0));
    default:
        return 0;
    }
}
