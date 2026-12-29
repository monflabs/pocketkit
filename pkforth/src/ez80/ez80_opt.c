/* ez80_opt.c - eZ80 code generation: the specialised code of the primitives, on the virtual
 * stack (src/gen/vgen.c), with the operands where they are: HL, DE, BC or a constant, and
 * comparisons left in the flags for the branch that follows. The eZ80 has no instruction that
 * reaches a register's top byte: shifts to the right do it in memory, under the data stack, and
 * 24-bit AND, OR and XOR are runtime routines (but with a constant that leaves the top byte
 * alone). v_prim returns 0 when it has nothing better than the generic code (ez80_prim.c). */
#include "ez80.h"

static void swap_top2(void) { Item t = vs[nvs - 1]; vs[nvs - 1] = vs[nvs - 2]; vs[nvs - 2] = t; }

/* r = 0 (or a / sbc hl, hl for HL: 2 bytes instead of 4) */
void clear_reg(E *e, int r)
{
    if (r == R_HL) { ins(e, "or      a"); ins(e, "sbc     hl, hl"); }
    else ins(e, "ld      %s, 0", rn[r]);
}

static void inc_dec(E *e, int r, int n)
{
    while (n > 0) { ins(e, "inc     %s", rn[r]); n--; }
    while (n < 0) { ins(e, "dec     %s", rn[r]); n++; }
}

/* The item at depth dh in HL (owned: alone there, to be changed), the item at depth ds in
 * another register, which is returned; -1 if there is no room. */
int pair(E *e, int dh, int ds, int owned)
{
    Item *s = top(ds);
    int f;
    if (top(dh)->kind == IT_COND || s->kind == IT_COND) return -1;
    if (s->kind == IT_REG && s->r == R_HL) {
        Item *h = top(dh);
        if (h->kind == IT_REG && h->r == R_DE && refs(R_HL) == 1 && refs(R_DE) == 1) {
            ins(e, "ex      de, hl");
            h->r = R_HL;
            s->r = R_DE;
        } else {
            f = get_free(e, 1 << R_HL, 2);
            if (f < 0) return -1;
            s = top(ds);
            ins(e, "push    hl"); ins(e, "pop     %s", rn[f]);
            s->r = f;
        }
    }
    if (owned ? !own(e, dh, R_HL) : !to_reg(e, dh, R_HL)) return -1;
    s = top(ds);
    if (s->kind == IT_REG && s->r == R_HL) {        /* the same item twice (DUP =) */
        f = get_free(e, 1 << R_HL, 2);
        if (f < 0) return -1;
        s = top(ds);
        ins(e, "push    hl"); ins(e, "pop     %s", rn[f]);
        s->r = f;
    }
    if (s->kind == IT_CONST) {
        f = get_free(e, 1 << R_HL, 2);
        if (f < 0) return -1;
        s = top(ds);
        ins(e, "ld      %s, %s", rn[f], val_expr(e, s->v));
        s->kind = IT_REG;
        s->r = f;
    }
    return s->r;
}

/* ---------------------------------------------------------------- arithmetic and logic */

static int v_add(E *e, int neg)
{
    Item *a, *b;
    int r, s;
    if (!fill(e, 2)) return 0;
    if (!neg && top(1)->kind == IT_CONST && top(0)->kind != IT_CONST) swap_top2();
    a = top(1); b = top(0);
    if (!neg && a->kind == IT_REG && b->kind == IT_REG && b->r == R_HL && a->r != R_HL) { swap_top2(); a = top(1); b = top(0); }
    if (is_num(b)) {
        int32_t n = (int32_t)cell_of(neg ? -(long)num(b) : num(b));
        if (a->kind == IT_CONST) { a->v.n = cell_of(a->v.n + n); vdrop(); return 1; }     /* an address + n */
        if (n >= -4 && n <= 4) {
            r = own_any(e, 1);
            if (r < 0) return 0;
            inc_dec(e, r, n);
            vdrop();
            return 1;
        }
    }
    s = pair(e, 1, 0, 1);
    if (s < 0) return 0;
    if (neg) { ins(e, "or      a"); ins(e, "sbc     hl, %s", rn[s]); }
    else ins(e, "add     hl, %s", rn[s]);
    vdrop();
    return 1;
}

