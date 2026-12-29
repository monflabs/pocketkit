/* lh5801_opt.c - LH5801 code generation: the specialised code of the primitives, on the
 * virtual stack (src/gen/vgen.c), with the operands where they are: Y, X or a constant, and
 * comparisons left in the flags for the branch that follows. The LH5801 works on bytes,
 * through A: an operation on a cell is one on its low byte, then on its high byte, with the
 * carry between them (C: 1 when there is no borrow, as on the 6502). It has no sign flag: the
 * sign of a difference is bit 7 of its high byte, which SHL moves into C. v_prim returns 0
 * when it has nothing better than the generic code (lh5801_prim.c). */
#include "lh5801.h"

static void swap_top2(void) { Item t = vs[nvs - 1]; vs[nvs - 1] = vs[nvs - 2]; vs[nvs - 2] = t; }

/* A byte of an item, as an operand: "XH", or a constant's byte. The last four stay valid. */
static const char *byte_of(L *m, Item *it, int hi)
{
    static Buf t[4];
    static int n;
    Buf *o = &t[n++ % 4];
    o->n = 0;
    if (it->kind == IT_REG) buf_printf(o, "%s%c", rn[it->r], hi ? 'H' : 'L');
    else if (!it->v.sym) buf_printf(o, "%d", (int)(hi ? (cell_of(it->v.n) >> 8) & 0xFF : cell_of(it->v.n) & 0xFF));
    else {
        const char *e = val_expr(m, it->v), *c;
        int simple = 1;
        for (c = e; *c; c++) if (!isalnum((unsigned char)*c) && *c != '_') simple = 0;
        if (simple) buf_printf(o, hi ? "%s >> 8" : "%s & $FF", e);
        else buf_printf(o, hi ? "(%s) >> 8" : "(%s) & $FF", e);
    }
    return o->s;
}

/* A = a byte of the item */
static void lda(L *m, Item *it, int hi)
{
    if (it->kind == IT_REG) ins(m, "LDA     %s", byte_of(m, it, hi));
    else ins(m, "LDI     A,%s", byte_of(m, it, hi));
}

/* A = A op a byte of the item: op on a register (ADC, SBC, CPA), or its immediate form */
static void aop(L *m, const char *op, const char *imm, Item *it, int hi)
{
    if (it->kind == IT_REG) ins(m, "%-7s %s", op, byte_of(m, it, hi));
    else ins(m, "%-7s A,%s", imm, byte_of(m, it, hi));
}

/* an absolute address, as an operand: "(v_x)" or "(v_x+1)" */
static const char *at(L *m, Value v, int k)
{
    static Buf t[2];
    static int n;
    Buf *o = &t[n++ % 2];
    o->n = 0;
    if (v.sym) buf_printf(o, k ? "(%s+%d)" : "(%s)", val_expr(m, v), k);
    else buf_printf(o, "(%d)", (int)((cell_of(v.n) + k) & 0xFFFF));
    return o->s;
}

static void inc_dec(L *m, int r, int n)
{
    while (n > 0) { ins(m, "INC     %s", rn[r]); n--; }
    while (n < 0) { ins(m, "DEC     %s", rn[r]); n++; }
}

/* ---------------------------------------------------------------- arithmetic and logic */

static int v_add(L *m, int neg)
{
    Item *a, *b;
    int r;
    if (!fill(m, 2)) return 0;
    if (top(0)->kind == IT_COND || top(1)->kind == IT_COND) return 0;
    if (!neg && top(1)->kind == IT_CONST && top(0)->kind != IT_CONST) swap_top2();
    a = top(1); b = top(0);
    if (is_num(b)) {
        int32_t n = (int32_t)cell_of(neg ? -(long)num(b) : num(b));
        if (a->kind == IT_CONST) { a->v.n = cell_of(a->v.n + n); vdrop(); return 1; }     /* an address + n */
        if (n >= -3 && n <= 3) {
            r = own_any(m, 1);
            if (r < 0) return 0;
            inc_dec(m, r, n);
            vdrop();
            return 1;
        }
    }
    r = own_any(m, 1);
    if (r < 0) return 0;
    b = top(0);
    ins(m, "LDA     %sL", rn[r]);
    ins(m, neg ? "SEC" : "REC");
    aop(m, neg ? "SBC" : "ADC", neg ? "SBI" : "ADI", b, 0);
    ins(m, "STA     %sL", rn[r]);
    ins(m, "LDA     %sH", rn[r]);
    aop(m, neg ? "SBC" : "ADC", neg ? "SBI" : "ADI", b, 1);
    ins(m, "STA     %sH", rn[r]);
    vdrop();
    return 1;
}

