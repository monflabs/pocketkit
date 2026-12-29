/* m6502_opt.c - 6502 code generation: the specialised code of the primitives, on the virtual
 * stack (src/gen/vgen.c), with the operands where they are: in the zero-page registers zr0-zr5
 * or as constants, and comparisons left in the flags for the branch that follows. The 6502
 * works on bytes, through A: an operation on a cell is one on its low byte, then on its high
 * byte, with the carry between them (C: 1 when there is no borrow). Its registers being in the
 * zero page, an increment, a shift or a store works on them in place. v_prim returns 0 when it
 * has nothing better than the generic code (m6502_prim.c). */
#include "m6502.h"

static void swap_top2(void) { Item t = vs[nvs - 1]; vs[nvs - 1] = vs[nvs - 2]; vs[nvs - 2] = t; }

/* byte hi of register r, as an operand: "zr1" or "zr1+1" */
static const char *R(int r, int hi)
{
    static char t[4][8];
    static int n;
    char *o = t[n++ & 3];
    snprintf(o, 8, hi ? "%s+1" : "%s", rn[r]);
    return o;
}

/* A byte of an item, as an operand: "zr1+1", or a constant's byte "#12". The last four stay
 * valid. TASM evaluates from left to right, without precedence: an expression is bracketed. */
const char *byte_of(S *m, Item *it, int hi)
{
    static Buf t[4];
    static int n;
    Buf *o = &t[n++ & 3];
    o->n = 0;
    if (it->kind == IT_REG) buf_puts(o, R(it->r, hi));
    else if (!it->v.sym) buf_printf(o, "#%d", (int)(hi ? (cell_of(it->v.n) >> 8) & 0xFF : cell_of(it->v.n) & 0xFF));
    else buf_printf(o, hi ? "#(%s) >> 8" : "#(%s) & $FF", val_expr(m, it->v));
    return o->s;
}

void lda_item(S *m, Item *it, int hi) { ins(m, "lda     %s", byte_of(m, it, hi)); }
void aop(S *m, const char *op, Item *it, int hi) { ins(m, "%-7s %s", op, byte_of(m, it, hi)); }

/* the byte k of an absolute address, as an operand: "1234", "v_x+1" */
static const char *at(S *m, Value v, int k)
{
    static Buf t[4];
    static int n;
    Buf *o = &t[n++ & 3];
    o->n = 0;
    if (v.sym) buf_printf(o, k ? "%s+%d" : "%s", val_expr(m, v), k);
    else buf_printf(o, "%d", (int)((cell_of(v.n) + k) & 0xFFFF));
    return o->s;
}

/* a byte of a constant */
static int cbyte(int32_t n, int hi) { return (int)(hi ? (n >> 8) & 0xFF : n & 0xFF); }

/* ---------------------------------------------------------------- in place, on a register */

/* r += n (a number): INC for 1, DEC for -1, else byte by byte; a zero low byte adds to the high
 * byte only, a zero high byte only carries into it */
static void add_n(S *m, int r, int32_t n)
{
    int lo = cbyte(n, 0), hi = cbyte(n, 1), k;
    if (!lo && !hi) return;
    if (n == 1 || (lo == 1 && !hi)) {
        k = newk(m); ins(m, "inc     %s", R(r, 0)); bk(m, "ne", k); ins(m, "inc     %s", R(r, 1)); klabel(m, k);
        return;
    }
    if (lo == 0xFF && hi == 0xFF) {             /* -1 */
        k = newk(m); ins(m, "lda     %s", R(r, 0)); bk(m, "ne", k); ins(m, "dec     %s", R(r, 1)); klabel(m, k); ins(m, "dec     %s", R(r, 0));
        return;
    }
    if (!lo) {                                  /* the high byte alone */
        if (hi == 1) ins(m, "inc     %s", R(r, 1));
        else if (hi == 0xFF) ins(m, "dec     %s", R(r, 1));
        else { ins(m, "clc"); ins(m, "lda     %s", R(r, 1)); ins(m, "adc     #%d", hi); ins(m, "sta     %s", R(r, 1)); }
        return;
    }
    ins(m, "clc"); ins(m, "lda     %s", R(r, 0)); ins(m, "adc     #%d", lo); ins(m, "sta     %s", R(r, 0));
    if (hi == 0) { k = newk(m); bk(m, "cc", k); ins(m, "inc     %s", R(r, 1)); klabel(m, k); }
    else if (hi == 0xFF) { k = newk(m); bk(m, "cs", k); ins(m, "dec     %s", R(r, 1)); klabel(m, k); }
    else { ins(m, "lda     %s", R(r, 1)); ins(m, "adc     #%d", hi); ins(m, "sta     %s", R(r, 1)); }
}

