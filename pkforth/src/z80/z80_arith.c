/* z80_arith.c - Z80 code generation: arithmetic, logic and comparisons on the virtual stack,
 * with constants and registers as operands: +, -, AND, OR, XOR, the flag tests and comparisons
 * (a condition item for the next branch), one-operand ops, *, /, MOD. v_prim (z80_ir.c)
 * chooses one, or falls back to gen_prim. */
#include "z80.h"

void inc_dec(G *g, int r, int n)
{
    while (n > 0) { ins(g, "inc     %s", rn[r]); n--; }
    while (n < 0) { ins(g, "dec     %s", rn[r]); n++; }
}

int v_add(G *g, int negate)
{
    Item *a, *b;
    int r, s;
    if (!fill(g, 2)) return 0;
    a = top(1); b = top(0);
    if (a->kind == IT_COND || b->kind == IT_COND) return 0;
    if (is_numc(b) || (!negate && is_numc(a))) {
        int n, d;
        if (is_numc(b)) { n = cnum(b); d = 1; } else { n = cnum(a); d = 0; }
        if (negate) n = -n;
        n = cell_of(n);
        if (n >= -4 && n <= 4) {
            /* adjust the other item in place, then remove the constant */
            int od = d == 1 ? 1 : 0;                /* depth of the other item */
            Item *o = top(od);
            if (o->kind == IT_CONST) {
                o->v.n = cell_of(o->v.n + n);
            } else {
                r = own_any(g, od);
                if (r < 0) return 0;
                inc_dec(g, r, n);
            }
            if (d == 0) vs[nvs - 2] = vs[nvs - 1];  /* the constant was below */
            vdrop();
            return 1;
        }
        if (negate) {                           /* a - n = a + (-n) */
            int saved = b->v.n;
            b->v.n = cell_of(-cnum(b));
            s = pair_hl(g, 1, 0);
            if (s < 0) { if (top(0)->kind == IT_CONST) top(0)->v.n = saved; return 0; }
            ins(g, "add     hl, %s", rn[s]);
            vdrop();
            return 1;
        }
    }
    if (!negate && b->kind == IT_REG && b->r == R_HL && !(a->kind == IT_REG && a->r == R_HL)) {
        Item t = *a; *a = *b; *b = t;           /* commutative: keep the HL item as the target */
    }
    /* HL holds another item, neither operand is in HL and no register is free: add or
     * subtract byte by byte in the register of a, instead of moving items out of HL */
    if (!negate && a->kind == IT_CONST && b->kind == IT_REG && b->r != R_HL && refs(R_HL)) {
        Item t = *a; *a = *b; *b = t;           /* commutative: the register is the target */
    }
    if (a->kind == IT_REG && a->r != R_HL && refs(R_HL) && free_reg(g, 0) < 0
        && (b->kind == IT_CONST || (b->kind == IT_REG && b->r != R_HL))) {
        int bc = b->kind == IT_CONST;
        static Buf lob, hib;
        const char *lo = "", *hi = "";
        lob.n = hib.n = 0;
        if (bc && is_numc(b)) { buf_printf(&lob, "%d", cnum(b) & 255); buf_printf(&hib, "%d", (cnum(b) >> 8) & 255); lo = lob.s; hi = hib.s; }
        else if (bc) {
            const char *e = val_expr(g, b->v);
            buf_printf(&lob, "(%s) & 255", e);
            buf_printf(&hib, "(%s) >> 8", e);
            lo = lob.s;
            hi = hib.s;
        }
        r = own_any(g, 1);
        if (r >= 0 && r != R_HL) {
            b = top(0);
            if (bc || (b->kind == IT_REG && b->r != R_HL)) {
                if (!bc) { lo = rl[b->r]; hi = rh[b->r]; }
                ins(g, "ld      a, %s", rl[r]); ins(g, "%s %s", negate ? "sub    " : "add     a,", lo); ins(g, "ld      %s, a", rl[r]);
                ins(g, "ld      a, %s", rh[r]); ins(g, "%s %s", negate ? "sbc     a," : "adc     a,", hi); ins(g, "ld      %s, a", rh[r]);
                vdrop();
                return 1;
            }
        }
        a = top(1); b = top(0);
    }
    s = pair_hl(g, 1, 0);
    if (s < 0) return 0;
    if (negate) { ins(g, "or      a"); ins(g, "sbc     hl, %s", rn[s]); }
    else ins(g, "add     hl, %s", rn[s]);
    vdrop();
    return 1;
}