/* AND OR XOR with a constant, byte by byte: a byte that the constant leaves as it is costs
 * nothing */
static int v_logic(L *m, Prim p)
{
    int r, hi;
    int32_t n;
    if (!fill(m, 2)) return 0;
    if (is_num(top(1)) && !is_num(top(0))) swap_top2();
    if (!is_num(top(0)) || top(1)->kind == IT_CONST || top(1)->kind == IT_COND) return 0;
    n = num(top(0));
    r = own_any(m, 1);
    if (r < 0) return 0;
    vdrop();
    for (hi = 0; hi < 2; hi++) {
        int k = (int)(hi ? (n >> 8) & 0xFF : n & 0xFF);
        char h = hi ? 'H' : 'L';
        if ((p == P_AND && k == 0xFF) || (p != P_AND && k == 0)) continue;
        if (p == P_AND && k == 0) { ins(m, "LDI     %s%c,0", rn[r], h); continue; }
        if (p == P_OR && k == 0xFF) { ins(m, "LDI     %s%c,255", rn[r], h); continue; }
        ins(m, "LDA     %s%c", rn[r], h);
        if (p == P_AND) ins(m, "ANI     A,%d", k);
        else if (p == P_OR) ins(m, "ORI     A,%d", k);
        else ins(m, "EAI     %d", k);
        ins(m, "STA     %s%c", rn[r], h);
    }
    return 1;
}

/* r shifted right by k bits (1 to 7) with its sign, or by 8 */
static void sar(L *m, int r, int k)
{
    int j;
    if (k >= 7) {                               /* 7: one bit left, then the high byte */
        if (k == 7) { ins(m, "LDA     %sL", rn[r]); ins(m, "SHL"); ins(m, "LDA     %sH", rn[r]); ins(m, "ROL"); }
        else { ins(m, "LDA     %sH", rn[r]); }
        ins(m, "STA     %sL", rn[r]);
        if (k == 8) ins(m, "SHL");              /* C = the sign */
        j = newk(m);
        ins(m, "LDI     %sH,0", rn[r]);
        ins(m, "BCR     %s__k%d", m->b.wl, j);
        ins(m, "LDI     %sH,255", rn[r]);
        klabel(m, j);
        return;
    }
    while (k--) {
        ins(m, "LDA     %sH", rn[r]); ins(m, "SHL"); ins(m, "LDA     %sH", rn[r]); ins(m, "ROR"); ins(m, "STA     %sH", rn[r]);
        ins(m, "LDA     %sL", rn[r]); ins(m, "ROR"); ins(m, "STA     %sL", rn[r]);
    }
}

/* r / 2^k, rounded toward zero: a negative one gets 2^k - 1 added before the shift */
static void quot_pow2(L *m, int r, int k)
{
    int z = newk(m);
    ins(m, "LDA     %sH", rn[r]); ins(m, "SHL");
    ins(m, "BCR     %s__k%d", m->b.wl, z);
    ins(m, "LDA     %sL", rn[r]); ins(m, "ADI     A,%d", (1 << k) - 2); ins(m, "STA     %sL", rn[r]);   /* and C, 1 */
    ins(m, "LDA     %sH", rn[r]); ins(m, "ADI     A,0"); ins(m, "STA     %sH", rn[r]);
    klabel(m, z);
    sar(m, r, k);
}