/* r <<= k (k < 16): a whole byte moved for 8 and more */
static void shl_k(S *m, int r, int k)
{
    if (k >= 8) {
        ins(m, "lda     %s", R(r, 0)); ins(m, "sta     %s", R(r, 1)); ins(m, "lda     #0"); ins(m, "sta     %s", R(r, 0));
        for (k -= 8; k > 0; k--) ins(m, "asl     %s", R(r, 1));
        return;
    }
    for (; k > 0; k--) { ins(m, "asl     %s", R(r, 0)); ins(m, "rol     %s", R(r, 1)); }
}

/* r >>= k, logical (k < 16) */
static void lsr_k(S *m, int r, int k)
{
    if (k >= 8) {
        ins(m, "lda     %s", R(r, 1)); ins(m, "sta     %s", R(r, 0)); ins(m, "lda     #0"); ins(m, "sta     %s", R(r, 1));
        for (k -= 8; k > 0; k--) ins(m, "lsr     %s", R(r, 0));
        return;
    }
    for (; k > 0; k--) { ins(m, "lsr     %s", R(r, 1)); ins(m, "ror     %s", R(r, 0)); }
}

/* r >>= k, arithmetic (k < 16): CMP #80h copies the sign into C, which ROR shifts in */
static void asr_k(S *m, int r, int k)
{
    if (k >= 8) {                               /* the high byte down, its sign spread over it */
        ins(m, "lda     %s", R(r, 1)); ins(m, "sta     %s", R(r, 0));
        ins(m, "asl     a"); ins(m, "lda     #0"); ins(m, "adc     #$FF"); ins(m, "eor     #$FF");
        ins(m, "sta     %s", R(r, 1));
        if (k > 8) ins(m, "lda     %s", R(r, 1));
        for (k -= 8; k > 0; k--) { ins(m, "cmp     #$80"); ins(m, "ror     %s", R(r, 0)); }
        return;
    }
    ins(m, "lda     %s", R(r, 1));              /* A keeps the sign in bit 7 throughout */
    for (; k > 0; k--) { ins(m, "cmp     #$80"); ins(m, "ror     %s", R(r, 1)); ins(m, "ror     %s", R(r, 0)); }
}

static void negate(S *m, int r)
{
    ins(m, "sec");
    ins(m, "lda     #0"); ins(m, "sbc     %s", R(r, 0)); ins(m, "sta     %s", R(r, 0));
    ins(m, "lda     #0"); ins(m, "sbc     %s", R(r, 1)); ins(m, "sta     %s", R(r, 1));
}

/* register d = the item */
static void copy_item(S *m, int d, Item *it)
{
    int hi;
    for (hi = 0; hi < 2; hi++) { lda_item(m, it, hi); ins(m, "sta     %s", R(d, hi)); }
}

/* ---------------------------------------------------------------- arithmetic and logic */

/* is the item the only user of a register of the stack? */
static int is_sole(Item *it) { return it->kind == IT_REG && it->r < NREGS && refs(it->r) == 1; }

/* The register for the result of an operation on the top n items, whose bytes it reads before it
 * writes the same byte of the result: that of an item nothing else uses (the TOS's first), else a
 * free one (-1: none). The operation then takes no copy of an item first. */
static int result_reg(S *m, int n)
{
    int k, r = -1, tos = 0;
    for (k = n - 1; k >= 0; k--)
        if (is_sole(top(k))) { if (r < 0) r = top(k)->r; if (top(k)->r == TOS) tos = 1; }
    if (tos || (r >= 0 && n == 2 && !refs(TOS) && nvs == n)) return TOS;    /* where a call or a return wants it */
    if (r >= 0) return r;
    return get_free(m, 0, n);
}

/* the result of an operation on the top n items, in r */
static void result(int n, int r) { while (n--) vdrop(); vpush_reg(r); }

/* d = the item + n */
static void add_to(S *m, int d, Item *it, int32_t n)
{
    int hi, lo = cbyte(n, 0) != 0;
    if (it->kind == IT_REG && it->r == d) { add_n(m, d, n); return; }
    if (lo) ins(m, "clc");
    for (hi = 0; hi < 2; hi++) {
        lda_item(m, it, hi);
        if (hi && !lo) ins(m, "clc");
        if (hi || lo) ins(m, "adc     #%d", cbyte(n, hi));
        ins(m, "sta     %s", R(d, hi));
    }
}