/* The operands of a routine that works in registers: the second item in DE, the top one in HL,
 * no other item there. The routine keeps BC. */
static int hl_de(E *e)
{
    if (!fill(e, 2) || top(0)->kind == IT_COND || top(1)->kind == IT_COND) return 0;
    if (!own(e, 1, R_DE) || !own(e, 0, R_HL)) return 0;
    return top(1)->kind == IT_REG && top(1)->r == R_DE && refs(R_DE) == 1;
}

/* AND with a byte mask: the low byte through A; OR and XOR with 0, AND with -1: nothing. A
 * constant that does not change the top byte (OR and XOR: 0 to 65535, AND: -65536 to -1): the
 * low bytes through A */
static int v_logic(E *e, Prim p)
{
    int32_t n;
    int r;
    if (!fill(e, 2)) return 0;
    if (is_num(top(1)) && !is_num(top(0))) swap_top2();
    if (!is_num(top(0)) || top(1)->kind == IT_CONST) goto call;
    n = num(top(0));
    if ((p == P_AND && n == -1) || (p != P_AND && n == 0)) { vdrop(); return 1; }
    if (p == P_AND ? n < 0 && n >= -65536 : n > 0 && n <= 65535) {
        int skip = p == P_AND ? 255 : 0, b;
        const char *op = p == P_AND ? "and" : p == P_OR ? "or" : "xor";
        r = own_any(e, 1);
        if (r < 0) return 0;
        vdrop();
        for (b = 0; b < 2; b++) {
            const char *rb = b ? rh[r] : rl[r];
            int m = (int)(n >> 8 * b & 255);
            if (m == skip) continue;
            ins(e, "ld      a, %s", rb);
            ins(e, "%-7s %d", op, m);
            ins(e, "ld      %s, a", rb);
        }
        return 1;
    }
    if (p != P_AND || n < 0 || n > 255) goto call;
    r = own_any(e, 1);
    if (r < 0) return 0;
    vdrop();
    ins(e, "ld      a, %s", rl[r]);
    ins(e, "and     %d", (int)n);
    clear_reg(e, r);
    ins(e, "ld      %s, a", rl[r]);
    return 1;
call:
    if (!hl_de(e)) return 0;
    ins(e, "call    %s", p == P_AND ? "rt_and" : p == P_OR ? "rt_or" : "rt_xor");
    vdrop(); vdrop();
    vpush_reg(R_HL);
    return 1;
}

/* ---------------------------------------------------------------- * / and shifts */

/* n * c, c = m * 2^t with m odd, by doublings and additions: HL = n, a free register holds n for
 * the bits of m below its top one. The routine takes about 80 cycles, a doubling 1. */
static int v_star(E *e)
{
    int32_t n;
    int t = 0, b, r = -1, bytes = 0, m;
    if (!fill(e, 2)) return 0;
    if (is_num(top(1)) && !is_num(top(0))) swap_top2();
    if (is_num(top(0)) && top(1)->kind == IT_REG && (n = num(top(0))) > 1) {
        while (!(n & 1)) { n >>= 1; t++; }
        for (m = n; m > 1; m >>= 1) bytes += 1 + (m & 1);
        bytes += t + (n > 1 ? 2 : 0);
        if (bytes <= (e->b.p->opt_size ? 5 : 20)) {
            if (!own(e, 1, R_HL)) return 0;
            if (n > 1) {
                r = get_free(e, 1 << R_HL, 2);
                if (r < 0) goto call;
                ins(e, "push    hl"); ins(e, "pop     %s", rn[r]);
            }
            vdrop();
            for (b = 22; !(n >> b & 1); b--) ;
            while (--b >= 0) {
                ins(e, "add     hl, hl");
                if (n >> b & 1) ins(e, "add     hl, %s", rn[r]);
            }
            while (t--) ins(e, "add     hl, hl");
            return 1;
        }
    }
call:
    if (!hl_de(e)) return 0;
    ins(e, "call    rt_mul");
    vdrop(); vdrop();
    vpush_reg(R_HL);
    return 1;
}