/* r MOD 2^k, of the sign of r: a negative one is ((r + 2^k-1) AND 2^k-1) - (2^k-1) */
static void rem_pow2(L *m, int r, int k)
{
    int mask = (1 << k) - 1, neg = newk(m), end = newk(m);
    ins(m, "LDA     %sH", rn[r]); ins(m, "SHL");
    ins(m, "LDI     %sH,0", rn[r]);
    ins(m, "LDA     %sL", rn[r]);
    ins(m, "BCS     %s__k%d", m->b.wl, neg);
    ins(m, "ANI     A,%d", mask);
    ins(m, "BCH     %s__k%d", m->b.wl, end);
    klabel(m, neg);
    ins(m, "ADI     A,%d", mask - 1);           /* and C, 1 */
    ins(m, "ANI     A,%d", mask);
    ins(m, "SEC"); ins(m, "SBI     A,%d", mask);
    ins(m, "BCS     %s__k%d", m->b.wl, end);    /* 0 */
    ins(m, "LDI     %sH,255", rn[r]);
    klabel(m, end);
    ins(m, "STA     %sL", rn[r]);
}

/* / MOD /MOD by 2^k, k = 1 to 8, without the routine; not with --size */
static int v_div(L *m, Prim p)
{
    int k, r, q;
    if (m->b.p->opt_size || !fill(m, 2) || !is_num(top(0)) || top(1)->kind != IT_REG) return 0;
    for (k = 8; k && num(top(0)) != 1 << k; k--) ;
    if (!k) return 0;
    r = own_any(m, 1);
    if (r < 0) return 0;
    if (p == P_SLASH) { vdrop(); quot_pow2(m, r, k); return 1; }
    if (p == P_MOD) { vdrop(); rem_pow2(m, r, k); return 1; }
    q = get_free(m, 1 << r, 2);
    if (q < 0) return 0;
    r = top(1)->r;                              /* spilling may have moved the stack */
    vdrop();
    ins(m, "LDA     %sH", rn[r]); ins(m, "STA     %sH", rn[q]);
    ins(m, "LDA     %sL", rn[r]); ins(m, "STA     %sL", rn[q]);
    rem_pow2(m, r, k);
    vpush_reg(q);
    quot_pow2(m, q, k);
    return 1;
}

void cond(L *m, const char *cc)
{
    m->zcc = cc[0] == 'Z';
    vpush_cond(cc);
}

/* Z = (the item at depth 0) == 0, the item consumed */
int v_test_zero(Gen *gb)
{
    L *m = (L *)gb;
    Item *t;
    int k;
    if (!nvs || (t = top(0))->kind != IT_REG) return 0;
    m->zcc = 1;
    k = newk(m);
    ins(m, "LDA     %sL", rn[t->r]);
    ins(m, "BZR     %s__k%d", m->b.wl, k);
    ins(m, "LDA     %sH", rn[t->r]);
    klabel(m, k);
    vdrop();
    return 1;
}

/* x - y on the two bytes, for its flags: C = x >= y (unsigned), V = signed overflow, and A
 * the high byte of the difference */
static void subtract(L *m, Item *x, Item *y)
{
    lda(m, x, 0);
    aop(m, "CPA", "CPI", y, 0);
    lda(m, x, 1);
    aop(m, "SBC", "SBI", y, 1);
}

