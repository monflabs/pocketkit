/* z80_vstack.c - Z80 code generation: the virtual stack (gen.h's items) in HL, DE and BC:
 * filling, spilling, moving items between registers and memory. */
#include "z80.h"

/* ---------------------------------------------------------------- virtual stack */

/* The top cells of the data stack that are not in memory (gen.h: vs, nvs). Canonical state:
 * one REG HL item (the TOS) with everything else in memory. A COND item's cc is a Z80
 * condition (z, nz, c, nc, p, m, pe, po). */
const char *rl[] = { "l", "e", "c" };
const char *rh[] = { "h", "d", "b" };
const char *rn[] = { "hl", "de", "bc" };

int bc_reserved(G *g) { return (g->reserved & (1 << R_BC)) != 0; }

int free_reg(G *g, int avoid)            /* avoid = bit mask of registers */
{
    static const int order[] = { R_HL, R_DE, R_BC };
    return vs_free_reg(order, 3, avoid | g->reserved);
}

const char *inv_cc(const char *cc)
{
    if (!strcmp(cc, "z")) return "nz";
    if (!strcmp(cc, "nz")) return "z";
    if (!strcmp(cc, "c")) return "nc";
    if (!strcmp(cc, "nc")) return "c";
    if (!strcmp(cc, "m")) return "p";
    if (!strcmp(cc, "p")) return "m";
    if (!strcmp(cc, "pe")) return "po";
    return "pe";
}


/* jr exists only for z, nz, c and nc */
int jr_cc(const char *cc) { return !strcmp(cc, "z") || !strcmp(cc, "nz") || !strcmp(cc, "c") || !strcmp(cc, "nc"); }

/* A free register not in avoid, spilling bottom items while more than keep items remain. */
int get_free(G *g, int avoid, int keep)
{
    int f = free_reg(g, avoid);
    while (f < 0 && nvs > keep) {
        spill_bottom(g);
        f = free_reg(g, avoid);
    }
    return f;
}

void spill_bottom(G *g)
{
    Item it = vs[0];
    int i, f;
    if (it.kind == IT_COND) { materialize(g); it = vs[0]; }
    for (i = 1; i < nvs; i++) vs[i - 1] = vs[i];
    nvs--;
    if (it.kind == IT_REG) { ins(g, "push    %s", rn[it.r]); return; }
    f = free_reg(g, 0);
    if (f >= 0) {
        ins(g, "ld      %s, %s", rn[f], val_expr(g, it.v));
        ins(g, "push    %s", rn[f]);
    } else {
        ins(g, "push    hl");
        ins(g, "ld      hl, %s", val_expr(g, it.v));
        ins(g, "ex      (sp), hl");
    }
}

/* Bring memory cells into registers until at least k items are virtual. */
int fill(G *g, int k)
{
    if (k > VS_MAX - 1) return 0;
    while (nvs < k) {
        int f = free_reg(g, 0), i;
        if (f < 0) return 0;
        ins(g, "pop     %s", rn[f]);
        for (i = nvs; i > 0; i--) vs[i] = vs[i - 1];
        vs[0].kind = IT_REG;
        vs[0].r = f;
        nvs++;
    }
    return 1;
}

/* Turn the COND on top into a -1/0 value in a register. */
void materialize(G *g)
{
    const char *cc;
    int r, k;
    if (!nvs || top(0)->kind != IT_COND) return;
    cc = top(0)->cc;
    vdrop();
    r = get_free(g, 0, 0);          /* spilling uses push/ld/ex only: flags survive */
    if (r == R_HL && !strcmp(cc, "c")) ins(g, "sbc     hl, hl");
    else {
        k = newlab(g);
        ins(g, "ld      %s, 0", rn[r]);
        ins(g, "%s %s, %s__k%d", jr_cc(cc) ? "jr     " : "jp     ", inv_cc(cc), g->b.wl, k);
        ins(g, "dec     %s", rn[r]);
        klabel(g, k);
    }
    vpush_reg(r);
}