/* HL shifted right k times (1 to 15), its bit 23 kept (arith) or 0 coming in: the top byte in A.
 * stored: HL is at (IX-3) already */
static void shift_right(E *e, int k, int arith, int stored)
{
    if (k >= 8) {
        ins(e, "ld      (ix-4), hl");
        if (arith) { ins(e, "ld      a, (ix-2)"); ins(e, "rla"); ins(e, "sbc     a, a"); }
        else ins(e, "xor     a");
        ins(e, "ld      (ix-1), a");
        ins(e, "ld      hl, (ix-3)");
        if (!(k -= 8)) return;
    } else {
        if (!stored) ins(e, "ld      (ix-3), hl");
        ins(e, "ld      a, (ix-1)");
    }
    while (k--) { ins(e, arith ? "sra     a" : "srl     a"); ins(e, "rr      h"); ins(e, "rr      l"); }
    ins(e, "ld      (ix-3), hl"); ins(e, "ld      (ix-1), a"); ins(e, "ld      hl, (ix-3)");
}

/* LSHIFT and RSHIFT by a constant */
static int v_shift(E *e, Prim p)
{
    int32_t k;
    if (!fill(e, 2) || !is_num(top(0)) || top(1)->kind != IT_REG) return 0;
    k = num(top(0));
    if (k < 0 || k > (e->b.p->opt_size ? 4 : p == P_LSHIFT ? 23 : 15)) return 0;
    if (p == P_RSHIFT && k > 0 && e->b.p->opt_size) return 0;
    if (!own(e, 1, R_HL)) return 0;
    vdrop();
    if (p == P_RSHIFT && k) shift_right(e, (int)k, 0, 0);
    else while (k--) ins(e, "add     hl, hl");
    return 1;
}

/* HL / 2^k, rounded toward zero: 2^k-1 added before the shift when it is negative */
static void quot_pow2(E *e, int k)
{
    int j = gen_newlab(&e->b), f = vg_free_reg(&e->b, 1 << R_HL), r = f < 0 ? R_DE : f;
    ins(e, "ld      (ix-3), hl");
    ins(e, "bit     7, (ix-1)"); ins(e, "jr      z, %s__k%d", e->b.wl, j);
    if (f < 0) ins(e, "push    de");
    ins(e, "ld      %s, %d", rn[r], (1 << k) - 1); ins(e, "add     hl, %s", rn[r]);
    if (f < 0) ins(e, "pop     de");
    ins(e, "ld      (ix-3), hl");
    gen_klabel(&e->b, j);
    shift_right(e, k, 1, 1);
}

/* HL MOD 2^k (k = 1 to 8), of the sign of HL: a negative one is ((n + 2^k-1) AND 2^k-1) - (2^k-1) */
static void rem_pow2(E *e, int k)
{
    int m = (1 << k) - 1, neg = gen_newlab(&e->b), end = gen_newlab(&e->b);
    ins(e, "ld      (ix-3), hl"); ins(e, "ld      a, l");
    ins(e, "bit     7, (ix-1)"); ins(e, "jr      nz, %s__k%d", e->b.wl, neg);
    ins(e, "and     %d", m); ins(e, "jr      %s__k%d", e->b.wl, end);
    gen_klabel(&e->b, neg);
    ins(e, "add     a, %d", m); ins(e, "and     %d", m); ins(e, "sub     %d", m);     /* C: not 0 */
    gen_klabel(&e->b, end);
    ins(e, "sbc     hl, hl"); ins(e, "ld      l, a");
}