static int v_compare(L *m, Prim p)
{
    Item *x, *y;
    int k;
    if (p == P_ZEQ || p == P_ZNE || p == P_ZLT) {
        if (!fill(m, 1)) return 0;
        if (top(0)->kind == IT_COND) {
            if (p == P_ZEQ) { top(0)->cc = inv_cc(top(0)->cc); return 1; }
            if (p == P_ZNE) return 1;
            materialize(m);
        }
        if (top(0)->kind != IT_REG) return 0;
        if (p == P_ZLT) {                       /* the sign into C */
            ins(m, "LDA     %sH", rn[top(0)->r]);
            ins(m, "SHL");
            vdrop();
            cond(m, "CS");
            return 1;
        }
        v_test_zero(&m->b);
        cond(m, p == P_ZEQ ? "ZS" : "ZR");
        return 1;
    }
    if (!fill(m, 2)) return 0;
    if (top(0)->kind == IT_COND || top(1)->kind == IT_COND) return 0;
    if (p == P_EQ || p == P_NE) {
        if (top(1)->kind == IT_CONST) swap_top2();
        x = top(1); y = top(0);
        if (x->kind != IT_REG) return 0;
        if (is_num(y) && num(y) == 0) {
            vdrop();
            v_test_zero(&m->b);
            cond(m, p == P_EQ ? "ZS" : "ZR");
            return 1;
        }
        k = newk(m);
        if (y->kind == IT_CONST) {
            ins(m, "CPI     %sL,%s", rn[x->r], byte_of(m, y, 0));
            ins(m, "BZR     %s__k%d", m->b.wl, k);
            ins(m, "CPI     %sH,%s", rn[x->r], byte_of(m, y, 1));
        } else {
            ins(m, "LDA     %sL", rn[x->r]);
            ins(m, "CPA     %s", byte_of(m, y, 0));
            ins(m, "BZR     %s__k%d", m->b.wl, k);
            ins(m, "LDA     %sH", rn[x->r]);
            ins(m, "CPA     %s", byte_of(m, y, 1));
        }
        klabel(m, k);
        vdrop(); vdrop();
        cond(m, p == P_EQ ? "ZS" : "ZR");
        return 1;
    }
    if (p != P_LT && p != P_GT && p != P_ULT && p != P_UGT) return 0;
    /* x < y; x > y is y < x */
    x = top(1); y = top(0);
    if (p == P_GT || p == P_UGT) { Item *t = x; x = y; y = t; }
    subtract(m, x, y);
    if (p == P_ULT || p == P_UGT) {
        vdrop(); vdrop();
        cond(m, "CR");                       /* a borrow: x < y */
        return 1;
    }
    k = newk(m);                                /* the sign of x - y, inverted on an overflow */
    ins(m, "BVR     %s__k%d", m->b.wl, k);
    ins(m, "EAI     80h");
    klabel(m, k);
    ins(m, "SHL");
    vdrop(); vdrop();
    cond(m, "CS");
    return 1;
}

static int v_unary(L *m, Prim p)
{
    int r;
    if (!fill(m, 1)) return 0;
    if (top(0)->kind == IT_COND) {
        if (p == P_INVERT) { top(0)->cc = inv_cc(top(0)->cc); return 1; }
        materialize(m);
    }
    switch (p) {
    case P_INC: case P_DEC: case P_INC2: case P_DEC2: case P_CELLPLUS: case P_CHARPLUS: {
        int n = p == P_INC || p == P_CHARPLUS ? 1 : p == P_DEC ? -1 : p == P_DEC2 ? -2 : 2;
        if (top(0)->kind == IT_CONST) { top(0)->v.n = cell_of(top(0)->v.n + n); return 1; }
        r = own_any(m, 0);
        if (r < 0) return 0;
        inc_dec(m, r, n);
        return 1;
    }
    case P_CHARS: case P_ALIGNED: return 1;
    case P_TWOSTAR: case P_CELLS: case P_NEGATE: case P_INVERT: case P_TWOSLASH:
        r = own_any(m, 0);
        if (r < 0) return 0;
        switch (p) {
        case P_NEGATE:
            ins(m, "LDI     A,0"); ins(m, "SEC"); ins(m, "SBC     %sL", rn[r]); ins(m, "STA     %sL", rn[r]);
            ins(m, "LDI     A,0"); ins(m, "SBC     %sH", rn[r]); ins(m, "STA     %sH", rn[r]);
            break;
        case P_INVERT:
            ins(m, "LDA     %sL", rn[r]); ins(m, "EAI     0FFh"); ins(m, "STA     %sL", rn[r]);
            ins(m, "LDA     %sH", rn[r]); ins(m, "EAI     0FFh"); ins(m, "STA     %sH", rn[r]);
            break;
        case P_TWOSLASH:                        /* the sign into C, then a rotation right */
            ins(m, "LDA     %sH", rn[r]); ins(m, "SHL"); ins(m, "LDA     %sH", rn[r]); ins(m, "ROR"); ins(m, "STA     %sH", rn[r]);
            ins(m, "LDA     %sL", rn[r]); ins(m, "ROR"); ins(m, "STA     %sL", rn[r]);
            break;
        default:                                /* 2* CELLS */
            ins(m, "LDA     %sL", rn[r]); ins(m, "SHL"); ins(m, "STA     %sL", rn[r]);
            ins(m, "LDA     %sH", rn[r]); ins(m, "ROL"); ins(m, "STA     %sH", rn[r]);
            break;
        }
        return 1;
    default:
        return 0;
    }
}