static int v_add(S *m, int neg)
{
    int r, hi;
    if (!fill(m, 2)) return 0;
    if (top(0)->kind == IT_COND || top(1)->kind == IT_COND) return 0;
    if (!neg && top(1)->kind == IT_CONST && top(0)->kind != IT_CONST) swap_top2();
    if (is_num(top(0))) {
        int32_t n = (int32_t)cell_of(neg ? -(long)num(top(0)) : num(top(0)));
        vdrop();
        if (top(0)->kind == IT_CONST) { top(0)->v.n = cell_of(top(0)->v.n + n); return 1; }     /* an address + n */
        if (!n) return 1;
        r = result_reg(m, 1);
        if (r < 0) { r = own_any(m, 0); if (r < 0) { vpush_const(val_num(cell_of(neg ? -(long)n : n))); return 0; } }
        add_to(m, r, top(0), n);
        result(1, r);
        return 1;
    }
    if (top(0)->kind == IT_CONST && top(1)->kind == IT_CONST) return 0;
    r = result_reg(m, 2);
    if (r < 0) return 0;
    ins(m, neg ? "sec" : "clc");
    for (hi = 0; hi < 2; hi++) { lda_item(m, top(1), hi); aop(m, neg ? "sbc" : "adc", top(0), hi); ins(m, "sta     %s", R(r, hi)); }
    result(2, r);
    return 1;
}

/* AND OR XOR, byte by byte: a byte that a constant leaves as it is costs nothing in place, one
 * that it sets costs a store */
static int v_logic(S *m, Prim p)
{
    const char *op = p == P_AND ? "and" : p == P_OR ? "ora" : "eor";
    int r, hi;
    if (!fill(m, 2)) return 0;
    if (top(0)->kind == IT_COND || top(1)->kind == IT_COND) return 0;
    if (top(1)->kind == IT_CONST && top(0)->kind != IT_CONST) swap_top2();
    if (top(1)->kind == IT_CONST) return 0;
    r = result_reg(m, 2);
    if (r < 0) return 0;
    if (is_num(top(0))) {
        int32_t n = num(top(0));
        int in_place = top(1)->r == r;
        for (hi = 0; hi < 2; hi++) {
            int k = cbyte(n, hi), same = (p == P_AND && k == 0xFF) || (p != P_AND && k == 0);
            if (same && in_place) continue;
            if (p == P_AND && k == 0) ins(m, "lda     #0");
            else if (p == P_OR && k == 0xFF) ins(m, "lda     #$FF");
            else { lda_item(m, top(1), hi); if (!same) ins(m, "%s     #%d", op, k); }
            ins(m, "sta     %s", R(r, hi));
        }
    } else
        for (hi = 0; hi < 2; hi++) { lda_item(m, top(1), hi); aop(m, op, top(0), hi); ins(m, "sta     %s", R(r, hi)); }
    result(2, r);
    return 1;
}

/* x addr @ and the operation after it, + - AND OR or XOR: the cell is its operand in memory */
int v_fetch_op(S *m, Def *d, int i)
{
    int p = i + 1 < d->code.n && d->code.a[i + 1].op == I_PRIM ? (int)d->code.a[i + 1].a : -1, r, hi;
    const char *op = p == P_PLUS ? "adc" : p == P_MINUS ? "sbc" : p == P_AND ? "and" : p == P_OR ? "ora" : p == P_XOR ? "eor" : NULL;
    if (!op) return 0;
    materialize(m);
    if (!fill(m, 2) || top(1)->kind == IT_COND) return 0;
    if (top(0)->kind == IT_REG && !is_sole(top(1))) {       /* not over the address: it is read twice */
        r = get_free(m, 0, 2);
    } else if (is_sole(top(1))) r = top(1)->r;
    else r = get_free(m, 0, 2);
    if (r < 0) return 0;
    if (p == P_PLUS || p == P_MINUS) ins(m, p == P_PLUS ? "clc" : "sec");
    if (top(0)->kind == IT_REG) ins(m, "ldy     #0");
    for (hi = 0; hi < 2; hi++) {
        if (hi && top(0)->kind == IT_REG) ins(m, "iny");
        lda_item(m, top(1), hi);
        if (top(0)->kind == IT_REG) ins(m, "%s     (%s),y", op, rn[top(0)->r]); else ins(m, "%s     %s", op, at(m, top(0)->v, hi));
        ins(m, "sta     %s", R(r, hi));
    }
    result(2, r);
    return 1;
}

/* * by a constant of at most three more set bits than its lowest: shifts and adds, in place
 * (Horner's scheme on the bits above the trailing zeros, which are a last shift) */
