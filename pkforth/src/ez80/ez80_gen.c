/* ez80_gen.c - eZ80 code generation, in ADL mode: 24-bit registers, addresses and cells.
 *
 * Runtime model (the conventions of rt/ez80/):
 *   HL     the top of the data stack (TOS)
 *   IX     the rest of the data stack: (IX+0) is the second item, (IX+3) the third...; the
 *          stack grows down. rt_sp0 holds IX of the empty stack; DEPTH = (rt_sp0 - IX) / 3.
 *   SP     the return stack: return addresses, and a frame for each word that has >R cells
 *          or DO loops (3 bytes per cell). SP does not move inside a word between calls, so
 *          a cell is at a fixed offset from it: "ld iy, 0 / add iy, sp", then (IY+d).
 *   IY, A, BC, DE   scratch; runtime routines keep IX except where they say otherwise. In a loop
 *          whose body calls no word, BC or IY holds its index, its count or its address in a table.
 *
 * The eZ80 has no instruction that reaches the top byte of HL alone, so the code works on
 * whole 24-bit registers (add, adc, sbc, ld rr,(ix+d), lea) or on memory, byte by byte (shifts to
 * the right, and the runtime routines for AND, OR and XOR).
 *
 * The code is made by the optimising generator's engine (src/gen/vgen.c): between calls, the
 * top items of the stack stay in HL, DE and BC, as constants, or as a condition in the flags,
 * and the operations work on them there (ez80_opt.c). This file gives the engine the eZ80's
 * instructions (ez80_vops) and the IR ops that are the back end's own (ez80_ir): primitives,
 * DO loops (an innermost one whose body calls no word in BC and IY), I, >R, R@ and
 * R>. IY, the frame's base, is set once and kept until a label or a call. A peephole pass
 * then removes the push and pop of the TOS left between the generic code of primitives
 * (ez80_prim.c), and those of ez80_peep.c follow. What every back end shares is in src/gen/.
 */
#include "../version.h"
#include "ez80.h"

const char *rn[] = { "hl", "de", "bc" };
const char *rl[] = { "l", "e", "c" };
const char *rh[] = { "h", "d", "b" };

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

int jr_cc(const char *cc) { return !strcmp(cc, "z") || !strcmp(cc, "nz") || !strcmp(cc, "c") || !strcmp(cc, "nc"); }

/* IY no longer holds the frame's base (code that changed it) */
void iy_lost(E *e)
{
    e->iy_ok = 0;
    if (e->iy_loop && !e->iy_loop->no_iy) e->iy_loop->no_iy = e->again = 1;
    if (e->iy_bad && e->lab_pending >= 0 && !e->iy_bad[e->lab_pending]) { e->iy_bad[e->lab_pending] = 1; e->iy_changed = 1; }
}

void frame_base(E *e)
{
    e->frame_used = 1;
    if (e->iy_ok) return;
    if (e->iy_loop && !e->iy_loop->no_iy) e->iy_loop->no_iy = e->again = 1;
    ins(e, "ld      iy, 0");
    ins(e, "add     iy, sp");
    e->iy_ok = 1;
}

/* ---------------------------------------------------------------- the engine's operations
 * push, pop, ld, lea and ex leave the flags alone, as the engine needs between a comparison
 * and its branch. A copy from one register to another goes through SP. */

static void op_push(Gen *g, int r) { gen_ins(g, "lea     ix, ix-3"); gen_ins(g, "ld      (ix+0), %s", rn[r]); }
static void op_pop(Gen *g, int r) { gen_ins(g, "ld      %s, (ix+0)", rn[r]); gen_ins(g, "lea     ix, ix+3"); }

static void op_push_const(Gen *g, Value v, int f)
{
    if (f >= 0) {
        gen_ins(g, "ld      %s, %s", rn[f], gen_val_expr(g, v));
        op_push(g, f);
    } else {
        gen_ins(g, "ld      iy, %s", gen_val_expr(g, v));
        gen_ins(g, "lea     ix, ix-3");
        gen_ins(g, "ld      (ix+0), iy");
        iy_lost((E *)g);
    }
}

static void op_drop_mem(Gen *g) { gen_ins(g, "lea     ix, ix+3"); }
static void op_mov(Gen *g, int d, int s) { gen_ins(g, "push    %s", rn[s]); gen_ins(g, "pop     %s", rn[d]); }

static int op_xchg(Gen *g, int a, int b)
{
    if (!((a == R_HL && b == R_DE) || (a == R_DE && b == R_HL))) return 0;
    gen_ins(g, "ex      de, hl");
    return 1;
}

static void op_ld_const(Gen *g, int r, Value v) { gen_ins(g, "ld      %s, %s", rn[r], gen_val_expr(g, v)); }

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
    E *e = (E *)g;
    if (e->iy_bad && !e->iy_ok && !e->iy_bad[L]) { e->iy_bad[L] = 1; e->iy_changed = 1; }
    if (cc) gen_ins(g, "jp      %s, %s__%d", cc, g->wl, L);
    else gen_ins(g, "jp      %s__%d", g->wl, L);
}