/* / MOD /MOD: by a power of two in place; else in registers, by the routine */
static int v_div(E *e, Prim p)
{
    int k = 0, f;
    if (!fill(e, 2)) return 0;
    if (is_num(top(0)) && top(1)->kind == IT_REG && !e->b.p->opt_size) {
        for (k = 15; k && num(top(0)) != 1 << k; k--) ;
        if (k > 8 && p != P_SLASH) k = 0;
    }
    if (k) {
        if (!own(e, 1, R_HL)) return 0;
        f = p == P_SLMOD ? get_free(e, 1 << R_HL, 2) : 0;
        if (f >= 0) {
            vdrop();
            if (p == P_SLASH) { quot_pow2(e, k); return 1; }
            if (p == P_MOD) { rem_pow2(e, k); return 1; }
            ins(e, "push    hl");
            rem_pow2(e, k);
            ins(e, "push    hl"); ins(e, "pop     %s", rn[f]); ins(e, "pop     hl");
            top(0)->r = f;
            vpush_reg(R_HL);
            quot_pow2(e, k);
            return 1;
        }
    }
    if (!hl_de(e)) return 0;
    ins(e, "call    rt_slmod");                 /* HL = quotient, DE = remainder */
    iy_lost(e);
    vdrop(); vdrop();
    if (p != P_SLASH) vpush_reg(R_DE);
    if (p != P_MOD) vpush_reg(R_HL);
    return 1;
}

/* MAX and MIN: HL compared with the other item as for <, and that one taken when it is right */
static int v_minmax(E *e, Prim p)
{
    int s, k, l;
    if (e->b.p->opt_size || !fill(e, 2)) return 0;
    if (top(0)->kind != IT_CONST && top(1)->kind == IT_CONST) swap_top2();
    s = pair(e, 1, 0, 1);
    if (s < 0) return 0;
    k = gen_newlab(&e->b); l = gen_newlab(&e->b);
    ins(e, "push    hl"); ins(e, "or      a"); ins(e, "sbc     hl, %s", rn[s]); ins(e, "add     hl, hl");
    ins(e, "jp      po, %s__k%d", e->b.wl, k);
    ins(e, "ccf");
    gen_klabel(&e->b, k);
    ins(e, "pop     hl");                       /* C = HL < the other */
    ins(e, "jr      %s, %s__k%d", p == P_MAX ? "nc" : "c", e->b.wl, l);
    ins(e, "push    %s", rn[s]); ins(e, "pop     hl");
    gen_klabel(&e->b, l);
    vdrop();
    return 1;
}

/* Z = (the item at depth 0) == 0, the item consumed: HL + rr - rr leaves HL as it was, with
 * the flags of HL - 0 (any rr will do) */
int v_test_zero(Gen *gb)
{
    E *e = (E *)gb;
    Item *t;
    if (!nvs || (t = top(0))->kind != IT_REG) return 0;
    if (t->r == R_HL) test_hl(e);
    else if (t->r == R_DE) { ins(e, "ex      de, hl"); test_hl(e); ins(e, "ex      de, hl"); }
    else {
        ins(e, "push    hl"); ins(e, "push    bc"); ins(e, "pop     hl");
        test_hl(e);
        ins(e, "pop     hl");
    }
    vdrop();
    return 1;
}

static int v_compare(E *e, Prim p)
{
    int s, swapped;
    if (p == P_ZEQ || p == P_ZNE || p == P_ZLT) {
        if (!fill(e, 1)) return 0;
        if (top(0)->kind == IT_COND) {
            if (p == P_ZEQ) { top(0)->cc = inv_cc(top(0)->cc); return 1; }
            if (p == P_ZNE) return 1;
            materialize(e);
        }
        if (top(0)->kind != IT_REG) return 0;
        if (p == P_ZLT) {                       /* the sign into C; push and pop keep the flags */
            if (!to_reg(e, 0, R_HL)) return 0;
            ins(e, "push    hl"); ins(e, "add     hl, hl"); ins(e, "pop     hl");
            vdrop();
            vpush_cond("c");
            return 1;
        }
        v_test_zero(&e->b);
        vpush_cond(p == P_ZEQ ? "z" : "nz");
        return 1;
    }
    if (!fill(e, 2)) return 0;
    if (top(0)->kind == IT_COND || top(1)->kind == IT_COND) return 0;
    if ((p == P_EQ || p == P_NE) && is_num(top(0)) && num(top(0)) == 0 && top(1)->kind == IT_REG) {
        vdrop();
        v_test_zero(&e->b);
        vpush_cond(p == P_EQ ? "z" : "nz");
        return 1;
    }
    /* x < y with x in HL: HL - y, then + y gives HL back with the flags: Z of the difference,
     * and C = x < y (unsigned). Signed: x < y when S <> V after the subtraction; ADD HL,HL
     * moves S into C and leaves P/V, and CCF corrects C when it overflowed. */
    swapped = p == P_GT || p == P_UGT;          /* x > y is y < x */
    if (p == P_LT || p == P_GT) {               /* HL kept around it if another item uses it */
        int k, keep;
        s = pair(e, swapped ? 0 : 1, swapped ? 1 : 0, 0);
        if (s < 0) return 0;
        keep = refs(R_HL) > 1;
        k = gen_newlab(&e->b);
        if (keep) ins(e, "push    hl");
        ins(e, "or      a"); ins(e, "sbc     hl, %s", rn[s]);
        ins(e, "add     hl, hl");
        ins(e, "jp      po, %s__k%d", e->b.wl, k);
        ins(e, "ccf");
        gen_klabel(&e->b, k);
        if (keep) ins(e, "pop     hl");             /* pop leaves the flags */
        vdrop(); vdrop();
        vpush_cond("c");
        return 1;
    }
    s = pair(e, swapped ? 0 : 1, swapped ? 1 : 0, 0);
    if (s < 0) return 0;
    ins(e, "or      a"); ins(e, "sbc     hl, %s", rn[s]); ins(e, "add     hl, %s", rn[s]);
    vdrop(); vdrop();
    vpush_cond(p == P_EQ ? "z" : p == P_NE ? "nz" : "c");
    return 1;
}