static int v_star(S *m)
{
    uint32_t c;
    int t = 0, b, k, adds = 0, r, hi;
    if (!fill(m, 2)) return 0;
    if (is_num(top(1)) && !is_num(top(0))) swap_top2();
    if (!is_num(top(0)) || top(1)->kind != IT_REG) return 0;
    c = (uint32_t)num(top(0)) & 0xFFFF;
    if (c == 0) { vdrop(); vdrop(); vpush_const(val_num(0)); return 1; }
    if (c == 1) { vdrop(); return 1; }
    if (c == 0xFFFF) { r = own_any(m, 1); if (r < 0) return 0; vdrop(); negate(m, r); return 1; }
    while (!(c & 1)) { c >>= 1; t++; }
    for (b = 0; c >> (b + 1); b++) ;            /* the top bit of c */
    for (k = 0; k < b; k++) if (c >> k & 1) adds++;
    if (adds > 3) return 0;
    r = own_any(m, 1);
    if (r < 0) return 0;
    vdrop();
    if (b) { ins(m, "lda     %s", R(r, 0)); ins(m, "sta     zw"); ins(m, "lda     %s", R(r, 1)); ins(m, "sta     zw+1"); }
    for (k = b - 1; k >= 0; k--) {
        shl_k(m, r, 1);
        if (c >> k & 1) {
            ins(m, "clc");
            for (hi = 0; hi < 2; hi++) { ins(m, "lda     %s", R(r, hi)); ins(m, "adc     zw%s", hi ? "+1" : ""); ins(m, "sta     %s", R(r, hi)); }
        }
    }
    shl_k(m, r, t);
    return 1;
}

/* the quotient of a symmetric division by 2^k: 2^k - 1 added to a negative dividend first */
static void quot_pow2(S *m, int r, int k)
{
    int j = newk(m);
    ins(m, "lda     %s", R(r, 1));
    bk(m, "pl", j);
    add_n(m, r, (int32_t)((1L << k) - 1));
    klabel(m, j);
    asr_k(m, r, k);
}

/* / MOD /MOD by a power of two, 2 to 16384 (symmetric, as the routines) */
static int v_div(S *m, Prim p)
{
    int32_t c, mask;
    int k, r, q, j, hi;
    if (!fill(m, 2) || !is_num(top(0)) || top(1)->kind != IT_REG) return 0;
    c = num(top(0));
    for (k = 1; k <= 14 && c != (int32_t)(1L << k); k++) ;
    if (k > 14) return 0;
    mask = (int32_t)((1L << k) - 1);
    r = own_any(m, 1);
    if (r < 0) return 0;
    if (p == P_SLASH) { vdrop(); quot_pow2(m, r, k); return 1; }
    q = -1;
    if (p == P_SLMOD) {
        q = get_free(m, 1 << r, 2);
        if (q < 0) return 0;
        r = top(1)->r;                          /* spilling may have moved the stack */
    }
    vdrop();
    /* zw = the dividend rounded toward zero to a multiple of 2^k: the quotient times 2^k */
    j = newk(m);
    ins(m, "lda     %s", R(r, 0)); ins(m, "sta     zw");
    ins(m, "lda     %s", R(r, 1)); ins(m, "sta     zw+1");
    bk(m, "pl", j);
    ins(m, "clc");
    ins(m, "lda     zw"); ins(m, "adc     #%d", cbyte(mask, 0)); ins(m, "sta     zw");
    ins(m, "lda     zw+1"); ins(m, "adc     #%d", cbyte(mask, 1)); ins(m, "sta     zw+1");
    klabel(m, j);
    for (hi = 0; hi < 2; hi++) {
        int b = cbyte(~mask, hi);
        if (b == 0xFF) continue;
        if (b == 0) { ins(m, "lda     #0"); ins(m, "sta     zw%s", hi ? "+1" : ""); continue; }
        ins(m, "lda     zw%s", hi ? "+1" : ""); ins(m, "and     #%d", b); ins(m, "sta     zw%s", hi ? "+1" : "");
    }
    if (q >= 0) {                               /* the quotient: zw >> k */
        ins(m, "lda     zw"); ins(m, "sta     %s", R(q, 0));
        ins(m, "lda     zw+1"); ins(m, "sta     %s", R(q, 1));
        asr_k(m, q, k);
    }
    ins(m, "sec");                              /* the remainder: the dividend - zw */
    for (hi = 0; hi < 2; hi++) { ins(m, "lda     %s", R(r, hi)); ins(m, "sbc     zw%s", hi ? "+1" : ""); ins(m, "sta     %s", R(r, hi)); }
    if (q >= 0) vpush_reg(q);
    return 1;
}

/* LSHIFT RSHIFT by a constant */
static int v_shift(S *m, Prim p)
{
    uint32_t n;
    int r;
    if (!fill(m, 2) || !is_num(top(0)) || top(1)->kind != IT_REG) return 0;
    n = (uint32_t)num(top(0)) & 0xFFFF;
    if (n >= 16) { vdrop(); vdrop(); vpush_const(val_num(0)); return 1; }
    r = own_any(m, 1);
    if (r < 0) return 0;
    vdrop();
    if (p == P_LSHIFT) shl_k(m, r, (int)n); else lsr_k(m, r, (int)n);
    return 1;
}