static void op_call(Gen *g, Word *w) { gen_ins(g, "call    %s", gen_word_label(g, w)); }

/* CALL ; EXIT is a jump when the word has no frame to free */
static int tail_ok(Gen *g, Def *d, int i)
{
    return !((E *)g)->frame && i + 1 < d->code.n && d->code.a[i].op == I_CALL && d->code.a[i + 1].op == I_EXIT;
}

/* IY no longer holds the frame's base after a call. At a label, it holds it when every path
 * that reaches the label does: gen_word generates the word again until the labels where it
 * does not (iy_bad) are all known. The moves that make the path falling into a label match
 * its layout come after this, and may change IY too (iy_lost). */
static void op_start(Gen *g, Def *d, int i)
{
    E *e = (E *)g;
    Ir *x = &d->code.a[i];
    e->lab_pending = -1;
    if (x->op == I_CALL) e->iy_ok = 0;
    else if (x->op == I_LABEL) {
        if (!e->iy_bad) { e->iy_ok = 0; return; }
        if (!g->dead && !e->iy_ok && !e->iy_bad[x->a]) { e->iy_bad[x->a] = 1; e->iy_changed = 1; }
        e->iy_ok = !e->iy_bad[x->a];
        if (!g->dead) e->lab_pending = x->a;
    }
}

static void ez80_ir(Gen *gb, Def *d, int i);

static const int ez80_order[] = { R_HL, R_DE, R_BC };

static const VOps ez80_vops = {
    R_HL, R_DE, ez80_order, 3,
    op_push, op_pop, op_push_const, op_drop_mem, op_mov, op_xchg, op_ld_const, op_cond_to_reg, inv_cc,
    v_test_zero, "z", op_jump, op_call, tail_ok, ez80_ir, op_start, NULL, 0, 0, 1, 0,
};

/* ---------------------------------------------------------------- IR ops */

static void prologue(E *e)
{
    if (!e->frame) return;
    ins(e, "ld      iy, %d", -e->frame);
    ins(e, "add     iy, sp");
    ins(e, "ld      sp, iy");
}

static void epilogue(E *e)
{
    if (e->frame) {
        ins(e, "ld      iy, %d", e->frame);
        ins(e, "add     iy, sp");
        ins(e, "ld      sp, iy");
    }
    ins(e, "ret");
}

static void jump(E *e, const char *cc, int L) { op_jump(&e->b, cc, L); }

/* the code calls a routine other than rt_emit (which keeps every register) */
static int calls_routine(const char *s)
{
    const char *p = s;
    while ((p = strstr(p, "call    ")) != NULL) {
        if (strncmp(p + 8, "rt_emit", 7) || isalnum((unsigned char)p[15]) || p[15] == '_') return 1;
        p += 8;
    }
    return 0;
}

/* The generic code of a primitive, on the canonical stack. With a loop index in BC, BC is
 * saved around code that uses it or calls a routine (which may change it); a routine may
 * change IY too. */
static void ir_prim(E *e, Def *d, int i)
{
    Ir *x = &d->code.a[i];
    Buf snip = { 0 };
    Buf *out = e->b.out;
    int calls, used;
    if (x->a == P_CFETCH && (used = v_cfetch_test(e, d, i, NULL)) >= 0) { e->b.skip_ops = used; return; }
    if (v_prim(e, (Prim)x->a)) return;
    flush(e);
    e->b.out = &snip;
    gen_prim(e, (Prim)x->a, x->loc);
    e->b.out = out;
    calls = snip.s && calls_routine(snip.s);
    if (e->b.reserved && snip.s && (calls || strstr(snip.s, "bc"))) {
        ins(e, "push    bc");
        buf_puts(out, snip.s);
        ins(e, "pop     bc");
    } else if (snip.s) buf_puts(out, snip.s);
    if (calls || (snip.s && strstr(snip.s, "iy"))) iy_lost(e);
    buf_free(&snip);
    nvs = 0;
    vpush_reg(R_HL);
}

/* the item on top into a frame cell, and off the stack */
static void cell_store(E *e, int off)
{
    Item *t;
    materialize(e);
    if (!fill(e, 1)) flush(e);
    t = top(0);
    if (t->kind == IT_CONST) {
        int f = get_free(e, 0, 1);
        if (f < 0) { flush(e); t = top(0); }
        else { t = top(0); ins(e, "ld      %s, %s", rn[f], val_expr(e, t->v)); t->kind = IT_REG; t->r = f; }
    }
    frame_base(e);
    ins(e, "ld      (iy+%d), %s", off, rn[t->r]);
    vdrop();
}