int v_logic(G *g, const char *op, Prim p)
{
    Item *a, *b;
    int r, s;
    if (!fill(g, 2)) return 0;
    a = top(1); b = top(0);
    if (a->kind == IT_COND || b->kind == IT_COND) return 0;
    if (is_numc(a) && !is_numc(b)) { Item t = *a; *a = *b; *b = t; }
    if (is_numc(b)) {
        int m = cnum(b) & 0xFFFF, k;
        r = own_any(g, 1);
        if (r < 0) return 0;
        vdrop();
        for (k = 0; k < 2; k++) {
            int byte = k ? (m >> 8) & 255 : m & 255;
            const char *rr = k ? rh[r] : rl[r];
            if (p == P_AND && byte == 255) continue;
            if (p != P_AND && byte == 0) continue;
            if (p == P_AND && byte == 0) { ins(g, "ld      %s, 0", rr); continue; }
            if (p == P_OR && byte == 255) { ins(g, "ld      %s, 0FFh", rr); continue; }
            ins(g, "ld      a, %s", rr);
            ins(g, "%-7s %d", op, byte);
            ins(g, "ld      %s, a", rr);
        }
        return 1;
    }
    s = pair_hl(g, 1, 0);
    if (s < 0) return 0;
    ins(g, "ld      a, l"); ins(g, "%-7s %s", op, rl[s]); ins(g, "ld      l, a");
    ins(g, "ld      a, h"); ins(g, "%-7s %s", op, rh[s]); ins(g, "ld      h, a");
    vdrop();
    return 1;
}

/* x y OR / AND followed by IF: only the truth of the result is needed, so no 16-bit
 * value is built. The result is a condition (nz = true).
 *   OR  of two registers:            ld a,xh / or xl / or yh / or yl
 *   OR  of a register and a flag:    A = flag ? FFh : 0, then or xh / or xl
 *   AND of a register and a flag:    A = flag ? FFh : 0; false if 0, else test x
 * (AND of two plain values is not the truth of both: 1 2 AND is 0.) */


/* c1 c2 OR IF / c1 c2 AND IF with c2 a condition in the flags and c1 a flag (-1 or 0) in a
 * register: no byte is built from c2. A takes c1's low byte (ld leaves the flags), the stack
 * goes to the branch target's layout (push, pop, ld and ex leave A and the flags too), then
 * OR: c2 true jumps over the test of A; AND: c2 false jumps to the target. Consumes the
 * 0BRANCH (skip_ops). */
int v_flag_branch(G *g, Def *d, int i, Prim p)
{
    Item *a, *b;
    int L = d->code.a[i + 1].a;
    const char *cc;
    if (!fill(g, 2)) return 0;
    a = top(1); b = top(0);
    if (b->kind != IT_COND || a->kind != IT_REG || !below_is_flag(d, i)) return 0;
    cc = b->cc;
    ins(g, "ld      a, %s", rl[a->r]);
    vdrop(); vdrop();
    to_label(g, L);
    if (p == P_OR) {
        int k = newlab(g);
        ins(g, "jp      %s, %s__k%d", cc, g->b.wl, k);
        ins(g, "or      a");
        ins(g, "jp      z, %s__%d", g->b.wl, L);
        klabel(g, k);
    } else {
        ins(g, "jp      %s, %s__%d", inv_cc(cc), g->b.wl, L);
        ins(g, "or      a");
        ins(g, "jp      z, %s__%d", g->b.wl, L);
    }
    g->b.skip_ops = 1;
    return 1;
}