/* MAX MIN UMAX UMIN, in place: the first item stays when the comparison keeps it, else the
 * second is copied over it */
static int v_keep_if(S *m, Prim p)
{
    int r, k, sgn = p == P_MAX || p == P_MIN;
    Item y;
    if (!fill(m, 2)) return 0;
    if (top(0)->kind == IT_COND || top(1)->kind == IT_COND) return 0;
    if (top(1)->kind == IT_CONST) swap_top2();  /* commutative: the register first */
    if (top(1)->kind != IT_REG) return 0;
    r = own_any(m, 1);
    if (r < 0) return 0;
    y = *top(0);
    k = newk(m);
    ins(m, "lda     %s", R(r, 0)); aop(m, "cmp", &y, 0);       /* r - y */
    ins(m, "lda     %s", R(r, 1)); aop(m, "sbc", &y, 1);
    if (sgn) {                                  /* the sign of r - y, corrected on an overflow */
        int v = newk(m);
        bk(m, "vc", v); ins(m, "eor     #$80"); klabel(m, v);
        bk(m, p == P_MAX ? "pl" : "mi", k);     /* r >= y keeps r for MAX, r < y for MIN */
    } else bk(m, p == P_UMAX ? "cs" : "cc", k);
    copy_item(m, r, &y);
    klabel(m, k);
    vdrop();
    return 1;
}

void cond(S *m, const char *cc)
{
    m->nzcc = cc[0] == 'e' || cc[0] == 'n' || cc[0] == 'm' || cc[0] == 'p';
    vpush_cond(cc);
}

/* Z = (the item at depth 0) == 0, the item consumed */
int v_test_zero(Gen *gb)
{
    S *m = (S *)gb;
    Item *t;
    if (!nvs || (t = top(0))->kind != IT_REG) return 0;
    m->nzcc = 1;
    ins(m, "lda     %s", R(t->r, 0));
    ins(m, "ora     %s", R(t->r, 1));
    vdrop();
    return 1;
}

static int v_compare(S *m, Prim p)
{
    Item x, y;
    int k;
    if (p == P_ZEQ || p == P_ZNE || p == P_ZLT) {
        if (!fill(m, 1)) return 0;
        if (top(0)->kind == IT_COND) {
            if (p == P_ZEQ) { top(0)->cc = inv_cc(top(0)->cc); return 1; }
            if (p == P_ZNE) return 1;
            materialize(m);
        }
        if (top(0)->kind != IT_REG) return 0;
        if (p == P_ZLT) {                       /* the sign of the high byte */
            ins(m, "lda     %s", R(top(0)->r, 1));
            vdrop();
            cond(m, "mi");
            return 1;
        }
        v_test_zero(&m->b);
        cond(m, p == P_ZEQ ? "eq" : "ne");
        return 1;
    }
    if (p == P_ZGT) {                           /* 0 < x */
        if (!fill(m, 1) || top(0)->kind != IT_REG) return 0;
        if (nvs >= VS_MAX) return 0;
        vpush_const(val_num(0));
        swap_top2();
        p = P_LT;
    }
    if (!fill(m, 2)) return 0;
    if (top(0)->kind == IT_COND || top(1)->kind == IT_COND) return 0;
    if (p == P_EQ || p == P_NE) {
        if (top(1)->kind == IT_CONST) swap_top2();
        x = *top(1); y = *top(0);
        if (x.kind != IT_REG) return 0;
        if (is_num(&y) && num(&y) == 0) {
            vdrop();
            v_test_zero(&m->b);
            cond(m, p == P_EQ ? "eq" : "ne");
            return 1;
        }
        k = newk(m);
        ins(m, "lda     %s", R(x.r, 0)); aop(m, "cmp", &y, 0);
        bk(m, "ne", k);
        ins(m, "lda     %s", R(x.r, 1)); aop(m, "cmp", &y, 1);
        klabel(m, k);
        vdrop(); vdrop();
        cond(m, p == P_EQ ? "eq" : "ne");
        return 1;
    }
    if (p != P_LT && p != P_GT && p != P_ULT && p != P_UGT) return 0;
    /* x < y; x > y is y < x */
    x = *top(1); y = *top(0);
    if (p == P_GT || p == P_UGT) { Item t = x; x = y; y = t; }
    if (x.kind == IT_CONST && y.kind == IT_CONST) return 0;
    vdrop(); vdrop();
    if (p == P_LT || p == P_GT) {
        if (is_num(&y) && num(&y) == 0) {       /* x < 0: its sign */
            lda_item(m, &x, 1);
            cond(m, "mi");
            return 1;
        }
        lda_item(m, &x, 0); aop(m, "cmp", &y, 0);
        lda_item(m, &x, 1); aop(m, "sbc", &y, 1);
        k = newk(m);                            /* the sign of x - y, inverted on an overflow */
        bk(m, "vc", k);
        ins(m, "eor     #$80");
        klabel(m, k);
        cond(m, "mi");
        return 1;
    }
    if (is_num(&y) && cbyte(num(&y), 0) == 0) {    /* U< 256n: the high bytes decide */
        lda_item(m, &x, 1); aop(m, "cmp", &y, 1);
    } else {
        lda_item(m, &x, 0); aop(m, "cmp", &y, 0);
        lda_item(m, &x, 1); aop(m, "sbc", &y, 1);
    }
    cond(m, "cc");                              /* a borrow: x < y */
    return 1;
}