/* a frame cell onto the stack, into a free register */
static void cell_load(E *e, int off)
{
    int r;
    materialize(e);
    r = get_free(e, 0, 0);
    if (r < 0 || nvs >= VS_MAX - 1) { flush(e); push_tos(e); r = R_HL; nvs = 0; }
    frame_base(e);
    ins(e, "ld      %s, (iy+%d)", rn[r], off);
    vpush_reg(r);
}

/* I. In BC, the item is BC itself, until something changes it. In IY, with the @ C@ ! C! after it
 * (and CELL+ between them): the ops it took are in e->b.skip_ops. */
static void ir_index(E *e, Def *d, int i)
{
    ELoop *li = &e->loops[d->code.a[i].a];
    int r, k = i + 1, off = 0, p, used;
    char at[16];
    if (!li->in_bc && !li->idx_iy) { cell_load(e, idx_off(e, d->code.a[i].a)); return; }
    materialize(e);
    if (nvs >= VS_MAX - 1) vg_spill_bottom(&e->b);
    if (!li->in_iy && !li->idx_iy) { vpush_reg(R_BC); return; }
    if (k < d->code.n && d->code.a[k].op == I_PRIM && d->code.a[k].a == P_CELLPLUS) { off = 3; k++; }
    p = k < d->code.n && d->code.a[k].op == I_PRIM ? (int)d->code.a[k].a : -1;
    snprintf(at, sizeof at, "(iy+%d)", off);
    e->b.skip_ops = k - i;
    if (p == P_CFETCH && (used = v_cfetch_test(e, d, k, at)) >= 0) { e->b.skip_ops += used; return; }
    if (p == P_FETCH || p == P_CFETCH) {
        r = get_free(e, 0, 0);
        if (p == P_FETCH) ins(e, "ld      %s, %s", rn[r], at);
        else { ins(e, "ld      a, %s", at); clear_reg(e, r); ins(e, "ld      %s, a", rl[r]); }
        vpush_reg(r);
        return;
    }
    if ((p == P_STORE || p == P_CSTORE) && fill(e, 1) && !(p == P_CSTORE && top(0)->kind == IT_CONST && top(0)->v.sym)) {
        Item *x = top(0);
        if (p == P_CSTORE && x->kind == IT_CONST) ins(e, "ld      %s, %d", at, (int)(num(x) & 255));
        else if (p == P_CSTORE) ins(e, "ld      %s, %s", at, rl[x->r]);
        else {
            if (x->kind == IT_CONST) {
                r = get_free(e, 0, 1);
                x = top(0);
                ins(e, "ld      %s, %s", rn[r], val_expr(e, x->v));
                x->kind = IT_REG;
                x->r = r;
            }
            ins(e, "ld      %s, %s", at, rn[x->r]);
        }
        vdrop();
        return;
    }
    r = get_free(e, 0, 0);
    ins(e, "lea     %s, iy+%d", rn[r], off);
    e->b.skip_ops = off ? 1 : 0;
    vpush_reg(r);
}

/* BC for a loop's index: the other items in BC move out; 0 if they cannot */
static int bc_for_index(E *e)
{
    int i, others = 0, f;
    for (i = 0; i < nvs - 1; i++) if (vs[i].kind == IT_REG && vs[i].r == R_BC) others = 1;
    if (!others) return 1;
    f = get_free(e, 1 << R_BC, 2);
    if (f < 0) return 0;
    ins(e, "push    bc"); ins(e, "pop     %s", rn[f]);
    for (i = 0; i < nvs - 1; i++) if (vs[i].kind == IT_REG && vs[i].r == R_BC) vs[i].r = f;
    return 1;
}

/* the item on top into BC, and off the stack */
static void item_to_bc(E *e)
{
    Item *t = top(0);
    if (t->kind == IT_CONST) ins(e, "ld      bc, %s", val_expr(e, t->v));
    else if (t->r != R_BC) { ins(e, "push    %s", rn[t->r]); ins(e, "pop     bc"); }
    vdrop();
    e->b.reserved |= 1 << R_BC;
}

/* A loop that counts (its count in e->loops, or 0: BC holds it) or that runs on an address in IY
 * (BC: the count, or the limit). limit and index are items; test: ?DO compares them */