/* ---------------------------------------------------------------- memory and output */

static int v_fetch(L *m, int byte)
{
    Item *t;
    int r;
    if (!fill(m, 1)) return 0;
    t = top(0);
    if (t->kind == IT_COND) return 0;
    if (t->kind == IT_CONST) {
        Value a;
        r = get_free(m, 0, 1);
        if (r < 0) return 0;
        a = top(0)->v;
        vdrop();
        if (byte) { ins(m, "LDA     %s", at(m, a, 0)); ins(m, "STA     %sL", rn[r]); ins(m, "LDI     %sH,0", rn[r]); }
        else {
            ins(m, "LDA     %s", at(m, a, 0)); ins(m, "STA     %sH", rn[r]);
            ins(m, "LDA     %s", at(m, a, 1)); ins(m, "STA     %sL", rn[r]);
        }
        vpush_reg(r);
        return 1;
    }
    r = own_any(m, 0);
    if (r < 0) return 0;
    if (byte) {
        ins(m, "LDA     (%s)", rn[r]);
        ins(m, "STA     %sL", rn[r]);
        ins(m, "LDI     %sH,0", rn[r]);
        return 1;
    }
    if (r == R_Y && !refs(R_X)) {               /* X as the pointer */
        ins(m, "LDX     Y");
        y_from_x(m);
    } else if (r == R_X && !refs(R_Y)) {        /* into Y */
        y_from_x(m);
        top(0)->r = R_Y;
    } else {                                    /* the high byte kept on S */
        ins(m, "LIN     %s", rn[r]);
        ins(m, "PSH     A");
        ins(m, "LDA     (%s)", rn[r]);
        ins(m, "STA     %sL", rn[r]);
        ins(m, "POP     A");
        ins(m, "STA     %sH", rn[r]);
    }
    return 1;
}

/* ( x addr -- ): ! and C! */
static int v_store(L *m, int byte)
{
    Item *x, *a;
    if (!fill(m, 2)) return 0;
    x = top(1); a = top(0);
    if (x->kind == IT_COND || a->kind == IT_COND) return 0;
    if (a->kind == IT_CONST) {
        if (byte) { lda(m, x, 0); ins(m, "STA     %s", at(m, a->v, 0)); }
        else {
            lda(m, x, 1); ins(m, "STA     %s", at(m, a->v, 0));
            lda(m, x, 0); ins(m, "STA     %s", at(m, a->v, 1));
        }
        vdrop(); vdrop();
        return 1;
    }
    if (x->kind == IT_REG && x->r == a->r) return 0;
    if (byte) { lda(m, x, 0); ins(m, "STA     (%s)", rn[a->r]); }
    else {
        lda(m, x, 1); ins(m, "SIN     %s", rn[a->r]);
        lda(m, x, 0); ins(m, "STA     (%s)", rn[a->r]);
        if (refs(a->r) > 1) ins(m, "DEC     %s", rn[a->r]);     /* the address is still on the stack */
    }
    vdrop(); vdrop();
    return 1;
}