static int v_unary(E *e, Prim p)
{
    int r, f, k;
    if (!fill(e, 1)) return 0;
    if (top(0)->kind == IT_COND) {
        if (p == P_INVERT) { top(0)->cc = inv_cc(top(0)->cc); return 1; }
        materialize(e);
    }
    switch (p) {
    case P_INC: case P_DEC: case P_INC2: case P_DEC2: case P_CELLPLUS: case P_CHARPLUS: {
        int n = p == P_INC || p == P_CHARPLUS ? 1 : p == P_DEC ? -1 : p == P_DEC2 ? -2 : p == P_CELLPLUS ? 3 : 2;
        if (top(0)->kind == IT_CONST) { top(0)->v.n = cell_of(top(0)->v.n + n); return 1; }
        r = own_any(e, 0);
        if (r < 0) return 0;
        inc_dec(e, r, n);
        return 1;
    }
    case P_CHARS: case P_ALIGNED: return 1;
    case P_TWOSLASH:
        if (e->b.p->opt_size || !own(e, 0, R_HL)) return 0;
        shift_right(e, 1, 1, 0);
        return 1;
    case P_TWOSTAR:
        if (!own(e, 0, R_HL)) return 0;
        ins(e, "add     hl, hl");
        return 1;
    case P_CELLS: case P_NEGATE: case P_INVERT: case P_ABS:
        if (!own(e, 0, R_HL)) return 0;
        f = get_free(e, 1 << R_HL, 1);
        if (f < 0) return 0;
        switch (p) {
        case P_CELLS: ins(e, "push    hl"); ins(e, "pop     %s", rn[f]); ins(e, "add     hl, hl"); ins(e, "add     hl, %s", rn[f]); break;
        case P_ABS:
            k = gen_newlab(&e->b);
            ins(e, "push    hl"); ins(e, "add     hl, hl"); ins(e, "pop     hl");
            ins(e, "jr      nc, %s__k%d", e->b.wl, k);
            ins(e, "push    hl"); ins(e, "pop     %s", rn[f]); ins(e, "or      a"); ins(e, "sbc     hl, hl"); ins(e, "sbc     hl, %s", rn[f]);
            gen_klabel(&e->b, k);
            break;
        default:                                /* NEGATE: 0 - x; INVERT: -x - 1 */
            ins(e, "push    hl"); ins(e, "pop     %s", rn[f]); ins(e, "or      a"); ins(e, "sbc     hl, hl"); ins(e, "sbc     hl, %s", rn[f]);
            if (p == P_INVERT) ins(e, "dec     hl");
            break;
        }
        return 1;
    default:
        return 0;
    }
}

/* ---------------------------------------------------------------- memory and output */