static void do_count(E *e, Ir *x, ELoop *li, int test)
{
    if (li->in_iy) {
        Item *idx = top(0);
        if (idx->kind == IT_CONST) ins(e, "ld      iy, %s", val_expr(e, idx->v));
        else { ins(e, "push    %s", rn[idx->r]); ins(e, "pop     iy"); }
        e->iy_ok = 0;
        e->iy_loop = li;
        if (test) {                             /* Z = (index == limit) */
            int s = pair(e, 0, 1, 0);
            ins(e, "or      a"); ins(e, "sbc     hl, %s", rn[s]); ins(e, "add     hl, %s", rn[s]);
        }
        vdrop();
        bc_for_index(e);
    } else if (!li->count) {                    /* the count: limit - index */
        if (is_num(top(0)) && !num(top(0))) {
            vdrop();
            if (test && top(0)->kind == IT_REG) { Item c = *top(0); v_test_zero(&e->b); vs[nvs++] = c; }
        } else {
            int s = pair(e, 1, 0, 1);
            ins(e, "or      a"); ins(e, "sbc     hl, %s", rn[s]);
            vdrop();
        }
        bc_for_index(e);
    } else {
        vdrop();
        bc_for_index(e);
    }
    if (li->count) {
        int n = li->count;
        vdrop();
        vpush_reg(R_BC);                        /* (so that the items in it move out) */
        bc_for_index(e);
        vdrop();
        if (n <= 256) ins(e, "ld      b, %d", n & 255);
        else ins(e, "ld      bc, %d", ((((n - 1) >> 8) + 1) & 255) << 8 | (n & 255));
        e->b.reserved |= 1 << R_BC;
    } else item_to_bc(e);
    if (test) {
        e->b.flags_live++; to_label(e, x->c); e->b.flags_live--;
        jump(e, "z", x->c);
    }
}

/* DO / ?DO ( limit index -- ): the index into BC or its cell; a constant limit stays in the
 * code, where LOOP compares with it. ?DO compares first: the moves and the stores after it
 * leave Z alone (add iy, sp changes C only). */
static void ir_do(E *e, Ir *x)
{
    ELoop *li = &e->loops[x->a];
    Item *lim, *idx;
    int test, s, both;
    materialize(e);
    if (!fill(e, 2)) { flush(e); fill(e, 2); }
    lim = top(1); idx = top(0);
    both = lim->kind == IT_CONST && idx->kind == IT_CONST && lim->v.sym == idx->v.sym;
    if (x->b && both && cell_of(lim->v.n) == cell_of(idx->v.n)) {
        li->in_bc = li->in_iy = 0;
        vdrop(); vdrop();                       /* ?DO that never runs */
        to_label(e, x->c);
        jump(e, NULL, x->c);
        e->b.dead = 1;
        return;
    }
    test = x->b && !(lim->kind == IT_CONST && idx->kind == IT_CONST);
    li->lim_const = lim->kind == IT_CONST;
    li->lim = lim->v;
    li->count = 0;
    if (both && (li->down || li->in_iy)) {
        uint32_t n = (uint32_t)ucell_of((int64_t)lim->v.n - idx->v.n) / (uint32_t)(li->step ? li->step : 1);
        if (n >= 1 && n <= 65536) li->count = (int)n;
    }
    if (li->in_iy || (li->down && li->in_bc)) { do_count(e, x, li, test); return; }
    if (li->down && li->count && li->count <= 256) {        /* a byte in the frame counts */
        vdrop(); vdrop();
        ins(e, "ld      a, %d", li->count & 255);
        frame_base(e);
        ins(e, "ld      (iy+%d), a", idx_off(e, x->a));
        return;
    }
    li->down = 0;
    if (li->idx_iy && !li->lim_const) { li->idx_iy = 0; li->no_iy = e->again = 1; }
    if (li->idx_iy) {
        if (idx->kind == IT_CONST) ins(e, "ld      iy, %s", val_expr(e, idx->v));
        else { ins(e, "push    %s", rn[idx->r]); ins(e, "pop     iy"); }
        e->iy_ok = 0;
        e->iy_loop = li;
        vdrop();
        if (test) {
            s = idx->kind == IT_CONST ? 0 : (vpush_reg(idx->r), pair(e, 0, 1, 0));
            ins(e, "or      a"); ins(e, "sbc     hl, %s", rn[s]); ins(e, "add     hl, %s", rn[s]);
            vdrop();
        }
        vdrop();
        if (test) {
            e->b.flags_live++; to_label(e, x->c); e->b.flags_live--;
            jump(e, "z", x->c);
        }
        return;
    }
    if (li->in_bc && !bc_for_index(e)) li->in_bc = 0;
    if (li->in_bc) {
        idx = top(0);
        if (idx->kind == IT_CONST) ins(e, "ld      bc, %s", val_expr(e, idx->v));
        else if (idx->r != R_BC) { ins(e, "push    %s", rn[idx->r]); ins(e, "pop     bc"); }
        idx->kind = IT_REG;
        idx->r = R_BC;
        e->b.reserved |= 1 << R_BC;
    }
    if (test) {                                 /* Z = (index == limit) */
        s = pair(e, 0, 1, 0);
        if (s < 0) { diag_error(x->loc, "internal: eZ80 ?DO"); return; }
        ins(e, "or      a"); ins(e, "sbc     hl, %s", rn[s]); ins(e, "add     hl, %s", rn[s]);
    }
    if (li->in_bc) vdrop(); else cell_store(e, idx_off(e, x->a));
    if (li->lim_const) vdrop(); else cell_store(e, lim_off(e, x->a));
    if (test) {
        e->b.flags_live++; to_label(e, x->c); e->b.flags_live--;
        jump(e, "z", x->c);
    }
}

