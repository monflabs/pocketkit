/* ez80_opt.c - eZ80 code generation: the specialised code of the primitives, on the virtual
 * stack (src/gen/vgen.c), with the operands where they are: HL, DE, BC or a constant, and
 * comparisons left in the flags for the branch that follows. The eZ80 has no instruction that
 * reaches a register's top byte, so 24-bit AND, OR and XOR stay runtime routines (but AND
 * with a byte mask). v_prim returns 0 when it has nothing better than the generic code
 * (ez80_prim.c). */
#include "ez80.h"

static void swap_top2(void) { Item t = vs[nvs - 1]; vs[nvs - 1] = vs[nvs - 2]; vs[nvs - 2] = t; }

/* r = 0 (or a / sbc hl, hl for HL: 2 bytes instead of 4) */
static void clear_reg(E *e, int r)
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

/* AND with a byte mask: the low byte through A; OR and XOR with 0, AND with -1: nothing */
static int v_logic(E *e, Prim p)
{
    int32_t n;
    int r;
    if (!fill(e, 2)) return 0;
    if (is_num(top(1)) && !is_num(top(0))) swap_top2();
    if (!is_num(top(0)) || top(1)->kind == IT_CONST) return 0;
    n = num(top(0));
    if ((p == P_AND && n == -1) || (p != P_AND && n == 0)) { vdrop(); return 1; }
    if (p != P_AND || n < 0 || n > 255) return 0;
    r = own_any(e, 1);
    if (r < 0) return 0;
    vdrop();
    ins(e, "ld      a, %s", rl[r]);
    ins(e, "and     %d", (int)n);
    clear_reg(e, r);
    ins(e, "ld      %s, a", rl[r]);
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

/* C@ followed by a byte test: the byte in A, compared there, the result in the flags. Handles
 * C@ n = / <> / < / > / U< / U> (0 <= n <= 255), C@ 0= / 0<> and C@ IF. Returns the IR ops
 * after i that it consumed, or -1 when it does not apply. */
int v_cfetch_test(E *e, Def *d, int i)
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
    if (!fill(e, 1)) return -1;
    t = top(0);
    if (t->kind == IT_CONST) ins(e, "ld      a, (%s)", val_expr(e, t->v));
    else ins(e, "ld      a, (%s)", rn[t->r]);
    vdrop();
    if (cp) ins(e, "cp      %d", k); else ins(e, "or      a");
    vpush_cond(cc);
    return used;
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
    case P_PLUS: return v_add(e, 0);
    case P_MINUS: return v_add(e, 1);
    case P_AND: case P_OR: case P_XOR: return v_logic(e, p);
    case P_EQ: case P_NE: case P_LT: case P_GT: case P_ULT: case P_UGT: case P_ZEQ: case P_ZNE: case P_ZLT:
        return v_compare(e, p);
    case P_INC: case P_DEC: case P_INC2: case P_DEC2: case P_CELLPLUS: case P_CHARPLUS: case P_CHARS:
    case P_ALIGNED: case P_TWOSTAR: case P_CELLS: case P_NEGATE: case P_INVERT: case P_ABS:
        return v_unary(e, p);
    case P_FETCH: return v_fetch(e, 0);
    case P_CFETCH: return v_fetch(e, 1);
    case P_STORE: return v_store(e, 0);
    case P_CSTORE: return v_store(e, 1);
    case P_PSTORE: return v_plus_store(e);
    case P_EMIT: return v_emit(e);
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
