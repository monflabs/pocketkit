/* z80_mem.c - Z80 code generation: memory, the stack and output on the virtual stack: @, C@,
 * !, C!, +! with a constant address, the >R and loop cells, the stack operations (moves of
 * the virtual stack's items, no code), EMIT and TYPE. v_prim (z80_ir.c) chooses one. */
#include "z80.h"

int v_fetch(G *g, int byte)
{
    Item *t;
    int r;
    if (!fill(g, 1)) return 0;
    t = top(0);
    if (t->kind == IT_COND) return 0;
    if (t->kind == IT_CONST) {
        Value a;
        r = get_free(g, 0, 1);
        if (r < 0) return 0;
        a = top(0)->v;
        vdrop();
        if (byte) {
            ins(g, "ld      a, (%s)", val_expr(g, a));
            ins(g, "ld      %s, a", rl[r]);
            ins(g, "ld      %s, 0", rh[r]);
        } else ins(g, "ld      %s, (%s)", rn[r], val_expr(g, a));
        vpush_reg(r);
        return 1;
    }
    if (byte) {
        r = own_any(g, 0);
        if (r < 0) return 0;
        if (r == R_HL) ins(g, "ld      l, (hl)");
        else { ins(g, "ld      a, (%s)", rn[r]); ins(g, "ld      %s, a", rl[r]); }
        ins(g, "ld      %s, 0", rh[r]);
        return 1;
    }
    if (!own(g, 0, R_HL)) return 0;
    ins(g, "ld      a, (hl)"); ins(g, "inc     hl"); ins(g, "ld      h, (hl)"); ins(g, "ld      l, a");
    return 1;
}

/* ( x addr -- ) */
int v_store(G *g, int byte)
{
    Item *x, *a;
    if (!fill(g, 2)) return 0;
    x = top(1); a = top(0);
    if (x->kind == IT_COND || a->kind == IT_COND) return 0;
    if (a->kind == IT_CONST) {
        const char *ad = val_expr(g, a->v);
        static Buf keep;                    /* val_expr's own copy is reused */
        const char *adb = gen_keep(&keep, ad);
        if (byte) {
            if (x->kind == IT_CONST && x->v.sym) return 0;
            if (x->kind == IT_CONST) ins(g, "ld      a, %d", x->v.n & 255);
            else ins(g, "ld      a, %s", rl[x->r]);
            ins(g, "ld      (%s), a", adb);
        } else {
            if (x->kind == IT_CONST) {
                int f = get_free(g, 0, 2);
                if (f < 0) return 0;
                x = top(1);
                ins(g, "ld      %s, %s", rn[f], val_expr(g, x->v));
                ins(g, "ld      (%s), %s", adb, rn[f]);
            } else ins(g, "ld      (%s), %s", adb, rn[x->r]);
        }
        vdrop(); vdrop();
        return 1;
    }
    /* address in a register */
    if (byte) {
        if (x->kind == IT_CONST && x->v.sym) return 0;
        if (0) {
        } else if (a->r == R_HL) {
            if (x->kind == IT_CONST) ins(g, "ld      (hl), %d", x->v.n & 255);
            else ins(g, "ld      (hl), %s", rl[x->r]);
        } else {
            if (x->kind == IT_CONST) ins(g, "ld      a, %d", x->v.n & 255);
            else ins(g, "ld      a, %s", rl[x->r]);
            ins(g, "ld      (%s), a", rn[a->r]);
        }
        vdrop(); vdrop();
        return 1;
    }
    {
        int r = pair_hl(g, 0, 1);
        if (r < 0) return 0;
        ins(g, "ld      (hl), %s", rl[r]);
        ins(g, "inc     hl");
        ins(g, "ld      (hl), %s", rh[r]);
    }
    vdrop(); vdrop();
    return 1;
}

/* ( n addr -- ) with a constant address */
int v_plus_store(G *g)
{
    Item *n, *a;
    const char *ad, *adb;
    static Buf keep;                        /* val_expr's own copy is reused */
    if (!fill(g, 2)) return 0;
    n = top(1); a = top(0);
    if (a->kind != IT_CONST || n->kind == IT_COND) return 0;
    ad = val_expr(g, a->v);
    adb = gen_keep(&keep, ad);
    if (is_numc(n) && cnum(n) >= -3 && cnum(n) <= 3) {
        int k = cnum(n), f;
        f = get_free(g, 0, 2);
        if (f < 0) return 0;
        vdrop(); vdrop();
        ins(g, "ld      %s, (%s)", rn[f], adb);
        inc_dec(g, f, k);
        ins(g, "ld      (%s), %s", adb, rn[f]);
        return 1;
    }
    if (n->kind == IT_REG && n->r == R_HL && refs(R_HL) == 1) {
        int f = free_reg(g, 1 << R_HL);
        if (f < 0) return 0;
        ins(g, "ld      %s, (%s)", rn[f], adb);
        ins(g, "add     hl, %s", rn[f]);
        ins(g, "ld      (%s), hl", adb);
        vdrop(); vdrop();
        return 1;
    }
    if (n->kind == IT_REG && !refs(R_HL)) {
        int s = n->r;
        ins(g, "ld      hl, (%s)", adb);
        ins(g, "add     hl, %s", rn[s]);
        ins(g, "ld      (%s), hl", adb);
        vdrop(); vdrop();
        return 1;
    }
    return 0;
}