/* LOOP: a count down to 0; or the index + 1, or + the step (in BC, in IY, or through BC from its
 * cell), compared with the limit in HL. A label's layout keeps items in HL and DE only, so BC is
 * free here. */
static void ir_loop(E *e, Ir *x)
{
    ELoop *li = &e->loops[x->a];
    int hl_live, k, step = li->step ? li->step : 1;
    to_label(e, x->b);
    hl_live = refs(R_HL) > 0;
    if (li->in_iy || li->idx_iy) {
        if (step == 1) ins(e, "inc     iy"); else ins(e, "lea     iy, iy+%d", step);
        e->iy_loop = NULL;
    }
    if (li->in_iy || li->in_bc) e->b.reserved &= ~(1 << R_BC);
    if (li->count && li->in_bc) {
        if (li->count > 256) { ins(e, "dec     c"); jump(e, "nz", x->b); }
        ins(e, "dec     b");
        jump(e, "nz", x->b);
        return;
    }
    if (li->count && li->down) {
        frame_base(e);
        ins(e, "dec     (iy+%d)", idx_off(e, x->a));
        jump(e, "nz", x->b);
        return;
    }
    if (li->in_iy || li->idx_iy || (li->down && li->in_bc)) {
        if (li->idx_iy) ins(e, "ld      bc, %s", val_expr(e, li->lim));
        if (hl_live) ins(e, "push    hl");
        if (!li->down) { ins(e, "lea     hl, iy+0"); ins(e, "or      a"); ins(e, "sbc     hl, bc"); }
        else { ins(e, "dec     bc"); ins(e, "or      a"); ins(e, "sbc     hl, hl"); ins(e, "adc     hl, bc"); }
        if (hl_live) ins(e, "pop     hl");
        jump(e, "nz", x->b);
        return;
    }
    if (li->in_bc) for (k = 0; k < step; k++) ins(e, "inc     bc");
    else {
        frame_base(e);
        ins(e, "ld      bc, (iy+%d)", idx_off(e, x->a));
        for (k = 0; k < step; k++) ins(e, "inc     bc");
        ins(e, "ld      (iy+%d), bc", idx_off(e, x->a));
    }
    if (!li->lim_const) frame_base(e);
    if (hl_live) ins(e, "push    hl");
    if (li->lim_const) ins(e, "ld      hl, %s", val_expr(e, li->lim));
    else ins(e, "ld      hl, (iy+%d)", lim_off(e, x->a));
    ins(e, "or      a");
    ins(e, "sbc     hl, bc");
    if (hl_live) ins(e, "pop     hl");
    jump(e, "nz", x->b);
}

/* +LOOP: the loop ends when the index crosses the boundary between limit-1 and limit: with
   v = (index - limit) + 2^23, that is a signed overflow of v + step */
static void ir_ploop(E *e, Ir *x)
{
    ELoop *li = &e->loops[x->a];
    flush(e);                                   /* the step in HL; the label's layout is 1 (force1) */
    ins(e, "ex      de, hl");                   /* DE = step */
    frame_base(e);
    ins(e, "ld      hl, (iy+%d)", idx_off(e, x->a));
    ins(e, "add     hl, de");
    ins(e, "ld      (iy+%d), hl", idx_off(e, x->a));
    ins(e, "or      a");
    ins(e, "sbc     hl, de");                   /* the old index */
    if (li->lim_const) ins(e, "ld      bc, %s", val_expr(e, li->lim));
    else ins(e, "ld      bc, (iy+%d)", lim_off(e, x->a));
    ins(e, "or      a");
    ins(e, "sbc     hl, bc");
    ins(e, "ld      bc, 800000h");
    ins(e, "add     hl, bc");
    ins(e, "or      a");
    ins(e, "adc     hl, de");                   /* P/V: the boundary was crossed */
    pop_tos(e);
    jump(e, "po", x->b);
}

static void ez80_ir(Gen *gb, Def *d, int i)
{
    E *e = (E *)gb;
    Ir *x = &d->code.a[i];
    switch (x->op) {
    case I_PRIM: ir_prim(e, d, i); break;
    case I_DO: ir_do(e, x); break;
    case I_LOOP: ir_loop(e, x); break;
    case I_PLOOP: ir_ploop(e, x); break;
    case I_LOOPI: ir_index(e, d, i); break;
    case I_RPUSH: cell_store(e, slot_off(x->a)); break;
    case I_RPOP: case I_RFETCH: cell_load(e, slot_off(x->a)); break;
    default:
        diag_error(x->loc, "internal: IR op %s in compiled code", ir_opname(x->op));
        break;
    }
}