/* ( n addr -- ) at a constant address */
static int v_plus_store(L *m)
{
    Item *n, *a;
    int k;
    if (!fill(m, 2)) return 0;
    n = top(1); a = top(0);
    if (a->kind != IT_CONST || n->kind == IT_COND || (n->kind == IT_CONST && n->v.sym)) return 0;
    if (n->kind == IT_CONST) {
        int32_t v = num(n);
        if (v == 0) { vdrop(); vdrop(); return 1; }
        if (v < -255 || v > 255) return 0;
        k = newk(m);                            /* the low byte, and the carry or the borrow into the high byte */
        ins(m, "ADI     %s,%d", at(m, a->v, 1), (int)(v & 0xFF));
        ins(m, "%s     %s__k%d", v > 0 ? "BCR" : "BCS", m->b.wl, k);
        ins(m, "ADI     %s,%d", at(m, a->v, 0), v > 0 ? 1 : 255);
        klabel(m, k);
        vdrop(); vdrop();
        return 1;
    }
    ins(m, "LDA     %s", at(m, a->v, 1)); ins(m, "REC"); ins(m, "ADC     %sL", rn[n->r]); ins(m, "STA     %s", at(m, a->v, 1));
    ins(m, "LDA     %s", at(m, a->v, 0)); ins(m, "ADC     %sH", rn[n->r]); ins(m, "STA     %s", at(m, a->v, 0));
    vdrop(); vdrop();
    return 1;
}

/* rt_emit takes the character in A and keeps X, Y and U: the stack stays where it is */
static int v_emit(L *m)
{
    Item *t;
    if (!fill(m, 1)) return 0;
    t = top(0);
    if (t->kind == IT_COND || (t->kind == IT_CONST && t->v.sym)) return 0;
    lda(m, t, 0);
    call(m, "rt_emit");
    vdrop();
    return 1;
}

/* rt_typer takes the address in X and the length in Y, all the registers there are: the items
 * under them go to memory, and stay there until one is needed. With an
 * operand still in memory, the generic code (rt_type, on the canonical stack) is shorter. */
static int v_type(L *m)
{
    Item *a, *n;
    if (nvs < 2 || top(0)->kind == IT_COND || top(1)->kind == IT_COND) return 0;
    a = top(1); n = top(0);
    if (a->kind == IT_REG && a->r == R_Y && n->kind == IT_REG && n->r == R_X) return 0;    /* crossed */
    while (nvs > 2) vg_spill_bottom(&m->b);
    if (top(0)->kind == IT_REG && top(0)->r == R_X) to_reg(m, 0, R_Y);      /* the length out of X first */
    to_reg(m, 1, R_X);
    to_reg(m, 0, R_Y);
    call(m, "rt_typer");
    vdrop(); vdrop();
    return 1;
}

/* C@ followed by a byte test: the byte in A, compared there, the result in the flags. Handles
 * C@ n = / <> / < / > / U< / U> (0 <= n <= 255), C@ 0= / 0<> and C@ IF. Returns the IR ops
 * after i that it consumed, or -1 when it does not apply. */
int v_cfetch_test(L *m, Def *d, int i)
{
    Ir *n1 = i + 1 < d->code.n ? &d->code.a[i + 1] : NULL, *n2 = i + 2 < d->code.n ? &d->code.a[i + 2] : NULL;
    const char *cc = NULL;
    int k = 0, used = 0, cp = 0;
    Item *t;
    if (!n1) return -1;
    if (n1->op == I_LIT && !n1->v.sym && n2 && n2->op == I_PRIM) {
        k = (int)cell_of(n1->v.n);
        if (k >= 0 && k <= 255) {
            used = 2; cp = 1;
            switch (n2->a) {
            case P_EQ: cc = "ZS"; break;
            case P_NE: cc = "ZR"; break;
            case P_LT: case P_ULT: cc = "CR"; break;           /* both 0..255 */
            case P_GT: case P_UGT: if (k < 255) { cc = "CS"; k++; } break;
            default: break;
            }
        }
    } else if (n1->op == I_PRIM && (n1->a == P_ZEQ || n1->a == P_ZNE)) {
        used = 1; cc = n1->a == P_ZEQ ? "ZS" : "ZR";
    } else if (n1->op == I_0BRANCH) {
        used = 0; cc = "ZR";
    }
    if (!cc) return -1;
    materialize(m);
    if (!fill(m, 1)) return -1;
    t = top(0);
    if (t->kind == IT_COND) return -1;
    if (t->kind == IT_CONST) ins(m, "LDA     %s", at(m, t->v, 0));
    else ins(m, "LDA     (%s)", rn[t->r]);
    vdrop();
    if (cp) ins(m, "CPI     A,%d", k);
    cond(m, cc);
    return used;
}