static int v_unary(S *m, Prim p)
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
        r = result_reg(m, 1);
        if (r < 0) return 0;
        add_to(m, r, top(0), n);
        result(1, r);
        return 1;
    }
    case P_CHARS: case P_ALIGNED: return 1;
    case P_TWOSTAR: case P_CELLS: case P_NEGATE: case P_INVERT: case P_TWOSLASH: case P_ABS:
        if (top(0)->kind != IT_REG) return 0;
        if (!is_sole(top(0)) && p != P_ABS && (r = get_free(m, 0, 1)) >= 0) {      /* into another register */
            Item *x = top(0);
            int hi;
            if (p == P_TWOSLASH) {
                lda_item(m, x, 1); ins(m, "cmp     #$80"); ins(m, "ror     a"); ins(m, "sta     %s", R(r, 1));
                lda_item(m, x, 0); ins(m, "ror     a"); ins(m, "sta     %s", R(r, 0));
            } else for (hi = 0; hi < 2; hi++) {
                if (p == P_NEGATE) { if (!hi) ins(m, "sec"); ins(m, "lda     #0"); aop(m, "sbc", x, hi); }
                else {
                    lda_item(m, x, hi);
                    ins(m, p == P_INVERT ? "eor     #$FF" : hi ? "rol     a" : "asl     a");
                }
                ins(m, "sta     %s", R(r, hi));
            }
            result(1, r);
            return 1;
        }
        r = own_any(m, 0);
        if (r < 0) return 0;
        switch (p) {
        case P_NEGATE: negate(m, r); break;
        case P_ABS: {
            int k = newk(m);
            ins(m, "lda     %s", R(r, 1));
            bk(m, "pl", k);
            negate(m, r);
            klabel(m, k);
            break;
        }
        case P_INVERT:
            ins(m, "lda     %s", R(r, 0)); ins(m, "eor     #$FF"); ins(m, "sta     %s", R(r, 0));
            ins(m, "lda     %s", R(r, 1)); ins(m, "eor     #$FF"); ins(m, "sta     %s", R(r, 1));
            break;
        case P_TWOSLASH: asr_k(m, r, 1); break;
        default: shl_k(m, r, 1); break;         /* 2* CELLS */
        }
        return 1;
    default:
        return 0;
    }
}

/* ---------------------------------------------------------------- memory and output */

/* @ and C@: at a constant address, LDA there; through a register, (zrN),Y */
static int v_fetch(S *m, int byte)
{
    Item *t;
    int r, d;
    if (!fill(m, 1)) return 0;
    t = top(0);
    if (t->kind == IT_COND) return 0;
    if (t->kind == IT_CONST) {
        Value a = t->v;
        r = get_free(m, 0, 1);
        if (r < 0) return 0;
        vdrop();
        ins(m, "lda     %s", at(m, a, 0)); ins(m, "sta     %s", R(r, 0));
        if (byte) ins(m, "lda     #0"); else ins(m, "lda     %s", at(m, a, 1));
        ins(m, "sta     %s", R(r, 1));
        vpush_reg(r);
        return 1;
    }
    if (byte) {
        r = result_reg(m, 1);
        if (r < 0) return 0;
        ins(m, "ldy     #0"); ins(m, "lda     (%s),y", rn[top(0)->r]); ins(m, "sta     %s", R(r, 0)); ins(m, "sty     %s", R(r, 1));
        result(1, r);
        return 1;
    }
    /* a cell: into a free register when there is one, so the address can stay where it is
       (DUP @); else the low byte waits in zw */
    r = t->r;
    d = !is_sole(t) ? vs_free_reg(m->b.vops->order, m->b.vops->norder, 1 << r) : -1;
    if (d >= 0) {
        vdrop();
        ins(m, "ldy     #0"); ins(m, "lda     (%s),y", rn[r]); ins(m, "sta     %s", R(d, 0));
        ins(m, "iny"); ins(m, "lda     (%s),y", rn[r]); ins(m, "sta     %s", R(d, 1));
        vpush_reg(d);
        return 1;
    }
    r = own_any(m, 0);
    if (r < 0) return 0;
    ins(m, "ldy     #0"); ins(m, "lda     (%s),y", rn[r]); ins(m, "sta     zw");
    ins(m, "iny"); ins(m, "lda     (%s),y", rn[r]); ins(m, "sta     %s", R(r, 1));
    ins(m, "lda     zw"); ins(m, "sta     %s", R(r, 0));
    return 1;
}