int v_logic_test(G *g, Prim p)
{
    Item *a, *b;
    int r;
    if (!fill(g, 2)) return 0;
    a = top(1); b = top(0);
    if (a->kind != IT_REG) return 0;
    r = a->r;
    if (b->kind == IT_COND) {
        const char *cc = b->cc;
        if (!strcmp(cc, "c")) ins(g, "sbc     a, a");
        else if (!strcmp(cc, "nc")) { ins(g, "ccf"); ins(g, "sbc     a, a"); }
        else {
            int k = newlab(g);
            ins(g, "ld      a, 0");
            ins(g, "%s %s, %s__k%d", jr_cc(cc) ? "jr     " : "jp     ", inv_cc(cc), g->b.wl, k);
            ins(g, "dec     a");
            klabel(g, k);
        }
        if (p == P_OR) { ins(g, "or      %s", rh[r]); ins(g, "or      %s", rl[r]); }
        else {
            int k = newlab(g);
            ins(g, "or      a");
            ins(g, "jr      z, %s__k%d", g->b.wl, k);
            ins(g, "ld      a, %s", rh[r]); ins(g, "or      %s", rl[r]);
            klabel(g, k);
        }
    } else if (p == P_OR && b->kind == IT_REG) {
        ins(g, "ld      a, %s", rh[r]); ins(g, "or      %s", rl[r]);
        ins(g, "or      %s", rh[b->r]); ins(g, "or      %s", rl[b->r]);
    } else return 0;
    vdrop(); vdrop();
    vpush_cond("nz");
    return 1;
}

/* Z flag = (item at depth 0) == 0, item consumed */
int v_test_zero_gen(Gen *gb) { return v_test_zero((G *)gb); }

int v_test_zero(G *g)
{
    Item *t;
    if (!fill(g, 1)) return 0;
    t = top(0);
    if (t->kind != IT_REG) return 0;
    ins(g, "ld      a, %s", rh[t->r]);
    ins(g, "or      %s", rl[t->r]);
    vdrop();
    return 1;
}