/* ---------------------------------------------------------------- peephole */

static int is(const char *l, const char *t) { return line_is_code(l) && !strcmp(line_op(l), t); }

/* line l is the label name ("name:") */
static int label_is(const char *l, const char *name)
{
    size_t n = strlen(name);
    return !strncmp(l, name, n) && l[n] == ':' && !l[n + 1];
}

/* Between snippets the TOS is often pushed and popped at once. On consecutive code lines:
 *   push TOS, pop TOS                  -> nothing
 *   pop TOS, push TOS                  -> ld hl, (ix+0)
 *   push TOS, ld hl, X, pop DE         -> ex de, hl / ld hl, X      (X: a number or label)
 *   ld hl, X, ex de, hl, ld hl, Y      -> ld de, X / ld hl, Y
 *   jp cc, L / ret / L:                -> ret ncc / L:               (a return on a condition)
 */
static void peephole(Lines *ls)
{
    int changed = 1, i, j, n;
    int c[5];
    while (changed) {
        changed = 0;
        for (i = 0; i < ls->n; i++) {
            if (!line_is_code(ls->a[i])) continue;
            c[0] = i;
            for (n = 1, j = i; n < 5; n++) {
                j = lines_next_code(ls, j);
                if (j < 0 || !line_is_code(ls->a[j])) break;
                c[n] = j;
            }
            if (n >= 4 && is(ls->a[c[0]], "lea     ix, ix-3") && is(ls->a[c[1]], "ld      (ix+0), hl")
                && is(ls->a[c[2]], "ld      hl, (ix+0)") && is(ls->a[c[3]], "lea     ix, ix+3")) {
                for (j = 0; j < 4; j++) line_kill(ls, c[j]);
                changed = 1;
            } else if (n >= 4 && is(ls->a[c[0]], "ld      hl, (ix+0)") && is(ls->a[c[1]], "lea     ix, ix+3")
                       && is(ls->a[c[2]], "lea     ix, ix-3") && is(ls->a[c[3]], "ld      (ix+0), hl")) {
                for (j = 1; j < 4; j++) line_kill(ls, c[j]);
                changed = 1;
            } else if (n >= 2 && !strncmp(line_op(ls->a[c[0]]), "jp      ", 8) && strchr(line_op(ls->a[c[0]]), ',')
                       && is(ls->a[c[1]], "ret") && c[1] + 1 < ls->n && label_is(ls->a[c[1] + 1], strchr(line_op(ls->a[c[0]]), ',') + 2)) {
                char cc[4], t[32];
                const char *op = line_op(ls->a[c[0]]) + 8;
                size_t k = (size_t)(strchr(op, ',') - op);
                if (k < sizeof cc) {
                    memcpy(cc, op, k);
                    cc[k] = 0;
                    snprintf(t, sizeof t, "        ret     %s", inv_cc(cc));
                    lines_set(ls, c[0], t);
                    line_kill(ls, c[1]);
                    changed = 1;
                }
            } else if (n >= 3 && !strncmp(line_op(ls->a[c[0]]), "ld      hl, ", 12) && is(ls->a[c[1]], "ex      de, hl")
                       && !strncmp(line_op(ls->a[c[2]]), "ld      hl, ", 12) && !strstr(line_op(ls->a[c[2]]), "(hl")) {
                Buf t = { 0 };
                buf_printf(&t, "        ld      de, %s", line_op(ls->a[c[0]]) + 12);
                lines_set(ls, c[0], t.s);
                buf_free(&t);
                line_kill(ls, c[1]);
                changed = 1;
            } else if (n >= 5 && is(ls->a[c[0]], "lea     ix, ix-3") && is(ls->a[c[1]], "ld      (ix+0), hl")
                       && !strncmp(line_op(ls->a[c[2]]), "ld      hl, ", 12) && !strchr(line_op(ls->a[c[2]]), '(')
                       && is(ls->a[c[3]], "ld      de, (ix+0)") && is(ls->a[c[4]], "lea     ix, ix+3")) {
                char *t = xstrdup(ls->a[c[2]]);
                lines_set(ls, c[0], "        ex      de, hl");
                lines_set(ls, c[1], t);
                free(t);
                line_kill(ls, c[2]); line_kill(ls, c[3]); line_kill(ls, c[4]);
                changed = 1;
            }
        }
    }
}

/* ---------------------------------------------------------------- words */

/* The index of an innermost DO loop whose body calls no word, and runs none through EXECUTE or
 * CATCH, goes to BC; not when the body has a loop of its own (BEGIN ... UNTIL, a backward
 * branch): that loop would have only HL and DE for the stack. */