static int v_fetch(E *e, int byte)
{
    Item *t;
    int r;
    if (!fill(e, 1)) return 0;
    t = top(0);
    if (t->kind == IT_CONST) {
        Value a;
        r = get_free(e, 0, 1);
        if (r < 0) return 0;
        a = top(0)->v;
        vdrop();
        if (byte) {
            ins(e, "ld      a, (%s)", val_expr(e, a));
            clear_reg(e, r);
            ins(e, "ld      %s, a", rl[r]);
        } else ins(e, "ld      %s, (%s)", rn[r], val_expr(e, a));
        vpush_reg(r);
        return 1;
    }
    if (byte) {                                 /* ld a, (hl) / (de) / (bc), then the register */
        ins(e, "ld      a, (%s)", rn[t->r]);
        r = own_any(e, 0);
        if (r < 0) return 0;
        clear_reg(e, r);
        ins(e, "ld      %s, a", rl[r]);
        return 1;
    }
    if (t->r == R_HL && refs(R_HL) > 1) {       /* the address stays: the cell into another register */
        r = get_free(e, 1 << R_HL, 1);
        if (r < 0) return 0;
        ins(e, "ld      %s, (hl)", rn[r]);
        top(0)->r = r;
        return 1;
    }
    if (!own(e, 0, R_HL)) return 0;
    ins(e, "ld      hl, (hl)");
    return 1;
}

/* ( x addr -- ): ! and C! */
static int v_store(E *e, int byte)
{
    Item *x, *a;
    int f;
    if (!fill(e, 2)) return 0;
    x = top(1); a = top(0);
    if (x->kind == IT_COND || a->kind == IT_COND) return 0;
    if (byte) {
        if (x->kind == IT_CONST && x->v.sym) return 0;
        if (a->kind == IT_REG && a->r == R_HL) {        /* ld (hl), n / ld (hl), r */
            if (x->kind == IT_CONST) ins(e, "ld      (hl), %d", (int)(num(x) & 255));
            else ins(e, "ld      (hl), %s", rl[x->r]);
            vdrop(); vdrop();
            return 1;
        }
        if (x->kind == IT_CONST) ins(e, "ld      a, %d", (int)(num(x) & 255));
        else ins(e, "ld      a, %s", rl[x->r]);
        if (a->kind == IT_CONST) ins(e, "ld      (%s), a", val_expr(e, a->v));
        else ins(e, "ld      (%s), a", rn[a->r]);
        vdrop(); vdrop();
        return 1;
    }
    if (a->kind == IT_CONST) {
        if (x->kind == IT_CONST) {
            f = get_free(e, 0, 2);
            if (f < 0) return 0;
            x = top(1); a = top(0);
            ins(e, "ld      %s, %s", rn[f], val_expr(e, x->v));
            x->kind = IT_REG;
            x->r = f;
        }
        ins(e, "ld      (%s), %s", val_expr(e, a->v), rn[x->r]);
        vdrop(); vdrop();
        return 1;
    }
    if (!to_reg(e, 0, R_HL)) return 0;          /* the address in HL: ld (hl), rr */
    x = top(1);
    if (x->kind == IT_CONST) {
        f = get_free(e, 1 << R_HL, 2);
        if (f < 0) return 0;
        x = top(1);
        ins(e, "ld      %s, %s", rn[f], val_expr(e, x->v));
        x->kind = IT_REG;
        x->r = f;
    }
    ins(e, "ld      (hl), %s", rn[x->r]);
    vdrop(); vdrop();
    return 1;
}

/* ( n addr -- ) with a constant address */
static int v_plus_store(E *e)
{
    Item *n, *a;
    int f;
    static Buf keep;
    const char *ad;
    if (!fill(e, 2)) return 0;
    n = top(1); a = top(0);
    if (a->kind != IT_CONST || n->kind == IT_COND) return 0;
    ad = gen_keep(&keep, val_expr(e, a->v));
    if (is_num(n) && num(n) >= -3 && num(n) <= 3) {
        int k = (int)num(n);
        f = get_free(e, 0, 2);
        if (f < 0) return 0;
        vdrop(); vdrop();
        ins(e, "ld      %s, (%s)", rn[f], ad);
        inc_dec(e, f, k);
        ins(e, "ld      (%s), %s", ad, rn[f]);
        return 1;
    }
    if (n->kind == IT_REG && n->r == R_HL && refs(R_HL) == 1) {
        f = vg_free_reg(&e->b, 1 << R_HL);
        if (f < 0) return 0;
        ins(e, "ld      %s, (%s)", rn[f], ad);
        ins(e, "add     hl, %s", rn[f]);
        ins(e, "ld      (%s), hl", ad);
        vdrop(); vdrop();
        return 1;
    }
    if (n->kind == IT_REG && !refs(R_HL)) {
        ins(e, "ld      hl, (%s)", ad);
        ins(e, "add     hl, %s", rn[n->r]);
        ins(e, "ld      (%s), hl", ad);
        vdrop(); vdrop();
        return 1;
    }
    return 0;
}