/* The items a stack operation needs fit in the stack and the free registers: otherwise the
 * engine would bring some from memory, then send them back for the generic code. */
static int room(Prim p)
{
    int need = p == P_ROT || p == P_MROT ? 3 : p == P_DUP || p == P_DROP || p == P_TWODROP ? 0 : 2;
    int free = !refs(R_Y) + !refs(R_X);
    return nvs >= need || need - nvs <= free;
}

/* ---------------------------------------------------------------- doubles */

/* D0= D0< S>D DABS, in registers */
static int v_double(L *m, Prim p)
{
    int k, r, s;
    if (p == P_DZEQ || p == P_DZLT) {
        int how = vg_dtest(&m->b, &p);
        if (how != 2) return how == 1 ? v_compare(m, p) : how;
        r = top(1)->r; s = top(0)->r;
        k = newk(m);
        ins(m, "LDA     %sL", rn[s]); ins(m, "BZR     %s__k%d", m->b.wl, k);
        ins(m, "LDA     %sH", rn[s]); ins(m, "BZR     %s__k%d", m->b.wl, k);
        ins(m, "LDA     %sL", rn[r]); ins(m, "BZR     %s__k%d", m->b.wl, k);
        ins(m, "LDA     %sH", rn[r]);
        klabel(m, k);
        vdrop(); vdrop();
        cond(m, "ZS");
        return 1;
    }
    if (p == P_STOD) {
        if (m->b.p->opt_size) return 0;
        if (!fill(m, 1) || top(0)->kind != IT_REG || nvs >= VS_MAX - 1) return 0;
        s = get_free(m, 0, 1);
        if (s < 0) return 0;
        r = top(0)->r;
        k = newk(m);
        ins(m, "LDI     %sH,0", rn[s]); ins(m, "LDI     %sL,0", rn[s]);
        ins(m, "LDA     %sH", rn[r]); ins(m, "SHL"); ins(m, "BCR     %s__k%d", m->b.wl, k);
        ins(m, "DEC     %s", rn[s]);
        klabel(m, k);
        vpush_reg(s);
        return 1;
    }
    if (m->b.p->opt_size || !fill(m, 2) || (s = own_any(m, 1)) < 0 || (r = own_any(m, 0)) < 0) return 0;
    s = top(1)->r;
    k = newk(m);
    ins(m, "LDA     %sH", rn[r]); ins(m, "SHL"); ins(m, "BCR     %s__k%d", m->b.wl, k);
    ins(m, "SEC");
    ins(m, "LDI     A,0"); ins(m, "SBC     %sL", rn[s]); ins(m, "STA     %sL", rn[s]);
    ins(m, "LDI     A,0"); ins(m, "SBC     %sH", rn[s]); ins(m, "STA     %sH", rn[s]);
    ins(m, "LDI     A,0"); ins(m, "SBC     %sL", rn[r]); ins(m, "STA     %sL", rn[r]);
    ins(m, "LDI     A,0"); ins(m, "SBC     %sH", rn[r]); ins(m, "STA     %sH", rn[r]);
    klabel(m, k);
    return 1;
}

/* The routines of --float bcd (rt/lh5801/targets/pc1500/bcd.asm) keep Y and U: only X is free
 * for the call. A comparison leaves the order of the numbers in A, for the flags. */