static int bc_loop_ok(Def *d, int i, void *ctx)
{
    int id = d->code.a[i].a, j, k;
    (void)ctx;
    for (j = i + 1; j < d->code.n; j++) {
        Ir *x = &d->code.a[j];
        if (x->op == I_LOOP && x->a == id) return 1;
        if (x->op == I_PLOOP || x->op == I_DO || x->op == I_CALL) return 0;
        if (x->op == I_PRIM && (x->a == P_EXECUTE || x->a == P_CATCH)) return 0;
        if (x->op == I_BRANCH || x->op == I_0BRANCH)
            for (k = i + 1; k < j; k++)
                if (d->code.a[k].op == I_LABEL && d->code.a[k].a == x->a) return 0;
    }
    return 0;
}

/* The body with its EXIT and tail-call markers expanded */
static void expand_body(E *e, const char *body, Buf *out)
{
    const char *p = body;
    Buf *saved = e->b.out;
    e->b.out = out;
    while (*p) {
        const char *q = strchr(p, '\n');
        size_t n = q ? (size_t)(q - p) : strlen(p);
        if (!strncmp(p, MARK_EXIT, strlen(MARK_EXIT))) epilogue(e);
        else if (!strncmp(p, MARK_TAIL, strlen(MARK_TAIL)))
            ins(e, "jp      %.*s", (int)(n - strlen(MARK_TAIL)), p + strlen(MARK_TAIL));
        else buf_printf(out, "%.*s\n", (int)n, p);
        p = q ? q + 1 : p + n;
    }
    e->b.out = saved;
}

/* the same loop, but for the loops of its own that its body has (BEGIN ... UNTIL): its index may be
 * in IY, when the body does not use IY and the limit is a constant */
static int iy_loop_ok(Def *d, int i)
{
    int id = d->code.a[i].a, j;
    for (j = i + 1; j < d->code.n; j++) {
        Ir *x = &d->code.a[j];
        if (x->op == I_LOOP && x->a == id) return 1;
        if (x->op == I_PLOOP || x->op == I_DO || x->op == I_CALL || x->op == I_RPUSH || x->op == I_RPOP || x->op == I_RFETCH) return 0;
        if (x->op == I_LOOPI && x->a != id) return 0;
        if (x->op == I_PRIM && (x->a == P_EXECUTE || x->a == P_CATCH)) return 0;
    }
    return 0;
}

static void gen_word(E *e, Word *w)
{
    Def *d = w->def;
    Buf body = { 0 }, full = { 0 };
    Lines ls = { 0 };
    int i, *step;
    e->b.w = w;
    e->d = d;
    e->b.wl = gen_word_label(&e->b, w);
    e->b.klab = 0;
    e->b.last_file = NULL;
    e->b.reserved = 0;
    step = ptr_loops(d, e->b.p->opt_size, bc_loop_ok, NULL);
    e->frame = 3 * (d->nslots + 2 * d->nloops);
    if (e->frame > 126)
        diag_error(w->loc, "%s: too many >R cells and loops for the eZ80 back end (%d bytes, at most 126)", w->name, e->frame);
    e->loops = xcalloc((size_t)d->nloops + 1, sizeof(ELoop));
    e->iy_bad = e->frame ? xcalloc((size_t)d->nlabels + 1, 1) : NULL;
    do {                                        /* until the labels without IY are all known, and
                                                   the loops that cannot have it */
        for (i = 0; i < d->code.n; i++) {
            ELoop *li = &e->loops[d->code.a[i].op == I_DO ? d->code.a[i].a : d->nloops];
            if (d->code.a[i].op != I_DO) continue;
            li->in_bc = bc_loop_ok(d, i, NULL);
            li->step = step[d->code.a[i].a];
            li->in_iy = li->in_bc && li->step && !li->no_iy;
            li->down = loop_end(d, i) >= 0 && !loop_uses_i(d, i);
            li->idx_iy = !li->in_bc && !li->no_iy && !li->down && iy_loop_ok(d, i);
        }
        buf_free(&body);
        e->iy_changed = e->again = e->frame_used = 0;
        e->iy_loop = NULL;
        e->iy_ok = e->frame > 0;                /* the prologue leaves IY = SP */
        e->b.klab = 0;
        e->b.reserved = 0;
        vg_body(&e->b, d, &body);
        if (!e->iy_changed && !e->again && e->frame && !e->frame_used) {
            e->frame = 0;                       /* the loops need none: again, without it */
            free(e->iy_bad);
            e->iy_bad = NULL;
            e->again = 1;
        }
    } while (e->iy_changed || e->again);
    free(step);
    free(e->iy_bad);
    e->iy_bad = NULL;
    free(e->loops);
    e->loops = NULL;
    e->b.out = &full;
    buf_printf(&full, "\n; ---- %s", w->name);
    if (w->loc.file) buf_printf(&full, "   (%s:%d)", gen_base_name(w->loc.file), w->loc.line);
    buf_puts(&full, "\n");
    lab(e, "%s", e->b.wl);
    prologue(e);
    expand_body(e, body.s ? body.s : "", &full);
    lines_split(full.s, &ls);
    peephole(&ls);
    stack_moves(&ls);
    done_already(&ls);
    short_jumps(&ls);
    for (i = 0; i < ls.n; i++)
        if (ls.a[i][0]) { buf_puts(&e->b.o, ls.a[i]); buf_putc(&e->b.o, '\n'); }
    lines_free(&ls);
    buf_free(&body);
    buf_free(&full);
    e->b.out = &e->b.o;
}