int v_emit(G *g)
{
    Item *t;
    if (!fill(g, 1)) return 0;
    t = top(0);
    if (t->kind == IT_COND) return 0;
    if (t->kind == IT_CONST) {
        if (t->v.sym) return 0;
        ins(g, "ld      a, %d", t->v.n & 255);
    } else ins(g, "ld      a, %s", rl[t->r]);
    ins(g, "call    rt_emit");
    vdrop();
    return 1;
}

/* ( addr len -- ): rt_type takes DE = addr, BC = len and keeps HL */
int v_type(G *g)
{
    int i;
    if (!fill(g, 2)) return 0;
    if (top(0)->kind == IT_COND || top(1)->kind == IT_COND) return 0;
    for (;;) {                                  /* no other item may live in DE / BC */
        int busy = 0;
        for (i = 0; i < nvs - 2; i++)
            if (vs[i].kind == IT_REG && (vs[i].r == R_DE || vs[i].r == R_BC)) busy = 1;
        if (!busy) break;
        spill_bottom(g);
    }
    if (top(0)->kind == IT_REG && top(0)->r == R_DE && top(1)->kind == IT_REG && top(1)->r == R_BC) {
        ins(g, "push    de"); ins(g, "ld      d, b"); ins(g, "ld      e, c"); ins(g, "pop     bc");
    } else {
        if (top(1)->kind == IT_REG && top(1)->r == R_BC) {   /* addr first, out of BC */
            if (!to_reg(g, 1, R_DE)) return 0;
            if (!to_reg(g, 0, R_BC)) return 0;
        } else {
            if (!to_reg(g, 0, R_BC)) return 0;
            if (!to_reg(g, 1, R_DE)) return 0;
        }
    }
    if (top(0)->r != R_BC || top(1)->r != R_DE) return 0;
    ins(g, "call    rt_type");
    vdrop(); vdrop();
    return 1;
}

/* Store the item on top into a return-stack cell. */
int v_cell_store(G *g, int kind, int k)
{
    Item *t;
    if (!fill(g, 1)) return 0;
    t = top(0);
    if (t->kind == IT_COND) return 0;
    if (t->kind == IT_CONST) {
        int f = get_free(g, 0, 1);
        if (f < 0) return 0;
        t = top(0);
        ins(g, "ld      %s, %s", rn[f], val_expr(g, t->v));
        cell_st(g, rn[f], kind, k);
    } else cell_st(g, rn[t->r], kind, k);
    vdrop();
    return 1;
}

int v_cell_load(G *g, int kind, int k)
{
    int r;
    materialize(g);
    r = get_free(g, 0, 0);
    if (r < 0 || nvs >= VS_MAX - 1) return 0;
    cell_ld(g, rn[r], kind, k);
    vpush_reg(r);
    return 1;
}

int v_stackop(G *g, Prim p)
{
    Item a, b, c;
    int need = p == P_DUP || p == P_DROP ? 1 : p == P_ROT || p == P_MROT ? 3 : p == P_TWODUP || p == P_TWODROP || p == P_SWAP || p == P_OVER || p == P_TUCK || p == P_NIP ? 2 : 0;
    if (!need) return 0;
    materialize(g);
    if (p == P_DROP || p == P_TWODROP || p == P_NIP) {
        int n = p == P_TWODROP ? 2 : 1, i;
        for (i = 0; i < n; i++) {
            if (p == P_NIP) {
                if (nvs >= 2) { vs[nvs - 2] = vs[nvs - 1]; vdrop(); continue; }
                if (nvs == 1) {
                    int f = free_reg(g, 0);
                    if (f >= 0) ins(g, "pop     %s", rn[f]); else { ins(g, "inc     sp"); ins(g, "inc     sp"); }
                    continue;
                }
                if (!fill(g, 2)) return 0;
                vs[nvs - 2] = vs[nvs - 1]; vdrop();
                continue;
            }
            if (nvs) { vdrop(); continue; }
            {
                int f = free_reg(g, 0);
                if (f >= 0) ins(g, "pop     %s", rn[f]); else { ins(g, "inc     sp"); ins(g, "inc     sp"); }
            }
        }
        return 1;
    }
    if (!fill(g, need)) return 0;
    if (nvs + 2 > VS_MAX) return 0;
    switch (p) {
    case P_DUP: vs[nvs] = vs[nvs - 1]; nvs++; break;
    case P_SWAP: a = vs[nvs - 1]; vs[nvs - 1] = vs[nvs - 2]; vs[nvs - 2] = a; break;
    case P_OVER: vs[nvs] = vs[nvs - 2]; nvs++; break;
    case P_TUCK: a = vs[nvs - 2]; b = vs[nvs - 1]; vs[nvs - 2] = b; vs[nvs - 1] = a; vs[nvs] = b; nvs++; break;
    case P_ROT: a = vs[nvs - 3]; b = vs[nvs - 2]; c = vs[nvs - 1]; vs[nvs - 3] = b; vs[nvs - 2] = c; vs[nvs - 1] = a; break;
    case P_MROT: a = vs[nvs - 3]; b = vs[nvs - 2]; c = vs[nvs - 1]; vs[nvs - 3] = c; vs[nvs - 2] = a; vs[nvs - 1] = b; break;
    case P_TWODUP: vs[nvs] = vs[nvs - 2]; vs[nvs + 1] = vs[nvs - 1]; nvs += 2; break;
    default: return 0;
    }
    return 1;
}