/* ( x addr -- ): ! and C! */
static int v_store(S *m, int byte)
{
    Item x, a;
    if (!fill(m, 2)) return 0;
    x = *top(1); a = *top(0);
    if (x.kind == IT_COND || a.kind == IT_COND) return 0;
    if (a.kind == IT_CONST) {
        lda_item(m, &x, 0); ins(m, "sta     %s", at(m, a.v, 0));
        if (!byte) {
            if (x.kind != IT_CONST || cbyte(cell_of(x.v.n), 0) != cbyte(cell_of(x.v.n), 1) || x.v.sym) lda_item(m, &x, 1);
            ins(m, "sta     %s", at(m, a.v, 1));
        }
        vdrop(); vdrop();
        return 1;
    }
    ins(m, "ldy     #0");
    lda_item(m, &x, 0); ins(m, "sta     (%s),y", rn[a.r]);
    if (!byte) { ins(m, "iny"); lda_item(m, &x, 1); ins(m, "sta     (%s),y", rn[a.r]); }
    vdrop(); vdrop();
    return 1;
}

/* ( n addr -- ) +! in place: at a constant address, or through a register */
static int v_plus_store(S *m)
{
    Item n, a;
    int hi, k;
    if (!fill(m, 2)) return 0;
    n = *top(1); a = *top(0);
    if (a.kind == IT_COND || n.kind == IT_COND) return 0;
    if (a.kind == IT_CONST) {
        if (is_num(&n)) {
            int32_t v = num(&n);
            if (v == 0) { vdrop(); vdrop(); return 1; }
            if (v == 1) {
                k = newk(m);
                ins(m, "inc     %s", at(m, a.v, 0)); bk(m, "ne", k); ins(m, "inc     %s", at(m, a.v, 1)); klabel(m, k);
                vdrop(); vdrop();
                return 1;
            }
            if (cbyte(v, 1) == 0) {             /* a byte, and the carry into the high byte */
                k = newk(m);
                ins(m, "clc"); ins(m, "lda     %s", at(m, a.v, 0)); ins(m, "adc     #%d", cbyte(v, 0)); ins(m, "sta     %s", at(m, a.v, 0));
                bk(m, "cc", k); ins(m, "inc     %s", at(m, a.v, 1)); klabel(m, k);
                vdrop(); vdrop();
                return 1;
            }
        }
        ins(m, "clc");
        for (hi = 0; hi < 2; hi++) { ins(m, "lda     %s", at(m, a.v, hi)); aop(m, "adc", &n, hi); ins(m, "sta     %s", at(m, a.v, hi)); }
        vdrop(); vdrop();
        return 1;
    }
    ins(m, "ldy     #0");
    ins(m, "clc");
    for (hi = 0; hi < 2; hi++) {
        if (hi) ins(m, "iny");
        ins(m, "lda     (%s),y", rn[a.r]); aop(m, "adc", &n, hi); ins(m, "sta     (%s),y", rn[a.r]);
    }
    vdrop(); vdrop();
    return 1;
}

/* ON OFF ( addr -- ) */
static int v_on_off(S *m, int on)
{
    Item a;
    if (!fill(m, 1)) return 0;
    a = *top(0);
    if (a.kind == IT_COND) return 0;
    ins(m, "lda     #%s", on ? "$FF" : "0");
    if (a.kind == IT_CONST) { ins(m, "sta     %s", at(m, a.v, 0)); ins(m, "sta     %s", at(m, a.v, 1)); }
    else { ins(m, "ldy     #0"); ins(m, "sta     (%s),y", rn[a.r]); ins(m, "iny"); ins(m, "sta     (%s),y", rn[a.r]); }
    vdrop();
    return 1;
}

/* rt_emit takes the character in A and keeps every register and the zero page: the stack
 * stays where it is */
static int v_emit(S *m)
{
    Item *t;
    if (!fill(m, 1)) return 0;
    t = top(0);
    if (t->kind == IT_COND) return 0;
    lda_item(m, t, 0);
    call(m, "rt_emit");
    vdrop();
    return 1;
}

/* rt_typer takes the address in zw and the length in the cell after it, scratch bytes that hold no
 * item, and keeps zr0-zr5: the stack under the operands stays where it is. With an
 * operand still in memory, the generic code (rt_type, on the canonical stack) is shorter. */
