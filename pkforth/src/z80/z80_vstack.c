/* z80_vstack.c - Z80 code generation: the virtual stack (gen.h's items) in HL, DE and BC.
 * The engine (src/gen/vgen.c) moves the items; this file gives it the Z80's instructions
 * (z80_vops), and the moves the Z80's own operations need (pair_hl). */
#include "z80.h"

/* ---------------------------------------------------------------- virtual stack */

/* The top cells of the data stack that are not in memory (gen.h: vs, nvs). Canonical state:
 * one REG HL item (the TOS) with everything else in memory. A COND item's cc is a Z80
 * condition (z, nz, c, nc, p, m, pe, po). */
const char *rl[] = { "l", "e", "c" };
const char *rh[] = { "h", "d", "b" };
const char *rn[] = { "hl", "de", "bc" };

int bc_reserved(G *g) { return (g->b.reserved & (1 << R_BC)) != 0; }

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

/* ---------------------------------------------------------------- the engine's operations */

static void op_push(Gen *g, int r) { gen_ins(g, "push    %s", rn[r]); }
static void op_pop(Gen *g, int r) { gen_ins(g, "pop     %s", rn[r]); }

static void op_push_const(Gen *g, Value v, int f)
{
    if (f >= 0) {
        gen_ins(g, "ld      %s, %s", rn[f], gen_val_expr(g, v));
        gen_ins(g, "push    %s", rn[f]);
    } else {
        gen_ins(g, "push    hl");
        gen_ins(g, "ld      hl, %s", gen_val_expr(g, v));
        gen_ins(g, "ex      (sp), hl");
    }
}

static void op_drop_mem(Gen *g)
{
    int f = vg_free_reg(g, 0);
    if (f >= 0) gen_ins(g, "pop     %s", rn[f]); else { gen_ins(g, "inc     sp"); gen_ins(g, "inc     sp"); }
}

static void op_mov(Gen *g, int d, int s) { gen_ins(g, "ld      %s, %s", rh[d], rh[s]); gen_ins(g, "ld      %s, %s", rl[d], rl[s]); }

static int op_xchg(Gen *g, int a, int b)
{
    if (!((a == R_HL && b == R_DE) || (a == R_DE && b == R_HL))) return 0;
    gen_ins(g, "ex      de, hl");
    return 1;
}

static void op_ld_const(Gen *g, int r, Value v) { gen_ins(g, "ld      %s, %s", rn[r], gen_val_expr(g, v)); }

/* r = cc ? -1 : 0, with ld / jr / dec, which keep the flags until the jump */
static void op_cond_to_reg(Gen *g, const char *cc, int r)
{
    int k;
    if (r == R_HL && !strcmp(cc, "c")) gen_ins(g, "sbc     hl, hl");
    else {
        k = gen_newlab(g);
        gen_ins(g, "ld      %s, 0", rn[r]);
        gen_ins(g, "%s %s, %s__k%d", jr_cc(cc) ? "jr     " : "jp     ", inv_cc(cc), g->wl, k);
        gen_ins(g, "dec     %s", rn[r]);
        gen_klabel(g, k);
    }
}

static void op_jump(Gen *g, const char *cc, int L)
{
    if (cc) gen_ins(g, "jp      %s, %s__%d", cc, g->wl, L);
    else gen_ins(g, "jp      %s__%d", g->wl, L);
}

static void op_call(Gen *g, Word *w) { gen_ins(g, "call    %s", gen_word_label(g, w)); }

static const int z80_order[] = { R_HL, R_DE, R_BC };

const VOps z80_vops = {
    R_HL, R_DE, z80_order, 3,
    op_push, op_pop, op_push_const, op_drop_mem, op_mov, op_xchg, op_ld_const, op_cond_to_reg, inv_cc,
    v_test_zero_gen, "z", op_jump, op_call, tail_ok, z80_ir, NULL, NULL, 0, 1, 0, 0, 0,
};

/* ---------------------------------------------------------------- the Z80's own moves */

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