static int v_bcd(L *m, Prim p)
{
    int k;
    switch (p) {
    case P_BLIT: case P_BFETCH:                 /* the address in X */
        if (!fill(m, 1) || top(0)->kind == IT_COND) return 0;
        for (k = 1; k < nvs; k++)
            if (top(k)->kind == IT_REG && top(k)->r == R_X) {
                while (nvs > k) vg_spill_bottom(&m->b);
                break;
            }
        to_reg(m, 0, R_X);
        call(m, p == P_BLIT ? "rt_b_litx" : "rt_b_fetchx");
        vdrop();
        return 1;
    case P_BEQ: case P_BNE: case P_BLT: case P_BGT: case P_BLE: case P_BGE: case P_BZEQ: case P_BZLT:
        if (nvs >= VS_MAX - 1) vg_spill_bottom(&m->b);
        need_x(m);
        call(m, p == P_BZEQ || p == P_BZLT ? "rt_b_zcls" : "rt_b_cmp");
        ins(m, "CPI     A,%d", p == P_BLT || p == P_BGE ? 255 : p == P_BGT || p == P_BLE || p == P_BZEQ ? 1 : 0);
        cond(m, p == P_BNE || p == P_BGE || p == P_BLE ? "ZR" : "ZS");
        return 1;
    default:
        need_x(m);
        call(m, prim_needs(p));
        return 1;
    }
}

/* ---------------------------------------------------------------- the choice */

int v_prim(L *m, Prim p)
{
    if (p != P_ZEQ && p != P_ZNE && p != P_INVERT && p != P_DROP) materialize(m);
    if (vg_fold(p)) return 1;
    switch (p) {
    case P_DUP: case P_DROP: case P_SWAP: case P_OVER: case P_NIP: case P_TUCK: case P_ROT:
    case P_MROT: case P_TWODUP: case P_TWODROP:
        if (!room(p)) return 0;
        return vg_stackop(&m->b, p);
    case P_DZEQ: case P_DZLT: case P_STOD: case P_DABS: return v_double(m, p);
    case P_PLUS: return v_add(m, 0);
    case P_MINUS: return v_add(m, 1);
    case P_AND: case P_OR: case P_XOR: return v_logic(m, p);
    case P_SLASH: case P_MOD: case P_SLMOD: return v_div(m, p);
    case P_EQ: case P_NE: case P_LT: case P_GT: case P_ULT: case P_UGT: case P_ZEQ: case P_ZNE: case P_ZLT:
        return v_compare(m, p);
    case P_INC: case P_DEC: case P_INC2: case P_DEC2: case P_CELLPLUS: case P_CHARPLUS: case P_CHARS:
    case P_ALIGNED: case P_TWOSTAR: case P_CELLS: case P_NEGATE: case P_INVERT: case P_TWOSLASH:
        return v_unary(m, p);
    case P_FETCH: return v_fetch(m, 0);
    case P_CFETCH: return v_fetch(m, 1);
    case P_STORE: return v_store(m, 0);
    case P_CSTORE: return v_store(m, 1);
    case P_PSTORE: return v_plus_store(m);
    case P_EMIT: return v_emit(m);
    case P_TYPE: return v_type(m);
    case P_CR: case P_SPACE: case P_PAGE:
        ins(m, "LDI     A,%d", p == P_CR ? 10 : p == P_SPACE ? 32 : 12);
        call(m, "rt_emit");
        return 1;
    case P_PAD: case P_TIB: {
        int a = p == P_PAD ? m->b.p->plat->pad : m->b.p->plat->tib;
        if (!a || nvs >= VS_MAX - 1) return 0;
        vpush_const(val_num(a));
        return 1;
    }
    case P_BDUP: case P_BDROP: case P_BSWAP: case P_BOVER: case P_BPLUS: case P_BMINUS: case P_BSTAR:
    case P_BSLASH: case P_BPOW: case P_BNEGATE: case P_BABS: case P_BINT: case P_BSGN: case P_BPI:
    case P_BSQR: case P_BSIN: case P_BCOS: case P_BTAN: case P_BASN: case P_BACS: case P_BATN: case P_BLN:
    case P_BLOG: case P_BEXP: case P_BTEN: case P_BRCP: case P_BRND: case P_BDEG: case P_BDMS:
    case P_DEGREE: case P_RADIAN: case P_GRAD: case P_BEQ: case P_BNE: case P_BLT: case P_BGT: case P_BLE:
    case P_BGE: case P_BZEQ: case P_BZLT: case P_BLIT: case P_BFETCH:
        return v_bcd(m, p);
    default:
        return 0;
    }
}