/* ---------------------------------------------------------------- program */

static const char *line_end(const char *p) { const char *q = strchr(p, '\n'); return q ? q + 1 : p + strlen(p); }

/* the last instruction of [s, e) is not ret or an unconditional jp / jr */
static int falls_through(const char *s, const char *e)
{
    char last[64] = "";
    const char *p = s;
    while (p < e) {
        const char *le = line_end(p), *q = p;
        char t[64];
        size_t n = 0;
        if (le > e) le = e;
        if (strncmp(q, "rt_", 3) == 0) {
            while (q < le && *q != ':') q++;
            if (q < le) q++;
        }
        for (; q < le && *q != ';'; q++) {
            int ch = tolower((unsigned char)*q);
            if (ch == '\t' || ch == '\r' || ch == '\n') ch = ' ';
            if (ch == ' ' && (n == 0 || t[n - 1] == ' ')) continue;
            if (n < sizeof t - 1) t[n++] = (char)ch;
        }
        while (n && t[n - 1] == ' ') n--;
        t[n] = 0;
        if (n) strcpy(last, t);
        p = le;
    }
    if (!strcmp(last, "ret") || !strcmp(last, "reti") || !strcmp(last, "retn")) return 0;
    if ((!strncmp(last, "jp ", 3) || !strncmp(last, "jr ", 3)) && !strchr(last, ',')) return 0;
    return 1;
}

static const char *const ez80_builtin[] = { "rt_exit", "rt_bsp", "rt_sp0", NULL };
static const AsmSyntax ez80_syntax = { "defb", "dw24", "defm", ez80_builtin, falls_through, NULL, 0, NULL, NULL };

static int ez80_generate(Program *p, Analysis *an, Buf *out)
{
    E e;
    int i;
    const char *const *l;
    Buf head = { 0 };
    memset(&e, 0, sizeof e);
    e.b.p = p;
    e.b.an = an;
    e.b.syn = &ez80_syntax;
    e.b.vops = &ez80_vops;
    e.b.out = &e.b.o;
    for (i = 0; i < an->code.n; i++) gen_word(&e, an->code.a[i]);
    buf_puts(&e.b.o, "\n; ======== data ========\n");
    gen_data(&e.b);
    gen_strings(&e.b);
    gen_runtime(&e.b);

    buf_printf(&head, "; Generated by pkforth " PKFORTH_VERSION ". Zilog's syntax (ZDS II): pkforth -o file.bin assembles it.\n");
    buf_printf(&head, "; eZ80, ADL mode: 24-bit cells. Data stack: TOS in HL, the rest at IX. Return stack: SP. Entry word: %s\n",
               p->entry->name);
    buf_printf(&head, "; Target: %s\n\n", p->plat->desc);
    if (p->plat->include) buf_printf(&head, "        include \"%s\"\n", p->plat->include);
    buf_puts(&head, "        .assume adl=1                   ; 24-bit addresses and registers\n");
    buf_printf(&head, "        org     0%06Xh\n", p->org);
    if (p->plat->head) for (l = p->plat->head; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "\n");
    buf_puts(&head, "; ======== start: set up the stacks, run the entry word, return ========\n");
    buf_puts(&head, "forth_start:\n");
    buf_puts(&head, "        ld      (rt_bsp), sp            ; the caller's stack\n");
    for (l = p->plat->start; *l; l++) buf_printf(&head, "%s\n", *l);
    if (gen_names(&e.b, "rt_sp0")) buf_puts(&head, "        ld      (rt_sp0), ix            ; the empty data stack\n");
    buf_puts(&head, "        ld      hl, 0                   ; the cell under it, in HL\n");
    buf_printf(&head, "        call    %s\n", gen_word_label(&e.b, p->entry));
    buf_puts(&head, "rt_exit:\n");
    buf_puts(&head, "        ld      sp, (rt_bsp)\n");
    for (l = p->plat->exit; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        ret\n");
    buf_puts(&head, "rt_bsp: dw24    0\n");
    if (gen_names(&e.b, "rt_sp0")) buf_puts(&head, "rt_sp0: dw24    0\n");

    buf_puts(out, head.s);
    buf_puts(out, e.b.o.s ? e.b.o.s : "");
    buf_puts(out, "\nforth_end:\n");
    buf_free(&head);
    return g_errors ? 1 : 0;
}

const Target target_ez80 = { "ez80", ez80_generate };