int v_compare(G *g, Prim p)
{
    Item *a, *b;
    int s;
    if (p == P_ZEQ || p == P_ZNE || p == P_ZLT) {
        if (!fill(g, 1)) return 0;
        if (top(0)->kind == IT_COND) {
            if (p == P_ZLT) return 0;
            if (p == P_ZEQ) top(0)->cc = inv_cc(top(0)->cc);
            return 1;
        }
        if (p == P_ZLT) {
            if (top(0)->kind != IT_REG) return 0;
            ins(g, "bit     7, %s", rh[top(0)->r]);
            vdrop();
            vpush_cond("nz");
            return 1;
        }
        if (!v_test_zero(g)) return 0;
        vpush_cond(p == P_ZEQ ? "z" : "nz");
        return 1;
    }
    if (!fill(g, 2)) return 0;
    a = top(1); b = top(0);
    if (a->kind == IT_COND || b->kind == IT_COND) return 0;
    if (p == P_EQ || p == P_NE) {
        if (is_numc(a) && !is_numc(b)) { Item t = *a; *a = *b; *b = t; }
        if (is_numc(b) && a->kind == IT_REG) {
            int n = cnum(b) & 0xFFFF, r = a->r;
            if (n == 0) { vdrop(); if (!v_test_zero(g)) return 0; }
            else {
                int k = newlab(g);
                ins(g, "ld      a, %s", rl[r]);
                cp_byte(g, n);
                ins(g, "jr      nz, %s__k%d", g->b.wl, k);
                ins(g, "ld      a, %s", rh[r]);
                cp_byte(g, n >> 8);
                klabel(g, k);
                vdrop(); vdrop();
            }
            vpush_cond(p == P_EQ ? "z" : "nz");
            return 1;
        }
        s = pair_hl(g, 1, 0);
        if (s < 0) return 0;
        ins(g, "or      a"); ins(g, "sbc     hl, %s", rn[s]);
        vdrop(); vdrop();
        vpush_cond(p == P_EQ ? "z" : "nz");
        return 1;
    }
    /* x < n, x > n, n < x, n > x with a number n: compare the bytes in A, no register
     * changes. Unsigned: carry = x < n. Signed: x < n when S <> V; "jp po / xor 80h" moves
     * that into S (cond m). x > n is not x < n+1. */
    if ((is_numc(b) && a->kind == IT_REG) || (is_numc(a) && b->kind == IT_REG)) {
        int sgn = p == P_LT || p == P_GT, xb = is_numc(a), r = xb ? b->r : a->r;
        int n = xb ? cnum(a) : cnum(b);
        int greater = (p == P_GT || p == P_UGT) != xb;   /* the test is x > n */
        if (greater) {
            if (sgn ? n == 32767 : (n & 0xFFFF) == 0xFFFF) {    /* never true */
                vdrop(); vdrop(); vpush_const(val_num(0)); return 1;
            }
            n = n + 1;
        }
        n &= 0xFFFF;
        if (n & 255) {
            ins(g, "ld      a, %s", rl[r]); ins(g, "sub     %d", n & 255);
            ins(g, "ld      a, %s", rh[r]); ins(g, "sbc     a, %d", n >> 8);
        } else { ins(g, "ld      a, %s", rh[r]); ins(g, "sub     %d", n >> 8); }   /* sub: A = difference for xor */
        if (sgn) {
            int k = newlab(g);
            ins(g, "jp      po, %s__k%d", g->b.wl, k);
            ins(g, "xor     80h");
            klabel(g, k);
        }
        vdrop(); vdrop();
        vpush_cond(sgn ? (greater ? "p" : "m") : (greater ? "nc" : "c"));
        return 1;
    }
    /* two registers: the same byte compare, a - b in A; no register changes, so shared
     * copies (2DUP >) need no moves */
    if (a->kind == IT_REG && b->kind == IT_REG) {
        int sgn = p == P_LT || p == P_GT;
        Item *x = (p == P_GT || p == P_UGT) ? b : a, *y = x == a ? b : a;    /* test x < y */
        ins(g, "ld      a, %s", rl[x->r]); ins(g, "sub     %s", rl[y->r]);
        ins(g, "ld      a, %s", rh[x->r]); ins(g, "sbc     a, %s", rh[y->r]);
        if (sgn) {
            int k = newlab(g);
            ins(g, "jp      po, %s__k%d", g->b.wl, k);
            ins(g, "xor     80h");
            klabel(g, k);
        }
        vdrop(); vdrop();
        vpush_cond(sgn ? "m" : "c");
        return 1;
    }
    /* a < b: HL = a (depth da), s = b (depth db), carry when less */
    {
        int da = 1, db = 0;
        Item *bb;
        if (p == P_GT || p == P_UGT) { da = 0; db = 1; }
        bb = top(db);
        if (p == P_LT || p == P_GT) {
            int flip_const = is_numc(bb);
            if (flip_const) bb->v.n = cell_of(bb->v.n ^ 0x8000);   /* flipped at compile time */
            s = pair_hl(g, da, db);
            if (s < 0) { if (flip_const && top(db)->kind == IT_CONST) top(db)->v.n = cell_of(top(db)->v.n ^ 0x8000); return 0; }
            if (!flip_const && !own(g, db, s)) return 0;
            s = top(db)->r;
            ins(g, "ld      a, h"); ins(g, "xor     80h"); ins(g, "ld      h, a");
            if (!flip_const) { ins(g, "ld      a, %s", rh[s]); ins(g, "xor     80h"); ins(g, "ld      %s, a", rh[s]); }
        } else {
            s = pair_hl(g, da, db);
            if (s < 0) return 0;
        }
    }
    ins(g, "or      a"); ins(g, "sbc     hl, %s", rn[s]);
    vdrop(); vdrop();
    vpush_cond("c");
    return 1;
}