/* rt_emit takes the character in A and keeps every register: the stack stays where it is */
static int v_emit(E *e)
{
    Item *t;
    if (!fill(e, 1)) return 0;
    t = top(0);
    if (t->kind == IT_COND || (t->kind == IT_CONST && t->v.sym)) return 0;
    if (t->kind == IT_CONST) ins(e, "ld      a, %d", (int)(num(t) & 255));
    else ins(e, "ld      a, %s", rl[t->r]);
    ins(e, "call    rt_emit");
    vdrop();
    return 1;
}

/* rt_typer takes the address in IY and the length in DE, and keeps HL and BC: the items under
 * them stay where they are, but one in DE. With an
 * operand still in memory, the generic code (rt_type, on the canonical stack) is shorter. */
static int v_type(E *e)
{
    Item *a;
    int i, busy;
    if (nvs < 2 || top(0)->kind == IT_COND || top(1)->kind == IT_COND) return 0;
    a = top(1);
    if (a->kind == IT_CONST) ins(e, "ld      iy, %s", val_expr(e, a->v));
    else { ins(e, "push    %s", rn[a->r]); ins(e, "pop     iy"); }
    iy_lost(e);
    *a = *top(0);                                   /* the address is gone: the length takes its place */
    vdrop();
    do {
        for (busy = 0, i = 0; i < nvs - 1; i++) if (vs[i].kind == IT_REG && vs[i].r == R_DE) busy = 1;
        if (busy) vg_spill_bottom(&e->b);
    } while (busy);
    to_reg(e, 0, R_DE);
    ins(e, "call    rt_typer");
    vdrop();
    return 1;
}

/* C@ followed by a byte test: the byte in A, compared there, the result in the flags. Handles
 * C@ n = / <> / < / > / U< / U> (0 <= n <= 255), C@ 0= / 0<> and C@ IF. Returns the IR ops
 * after i that it consumed, or -1 when it does not apply. */
int v_cfetch_test(E *e, Def *d, int i, const char *at)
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
            case P_EQ: cc = "z"; break;
            case P_NE: cc = "nz"; break;
            case P_LT: case P_ULT: cc = "c"; break;            /* both 0..255 */
            case P_GT: case P_UGT: if (k < 255) { cc = "nc"; k++; } break;
            default: break;
            }
        }
    } else if (n1->op == I_PRIM && (n1->a == P_ZEQ || n1->a == P_ZNE)) {
        used = 1; cc = n1->a == P_ZEQ ? "z" : "nz";
    } else if (n1->op == I_0BRANCH) {
        used = 0; cc = "nz";
    }
    if (!cc) return -1;
    materialize(e);
    if (at) ins(e, "ld      a, %s", at);
    else {
        if (!fill(e, 1)) return -1;
        t = top(0);
        if (t->kind == IT_CONST) ins(e, "ld      a, (%s)", val_expr(e, t->v));
        else ins(e, "ld      a, (%s)", rn[t->r]);
        vdrop();
    }
    if (cp) ins(e, "cp      %d", k); else ins(e, "or      a");
    vpush_cond(cc);
    return used;
}

/* ---------------------------------------------------------------- doubles */