static int v_type(S *m)
{
    static const char *const at[4] = { "zw", "zw+1", "zw+2", "zw+3" };
    int d, hi;
    if (nvs < 2 || top(0)->kind == IT_COND || top(1)->kind == IT_COND) return 0;
    for (d = 1; d >= 0; d--)
        for (hi = 0; hi < 2; hi++) {
            lda_item(m, top(d), hi);
            ins(m, "sta     %s", at[(d ? 0 : 2) + hi]);
        }
    call(m, "rt_typer");
    vdrop(); vdrop();
    return 1;
}

/* C@ followed by a byte test: the byte in A, compared there, the result in the flags. Handles
 * C@ n = / <> / < / > / U< / U> (0 <= n <= 255), C@ 0= / 0<> and C@ IF. Returns the IR ops
 * after i that it consumed, or -1 when it does not apply. */
int v_cfetch_test(S *m, Def *d, int i)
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
            case P_EQ: cc = "eq"; break;
            case P_NE: cc = "ne"; break;
            case P_LT: case P_ULT: cc = "cc"; break;           /* both 0..255 */
            case P_GT: case P_UGT: if (k < 255) { cc = "cs"; k++; } break;
            default: break;
            }
        }
    } else if (n1->op == I_PRIM && (n1->a == P_ZEQ || n1->a == P_ZNE)) {
        used = 1; cc = n1->a == P_ZEQ ? "eq" : "ne";
    } else if (n1->op == I_0BRANCH) {
        used = 0; cc = "ne";
    }
    if (!cc) return -1;
    materialize(m);
    if (!fill(m, 1)) return -1;
    t = top(0);
    if (t->kind == IT_COND) return -1;
    if (t->kind == IT_CONST) ins(m, "lda     %s", at(m, t->v, 0));
    else { ins(m, "ldy     #0"); ins(m, "lda     (%s),y", rn[t->r]); }
    vdrop();
    if (cp) ins(m, "cmp     #%d", k);
    cond(m, cc);
    return used;
}

/* a constant onto the stack: PAD, TIB, BASE */
static int push_value(Value v)
{
    if (nvs >= VS_MAX - 1) return 0;
    vpush_const(v);
    return 1;
}

/* ---------------------------------------------------------------- doubles */

/* D0= D0< S>D DABS, in registers */
static int v_double(S *m, Prim p)
{
    int k, r, s;
    if (p == P_DZEQ || p == P_DZLT) {
        int how = vg_dtest(&m->b, &p);
        if (how != 2) return how == 1 ? v_compare(m, p) : how;
        ins(m, "lda     %s", R(top(0)->r, 0)); ins(m, "ora     %s", R(top(0)->r, 1));
        ins(m, "ora     %s", R(top(1)->r, 0)); ins(m, "ora     %s", R(top(1)->r, 1));
        vdrop(); vdrop();
        cond(m, "eq");
        return 1;
    }
    if (p == P_STOD) {
        if (m->b.p->opt_size) return 0;
        if (!fill(m, 1) || top(0)->kind != IT_REG || nvs >= VS_MAX - 1) return 0;
        s = get_free(m, 0, 1);
        if (s < 0) return 0;
        r = top(0)->r;
        k = newk(m);
        ins(m, "ldy     #0"); ins(m, "lda     %s", R(r, 1)); ins(m, "bpl     %s__k%d", m->b.wl, k); ins(m, "dey");
        klabel(m, k);
        ins(m, "sty     %s", R(s, 0)); ins(m, "sty     %s", R(s, 1));
        vpush_reg(s);
        return 1;
    }
    if (m->b.p->opt_size || !fill(m, 2) || (s = own_any(m, 1)) < 0 || (r = own_any(m, 0)) < 0) return 0;
    s = top(1)->r;
    k = newk(m);
    ins(m, "lda     %s", R(r, 1)); ins(m, "bpl     %s__k%d", m->b.wl, k);
    negate(m, s);
    ins(m, "lda     #0"); ins(m, "sbc     %s", R(r, 0)); ins(m, "sta     %s", R(r, 0));
    ins(m, "lda     #0"); ins(m, "sbc     %s", R(r, 1)); ins(m, "sta     %s", R(r, 1));
    klabel(m, k);
    return 1;
}

/* ---------------------------------------------------------------- the choice */

int v_prim(S *m, Prim p)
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
    case P_MAX: case P_MIN: case P_UMAX: case P_UMIN: return v_keep_if(m, p);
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
    case P_ON: return v_on_off(m, 1);
    case P_OFF: return v_on_off(m, 0);
    case P_EMIT: return v_emit(m);
    case P_TYPE: return v_type(m);
    case P_CR: case P_SPACE: case P_PAGE:
        ins(m, "lda     #%d", p == P_CR ? 10 : p == P_SPACE ? 32 : 12);
        call(m, "rt_emit");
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