int v_unary(G *g, Prim p)
{
    int r, k;
    if (!fill(g, 1)) return 0;
    if (top(0)->kind == IT_COND) {
        if (p == P_INVERT) { top(0)->cc = inv_cc(top(0)->cc); return 1; }
        materialize(g);
    }
    switch (p) {
    case P_INC: case P_DEC: case P_INC2: case P_DEC2: case P_CELLPLUS: case P_CHARPLUS:
        if (top(0)->kind == IT_CONST) {
            top(0)->v.n = cell_of(top(0)->v.n + (p == P_INC || p == P_CHARPLUS ? 1 : p == P_DEC ? -1 : p == P_DEC2 ? -2 : 2));
            return 1;
        }
        r = own_any(g, 0);
        if (r < 0) return 0;
        inc_dec(g, r, p == P_INC || p == P_CHARPLUS ? 1 : p == P_DEC ? -1 : p == P_DEC2 ? -2 : 2);
        return 1;
    case P_CHARS: case P_ALIGNED: return 1;
    case P_TWOSTAR: case P_CELLS:
        if (!own(g, 0, R_HL)) return 0;
        ins(g, "add     hl, hl");
        return 1;
    case P_TWOSLASH:
        r = own_any(g, 0);
        if (r < 0) return 0;
        ins(g, "sra     %s", rh[r]); ins(g, "rr      %s", rl[r]);
        return 1;
    case P_NEGATE:
        r = own_any(g, 0);
        if (r < 0) return 0;
        ins(g, "xor     a"); ins(g, "sub     %s", rl[r]); ins(g, "ld      %s, a", rl[r]);
        ins(g, "sbc     a, a"); ins(g, "sub     %s", rh[r]); ins(g, "ld      %s, a", rh[r]);
        return 1;
    case P_INVERT:
        r = own_any(g, 0);
        if (r < 0) return 0;
        ins(g, "ld      a, %s", rl[r]); ins(g, "cpl"); ins(g, "ld      %s, a", rl[r]);
        ins(g, "ld      a, %s", rh[r]); ins(g, "cpl"); ins(g, "ld      %s, a", rh[r]);
        return 1;
    case P_ABS:
        r = own_any(g, 0);
        if (r < 0) return 0;
        k = newlab(g);
        ins(g, "bit     7, %s", rh[r]); ins(g, "jr      z, %s__k%d", g->b.wl, k);
        ins(g, "xor     a"); ins(g, "sub     %s", rl[r]); ins(g, "ld      %s, a", rl[r]);
        ins(g, "sbc     a, a"); ins(g, "sub     %s", rh[r]); ins(g, "ld      %s, a", rh[r]);
        klabel(g, k);
        return 1;
    default:
        return 0;
    }
}

/* n * c with a constant c, without rt_mul. c = m * 2^t with m odd: HL = x, a free register
   holds x, then for each bit of m below its top one: add hl,hl, plus add hl,rr when the bit is
   set; then t more doublings (8 of them as ld h,l / ld l,0). Returns the size in bytes, or 0
   when rt_mul is better: more than 3 additions, more than 16 bytes, or, with --size, more than
   the 6 bytes of the call. A power of two needs no copy. */
int star_bytes(int c, int size)
{
    int t = 0, m, shifts = 0, adds = 0, bytes;
    c &= 0xFFFF;
    if (c < 2) return 0;
    while (!(c & 1)) { c >>= 1; t++; }
    for (m = c; m > 1; m >>= 1) { shifts++; if (m & 1) adds++; }
    if (adds > 3) return 0;
    bytes = (c > 1 ? 2 : 0) + shifts + adds + (t >= 8 ? 3 + t - 8 : t);
    if (bytes > (size ? 6 : 16)) return 0;
    return bytes;
}

/* n / 2^k, n MOD 2^k, n 2^k /MOD for k = 1..8 take the fast path below; not with --size */
int div_fast(int c, int size)
{
    int k;
    c &= 0xFFFF;
    for (k = 1; k <= 8; k++) if (c == 1 << k) return !size;
    return 0;
}

int v_star(G *g)
{
    int n, t = 0, m, b, r = -1;
    if (!fill(g, 2)) return 0;
    if (is_numc(top(1)) && !is_numc(top(0))) { Item it = vs[nvs - 1]; vs[nvs - 1] = vs[nvs - 2]; vs[nvs - 2] = it; }
    if (!is_numc(top(0)) || top(1)->kind == IT_COND) return 0;
    n = cnum(top(0)) & 0xFFFF;
    if (!star_bytes(n, g->b.p->opt_size)) return 0;
    while (!(n & 1)) { n >>= 1; t++; }
    if (!own(g, 1, R_HL)) return 0;
    if (n > 1) {
        r = get_free(g, 1 << R_HL, 2);
        if (r < 0) return 0;
        ins(g, "ld      %s, h", rh[r]); ins(g, "ld      %s, l", rl[r]);
    }
    vdrop();
    for (b = 15; b >= 0 && !(n >> b & 1); b--) ;
    for (m = b - 1; m >= 0; m--) {
        ins(g, "add     hl, hl");
        if (n >> m & 1) ins(g, "add     hl, %s", rn[r]);
    }
    if (t >= 8) { ins(g, "ld      h, l"); ins(g, "ld      l, 0"); t -= 8; }
    while (t--) ins(g, "add     hl, hl");
    return 1;
}