/* D0= D0< S>D DABS, in registers */
static int v_double(E *e, Prim p)
{
    int k;
    if (p == P_DZEQ || p == P_DZLT) {
        int how = vg_dtest(&e->b, &p);
        if (how != 2) return how == 1 ? v_compare(e, p) : how;
        k = gen_newlab(&e->b);
        v_test_zero(&e->b);
        ins(e, "jr      nz, %s__k%d", e->b.wl, k);
        v_compare(e, P_ZEQ);
        gen_klabel(&e->b, k);
        return 1;
    }
    if (p == P_STOD) {                          /* n to DE, its sign in HL */
        if (!fill(e, 1) || top(0)->kind != IT_REG || nvs >= VS_MAX - 1 || !own(e, 0, R_HL)) return 0;
        if (refs(R_DE)) return 0;
        ins(e, "push    hl"); ins(e, "add     hl, hl"); ins(e, "sbc     hl, hl"); ins(e, "pop     de");
        top(0)->r = R_DE;
        vpush_reg(R_HL);
        return 1;
    }
    if (e->b.p->opt_size || !fill(e, 2) || !own(e, 0, R_HL) || !own(e, 1, R_DE) || top(0)->r != R_HL) return 0;
    k = gen_newlab(&e->b);
    ins(e, "push    hl"); ins(e, "add     hl, hl"); ins(e, "pop     hl");
    ins(e, "jr      nc, %s__k%d", e->b.wl, k);
    ins(e, "push    hl"); ins(e, "or      a"); ins(e, "sbc     hl, hl"); ins(e, "sbc     hl, de"); ins(e, "pop     de");
    ins(e, "push    hl"); ins(e, "ld      hl, 0"); ins(e, "sbc     hl, de"); ins(e, "pop     de");
    gen_klabel(&e->b, k);
    return 1;
}

/* ---------------------------------------------------------------- the choice */

int v_prim(E *e, Prim p)
{
    if (p != P_ZEQ && p != P_ZNE && p != P_INVERT && p != P_DROP) materialize(e);
    if (vg_fold(p)) return 1;
    switch (p) {
    case P_DUP: case P_DROP: case P_SWAP: case P_OVER: case P_NIP: case P_TUCK: case P_ROT:
    case P_MROT: case P_TWODUP: case P_TWODROP:
        return vg_stackop(&e->b, p);
    case P_DZEQ: case P_DZLT: case P_STOD: case P_DABS: return v_double(e, p);
    case P_PLUS: return v_add(e, 0);
    case P_MINUS: return v_add(e, 1);
    case P_AND: case P_OR: case P_XOR: return v_logic(e, p);
    case P_STAR: return v_star(e);
    case P_SLASH: case P_MOD: case P_SLMOD: return v_div(e, p);
    case P_LSHIFT: case P_RSHIFT: return v_shift(e, p);
    case P_MAX: case P_MIN: return v_minmax(e, p);
    case P_EQ: case P_NE: case P_LT: case P_GT: case P_ULT: case P_UGT: case P_ZEQ: case P_ZNE: case P_ZLT:
        return v_compare(e, p);
    case P_INC: case P_DEC: case P_INC2: case P_DEC2: case P_CELLPLUS: case P_CHARPLUS: case P_CHARS:
    case P_ALIGNED: case P_TWOSTAR: case P_TWOSLASH: case P_CELLS: case P_NEGATE: case P_INVERT: case P_ABS:
        return v_unary(e, p);
    case P_FETCH: return v_fetch(e, 0);
    case P_CFETCH: return v_fetch(e, 1);
    case P_STORE: return v_store(e, 0);
    case P_CSTORE: return v_store(e, 1);
    case P_PSTORE: return v_plus_store(e);
    case P_EMIT: return v_emit(e);
    case P_TYPE: return v_type(e);
    case P_CR: case P_SPACE: case P_PAGE:
        ins(e, "ld      a, %s", p == P_CR ? "0Ah" : p == P_SPACE ? "' '" : "0Ch");
        ins(e, "call    rt_emit");
        return 1;
    case P_PAD: case P_TIB:
        if (nvs >= VS_MAX - 1) return 0;
        vpush_const(val_num(p == P_PAD ? e->b.p->plat->pad : e->b.p->plat->tib));
        return 1;
    case P_BASE:
        if (nvs >= VS_MAX - 1) return 0;
        vpush_const(val_addr(sym_rt(e->b.p, "rt_base"), 0));
        return 1;
    default:
        return 0;
    }
}