/* Put the item at depth d into register r (other items stay valid). */
int to_reg(G *g, int d, int r)
{
    Item *it = top(d);
    if (it->kind == IT_COND) return 0;
    if (it->kind == IT_REG && it->r == r) return 1;
    if (refs(r)) {
        int s = it->kind == IT_REG ? it->r : -1, f, i;
        if (s >= 0 && ((r == R_HL && s == R_DE) || (r == R_DE && s == R_HL))) {
            ins(g, "ex      de, hl");
            for (i = 0; i < nvs; i++)
                if (vs[i].kind == IT_REG) {
                    if (vs[i].r == R_HL) vs[i].r = R_DE;
                    else if (vs[i].r == R_DE) vs[i].r = R_HL;
                }
            return 1;
        }
        f = get_free(g, (1 << r) | (s >= 0 ? 1 << s : 0), d + 2 > 2 ? d + 2 : 2);
        it = top(d);
        if (refs(r)) {                          /* still occupied after spilling */
            if (f < 0) return 0;
            ins(g, "ld      %s, %s", rh[f], rh[r]);
            ins(g, "ld      %s, %s", rl[f], rl[r]);
            for (i = 0; i < nvs; i++) if (vs[i].kind == IT_REG && vs[i].r == r) vs[i].r = f;
            it = top(d);
        }
    }
    if (it->kind == IT_REG) {
        int s = it->r;
        if (((r == R_HL && s == R_DE) || (r == R_DE && s == R_HL)) && refs(s) == 1) ins(g, "ex      de, hl");
        else { ins(g, "ld      %s, %s", rh[r], rh[s]); ins(g, "ld      %s, %s", rl[r], rl[s]); }
    } else ins(g, "ld      %s, %s", rn[r], val_expr(g, it->v));
    it->kind = IT_REG;
    it->r = r;
    return 1;
}

/* Like to_reg, and no other item uses r (so it can be modified in place). */
int own(G *g, int d, int r)
{
    int f, i;
    if (!to_reg(g, d, r)) return 0;
    if (refs(r) == 1) return 1;
    f = get_free(g, 1 << r, d + 2 > 2 ? d + 2 : 2);
    if (f < 0) return 0;
    ins(g, "ld      %s, %s", rh[f], rh[r]);
    ins(g, "ld      %s, %s", rl[f], rl[r]);
    for (i = 0; i < nvs; i++)
        if (i != nvs - 1 - d && vs[i].kind == IT_REG && vs[i].r == r) vs[i].r = f;
    return 1;
}

/* Own the item at depth d in any register (the one it is in, if possible). */
int own_any(G *g, int d)
{
    Item *it = top(d);
    int r;
    if (it->kind == IT_REG) return own(g, d, it->r) ? top(d)->r : -1;   /* top(d): spilling shifts vs */
    if (it->kind == IT_COND) return -1;
    r = get_free(g, 0, d + 1);
    if (r < 0) return -1;
    return own(g, d, r) ? top(d)->r : -1;
}

/* Item at depth dh in HL (owned), item at depth ds in another register; returns it. */
int pair_hl(G *g, int dh, int ds)
{
    Item *s = top(ds);
    int f;
    if (top(dh)->kind == IT_COND || s->kind == IT_COND) return -1;
    if (s->kind == IT_REG && s->r == R_HL) {
        Item *h = top(dh);
        if (h->kind == IT_REG && h->r == R_DE && refs(R_HL) == 1 && refs(R_DE) == 1) {
            ins(g, "ex      de, hl");
            h->r = R_HL;
            s->r = R_DE;
        } else {
            f = get_free(g, 1 << R_HL, 2);
            if (f < 0) return -1;
            s = top(ds);
            ins(g, "ld      %s, h", rh[f]);
            ins(g, "ld      %s, l", rl[f]);
            s->r = f;
        }
    }
    if (!own(g, dh, R_HL)) return -1;
    s = top(ds);
    if (s->kind == IT_CONST) {
        f = get_free(g, 1 << R_HL, 2);
        if (f < 0) return -1;
        s = top(ds);
        ins(g, "ld      %s, %s", rn[f], val_expr(g, s->v));
        s->kind = IT_REG;
        s->r = f;
    }
    return s->r;
}

/* Canonical state: TOS in HL, the rest in memory. avoid: registers not to use as scratch. */
void flush(G *g)
{
    materialize(g);
    if (nvs == 0) { ins(g, "pop     hl"); vpush_reg(R_HL); return; }
    while (nvs > 1) spill_bottom(g);
    to_reg(g, 0, R_HL);
}