/* n / 2^k, n MOD 2^k and n 2^k /MOD for k = 1..8, without rt_sdiv. Division is symmetric
   (rounds toward zero), so a negative n gets 2^k-1 added before the arithmetic shift, and its
   remainder, when not zero, is the masked low bits minus 2^k. */
static void div_pow2_quot(G *g, int r, int k)
{
    int m = (1 << k) - 1, j = newlab(g);
    ins(g, "bit     7, %s", rh[r]); ins(g, "jr      z, %s__k%d", g->b.wl, j);
    ins(g, "ld      a, %s", rl[r]); ins(g, "add     a, %d", m); ins(g, "ld      %s, a", rl[r]);
    ins(g, "jr      nc, %s__k%d", g->b.wl, j); ins(g, "inc     %s", rh[r]);
    klabel(g, j);
    if (k == 8) {
        ins(g, "ld      %s, %s", rl[r], rh[r]);
        ins(g, "ld      a, %s", rh[r]); ins(g, "rla"); ins(g, "sbc     a, a"); ins(g, "ld      %s, a", rh[r]);
    } else while (k--) { ins(g, "sra     %s", rh[r]); ins(g, "rr      %s", rl[r]); }
}

static void div_pow2_rem(G *g, int r, int k)
{
    int z = newlab(g), e = newlab(g);
    ins(g, "ld      a, %s", rl[r]);
    if (k == 8) ins(g, "or      a");
    else { ins(g, "and     %d", (1 << k) - 1); ins(g, "ld      %s, a", rl[r]); }
    ins(g, "jr      z, %s__k%d", g->b.wl, z);
    ins(g, "bit     7, %s", rh[r]); ins(g, "jr      z, %s__k%d", g->b.wl, z);
    if (k < 8) { ins(g, "sub     %d", 1 << k); ins(g, "ld      %s, a", rl[r]); }
    ins(g, "ld      %s, 0FFh", rh[r]); ins(g, "jr      %s__k%d", g->b.wl, e);
    klabel(g, z);
    ins(g, "ld      %s, 0", rh[r]);
    klabel(g, e);
}

int v_div(G *g, Prim p)
{
    int n, k, r, q = -1;
    if (!fill(g, 2) || !is_numc(top(0)) || top(1)->kind == IT_COND) return 0;
    n = cnum(top(0)) & 0xFFFF;
    if (!div_fast(n, g->b.p->opt_size)) return 0;     /* --size: 20 to 50 bytes instead of about 7 */
    for (k = 1; (1 << k) != n; k++) ;
    r = own_any(g, 1);
    while (r < 0 && bc_reserved(g) && nvs > 2) { vg_spill_bottom(&g->b); r = own_any(g, 1); }   /* no generic code then */
    if (r < 0) return 0;
    if (p == P_SLMOD) {
        q = get_free(g, 1 << r, 2);
        if (q < 0) return 0;
        r = top(1)->r;                  /* spilling may have moved the stack */
    }
    vdrop();
    if (p == P_SLASH) { div_pow2_quot(g, r, k); return 1; }
    if (p == P_MOD) { div_pow2_rem(g, r, k); return 1; }
    ins(g, "ld      %s, %s", rh[q], rh[r]); ins(g, "ld      %s, %s", rl[q], rl[r]);
    div_pow2_quot(g, q, k);
    div_pow2_rem(g, r, k);
    vpush_reg(q);
    return 1;
}

/* Generic code for these calls rt_sdiv, which changes BC: with BC holding a loop index
 * or a >R value, bc_safe_op() promised the fast path would take them. */
void bc_generic_check(G *g, Prim p)
{
    Loc l = { NULL, 0, 0 };
    (void)g;
    if (bc_reserved(g) && (p == P_SLASH || p == P_MOD || p == P_SLMOD))
        diag_fatal(l, "internal: z80 generic multiply or divide with BC reserved");
}
