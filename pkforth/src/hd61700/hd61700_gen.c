/* hd61700_gen.c - code generation for Hitachi's HD61700, the processor of Casio's PB-1000,
 * FX-870P and VX-4. 16-bit cells, low byte first. The assembly has the syntax of HD61, the cross
 * assembler of Ao, which pkforth's own assembler takes (src/asm/hd61700asm.c). The rest of the
 * back end:
 *   hd61700_prim.c   the primitives, on the virtual stack
 *   hd61700_peep.c   the peephole passes
 *   hd61700.h        what they share (H, the generator's state)
 *
 * Runtime model (the conventions of rt/hd61700/). The processor has 32 registers of a byte; a
 * cell is in two of them, $n the low byte and $n+1 the high byte, named by $n.
 *   $0     the top of the data stack (TOS)
 *   US     the rest of the data stack, which grows down: PHUW and PPUW. rt_sp0 holds US of the
 *          empty stack; DEPTH = (rt_sp0 - US) / 2.
 *   SS     the return stack: return addresses, the registers that words save, and the cells for
 *          which there is no register.
 *   $2-$19, IX, IY, IZ   scratch: a word may change them.
 *   $20-$29   a word keeps them: it saves those it uses. They hold the >R cells, the index and the
 *          limit of the DO loops of the word that runs, and constants that its loops use. Runtime routines do not change them.
 *   $30, $31   always 1 and 0, and SX, SY, SZ always 31, 30 and 0, as in Casio's ROMs: the second
 *          operands $31, $30 and $0 are a byte shorter through them. ($30, $31) is the cell 1.
 *   UA     as the caller had it: the program, its data and its stacks are in one bank.
 *
 * The code is made by the optimising generator's engine (src/gen/vgen.c): between calls, the
 * top items of the stack stay in $0 to $10, as constants, or as a condition in the flags, and
 * the operations work on them there (hd61700_prim.c). This file gives the engine the processor's
 * instructions (h_vops) and the IR ops that are the back end's own (h_ir): primitives, DO loops,
 * I, >R, R@ and R>. What every back end shares is in src/gen/.
 */
#include "../version.h"
#include "hd61700.h"

/* ---------------------------------------------------------------- the engine's operations */

/* PHUW and the shifts to the right name the high byte's register */
static void op_push(Gen *g, int r) { gen_ins(g, "PHUW    $%d", r + 1); }
static void op_pop(Gen *g, int r) { gen_ins(g, "PPUW    $%d", r); }
static void op_drop_mem(Gen *g) { gen_ins(g, "PPUW    $%d", T0); }
static void op_mov(Gen *g, int d, int s) { gen_ins(g, "LDW     $%d,$%d", d, s); }
static void op_ld_const(Gen *g, int r, Value v) { ld_const((H *)g, r, v); }

static void op_push_const(Gen *g, Value v, int f)
{
    if (!v.sym && cell_of(v.n) == 1) { op_push(g, ONE); return; }
    if (f < 0) f = T0;
    ld_const((H *)g, f, v);
    op_push(g, f);
}

static void op_jump(Gen *g, const char *cc, int L)
{
    if (cc) gen_ins(g, "JR      %s,%s__%d", cc, g->wl, L); else gen_ins(g, "JR      %s__%d", g->wl, L);
}

static void op_call(Gen *g, Word *w) { gen_ins(g, "CAL     %s", gen_word_label(g, w)); }

/* CALL ; EXIT is a jump, after the word's registers are restored */
static int tail_ok(Gen *g, Def *d, int i)
{
    (void)g;
    return i + 1 < d->code.n && d->code.a[i].op == I_CALL && d->code.a[i + 1].op == I_EXIT;
}

static void h_ir(Gen *gb, Def *d, int i);

/* IX is not known after a label (another path may join) or a call; at a loop start that only the
 * loop's test jumps to, it is what the test leaves */
static void op_start(Gen *gb, Def *d, int i)
{
    H *g = (H *)gb;
    IrOp op = d->code.a[i].op;
    if (i && d->code.a[i - 1].op == I_0BRANCH && gb->ll.late[d->code.a[i - 1].a]) {
        struct LateIx *l = &g->late[d->code.a[i - 1].a];
        if (l->state == 0 && g->ix_ok) { l->state = 1; l->ix = g->ix; g->again = 1; }
        else if (l->state == 1 && !(g->ix_ok && g->ix.sym == l->ix.sym && g->ix.n == l->ix.n)) { l->state = -1; g->again = 1; }
    }
    if (op == I_LABEL || op == I_CALL || op == I_BREAK) g->ix_ok = 0;
    if (op == I_LABEL && gb->ll.late[d->code.a[i].a] && g->late[d->code.a[i].a].state == 1) {
        g->ix_ok = 1;
        g->ix = g->late[d->code.a[i].a].ix;
    }
}

static const int h_order[] = { 0, 2, 4, 6, 8, 10 };
static const int h_more[] = { 4, 6 };

static const VOps h_vops = {
    TOS, 2, h_order, 6,
    op_push, op_pop, op_push_const, op_drop_mem, op_mov, NULL, op_ld_const, set_flag, inv_cc,
    v_test_zero, "Z", op_jump, op_call, tail_ok, h_ir, op_start, h_more, 2, 0, 2, 1,
};

/* ---------------------------------------------------------------- the word's cells */

static HCell *slot_cell(H *g, int k) { return &g->cells[k]; }
static HCell *idx_cell(H *g, int k) { return &g->cells[g->d->nslots + 2 * k]; }
static HCell *lim_cell(H *g, int k) { return &g->cells[g->d->nslots + 2 * k + 1]; }

/* register t = the address of a cell of the frame */
static void frame_addr(H *g, HCell *c, int t)
{
    ins(g, "GRE     SS,$%d", t);
    add_n(g, t, c->off);
}

/* the register that holds the cell; one of the frame goes into t */
static int hcell_get(H *g, HCell *c, int t)
{
    if (c->reg >= 0) return c->reg;
    if (c->known) { ld_const(g, t, c->k); return t; }
    frame_addr(g, c, t);
    ins(g, "LDW     $%d,($%d)", t, t);
    return t;
}

/* the items that are in the register of a cell move out of it, before it changes */
static void unalias(H *g, HCell *c)
{
    int i, f;
    if (c->reg < 0 || !refs(c->reg)) return;
    f = vg_get_free(&g->b, 0, 1);
    if (!refs(c->reg)) return;                              /* spilled */
    op_mov(&g->b, f, c->reg);
    for (i = 0; i < nvs; i++) if (vs[i].kind == IT_REG && vs[i].r == c->reg) vs[i].r = f;
}

/* the cell = register r (not T1) */
static void hcell_set(H *g, HCell *c, int r)
{
    if (c->reg >= 0) { if (c->reg != r) op_mov(&g->b, c->reg, r); return; }
    frame_addr(g, c, T1);
    ins(g, "STW     $%d,($%d)", r, T1);
}

/* the cell = the item */
static void hcell_put(H *g, HCell *c, Item *it)
{
    if (c->reg < 0 && c->known) return;
    if (c->reg >= 0 && it->kind == IT_CONST) ld_const(g, c->reg, it->v);
    else hcell_set(g, c, item_reg(g, it, T0));
}

/* I, R@, R>: the item is the cell's own register, or a copy from the frame */
static void hcell_push(H *g, HCell *c)
{
    int r = c->reg;
    vg_materialize(&g->b);
    if (nvs >= VS_MAX - 1) vg_spill_bottom(&g->b);
    if (r < 0) {
        r = vg_get_free(&g->b, 0, 0);
        hcell_get(g, c, r);
    }
    vpush_reg(r);
}

/* ---------------------------------------------------------------- IR ops */

/* DO / ?DO ( limit index -- ) */
static void ir_do(H *g, Ir *x)
{
    HCell *ci = idx_cell(g, x->a), *cl = lim_cell(g, x->a);
    int down = g->loops[x->a].down, never = 0, test = x->b != 0;
    Item *lim, *idx;
    vg_materialize(&g->b);
    vg_fill(&g->b, 2);
    unalias(g, ci);
    unalias(g, cl);
    vg_fill(&g->b, 2);
    lim = top(1); idx = top(0);
    if (lim->kind == IT_CONST && idx->kind == IT_CONST && lim->v.sym == idx->v.sym) {
        never = test && cell_of(lim->v.n) == cell_of(idx->v.n);
        test = 0;
        if (down) { lim->v = val_num(cell_of((long)lim->v.n - idx->v.n)); idx->v = val_num(0); }
    }
    if (never) {
        vdrop(); vdrop();
        vg_to_label(&g->b, x->c);
        op_jump(&g->b, NULL, x->c);
        g->b.dead = 1;
        return;
    }
    if (down) {                                             /* the count: limit - index */
        if (idx->kind == IT_CONST && !idx->v.sym && !cell_of(idx->v.n)) {
            int r = item_reg(g, lim, T0);
            hcell_set(g, ci, r);
            if (test) ins(g, "ANCW    $%d,$%d", r, r);
        } else {
            int r = item_reg(g, idx, T1), t = ci->reg >= 0 ? ci->reg : T0;
            if (lim->kind == IT_CONST) ld_const(g, t, lim->v); else op_mov(&g->b, t, lim->r);
            ins(g, "SBW     $%d,$%d", t, r);
            if (ci->reg < 0) {                              /* (the frame's address changes the flags) */
                hcell_set(g, ci, t);
                if (test) ins(g, "ANCW    $%d,$%d", t, t);
            }
        }
    } else {
        hcell_put(g, cl, lim);
        hcell_put(g, ci, idx);
        if (test) {
            int a = cl->reg >= 0 ? cl->reg : item_reg(g, lim, T0), b = ci->reg >= 0 ? ci->reg : item_reg(g, idx, T1);
            ins(g, "SBCW    $%d,$%d", b, a);
        }
    }
    vdrop(); vdrop();
    if (test) {
        g->b.flags_live++; vg_to_label(&g->b, x->c); g->b.flags_live--;
        op_jump(&g->b, "Z", x->c);
    }
}

/* LOOP */
static void ir_loop(H *g, Ir *x)
{
    HCell *ci = idx_cell(g, x->a);
    int r;
    vg_to_label(&g->b, x->b);
    r = hcell_get(g, ci, T0);
    ins(g, "%s     $%d,$%d", g->loops[x->a].down ? "SBW" : "ADW", r, ONE);
    if (g->loops[x->a].step == 2) ins(g, "ADW     $%d,$%d", r, ONE);
    if (ci->reg < 0) {
        hcell_set(g, ci, r);
        if (g->loops[x->a].down) ins(g, "ANCW    $%d,$%d", r, r);
    }
    if (!g->loops[x->a].down) ins(g, "SBCW    $%d,$%d", r, hcell_get(g, lim_cell(g, x->a), T1));
    op_jump(&g->b, "NZ", x->b);
}

/* +LOOP: the loop ends when the index crosses the boundary between limit-1 and limit: when
   index - limit + step carries out of 16 bits for a step that goes up, and does not for one that
   goes down */
static void ir_ploop(H *g, Ir *x)
{
    HCell *ci = idx_cell(g, x->a);
    Item *st;
    int r, s, k = 0;
    const char *again = "Z";
    vg_materialize(&g->b);
    vg_fill(&g->b, 1);
    unalias(g, ci);
    st = top(0);
    if (st->kind == IT_CONST && !st->v.sym) k = (int)cell_of(st->v.n) < 0 ? -1 : 1;
    r = hcell_get(g, ci, T0);
    if (ci->reg >= 0) op_mov(&g->b, T0, r);
    s = hcell_get(g, lim_cell(g, x->a), T1);
    ins(g, "SBW     $%d,$%d", T0, s);                       /* index - limit */
    s = item_reg(g, st, T1);
    if (ci->reg >= 0) ins(g, "ADW     $%d,$%d", ci->reg, s);
    else {
        r = vg_get_free(&g->b, s < T0 ? BIT(s) : 0, 1);
        st = top(0);
        s = item_reg(g, st, T1);
        hcell_get(g, ci, r);
        ins(g, "ADW     $%d,$%d", r, s);
        hcell_set(g, ci, r);                                 /* (changes T1) */
        s = item_reg(g, st, T1);
    }
    ins(g, "ADW     $%d,$%d", T0, s);
    if (k) again = k > 0 ? "NC" : "C";
    else {
        ins(g, "GFL     $%d", T0);                          /* bit 6: the carry */
        ins(g, "BIU     $%d", T0);
        ins(g, "XR      $%d,$%d", T0, s + 1);
        ins(g, "ANC     $%d,&H80", T0);
    }
    vdrop();
    g->b.flags_live++; vg_to_label(&g->b, x->b); g->b.flags_live--;
    op_jump(&g->b, again, x->b);
}

static void h_ir(Gen *gb, Def *d, int i)
{
    H *g = (H *)gb;
    Ir *x = &d->code.a[i];
    switch (x->op) {
    case I_PRIM: gen_prim(g, d, i); break;
    case I_DO: ir_do(g, x); break;
    case I_LOOP: ir_loop(g, x); break;
    case I_PLOOP: ir_ploop(g, x); break;
    case I_LOOPI: hcell_push(g, idx_cell(g, x->a)); break;
    case I_RPUSH: {
        HCell *c = slot_cell(g, x->a);
        vg_materialize(gb);
        vg_fill(gb, 1);
        if (top(0)->kind == IT_REG && top(0)->r == c->reg) { vdrop(); break; }  /* R> >R */
        unalias(g, c);                              /* with the new value still an item, so that its register is not taken */
        vg_fill(gb, 1);
        hcell_put(g, c, top(0));
        vdrop();
        break;
    }
    case I_RPOP: case I_RFETCH: hcell_push(g, slot_cell(g, x->a)); break;
    default:
        diag_error(x->loc, "internal: IR op %s in compiled code", ir_opname(x->op));
        break;
    }
}

/* ---------------------------------------------------------------- words */

/* Any loop may run on an address: its index is a cell like the others. With --size (ctx), one with
 * a constant limit: the others would need more code before DO. */
static int address_ok(Def *d, int i, void *ctx)
{
    return !*(int *)ctx || (i >= 2 && d->code.a[i - 1].op == I_LIT && d->code.a[i - 2].op == I_LIT);
}

/* the uses of the word's cells: 8 times as many a loop deeper */
static void weigh_cells(H *g)
{
    Def *d = g->d;
    long w = 1;
    int i;
    for (i = 0; i < d->nloops; i++) g->loops[i].down = 0;
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        switch (x->op) {
        case I_RPUSH: case I_RPOP: case I_RFETCH: slot_cell(g, x->a)->weight += w; break;
        case I_DO: {
            int e = loop_end(d, i);
            g->loops[x->a].down = e >= 0 && d->code.a[e].op == I_LOOP && !loop_uses_i(d, i);
            idx_cell(g, x->a)->weight += w;
            if (!g->loops[x->a].down) {
                HCell *l = lim_cell(g, x->a);
                l->weight += w;
                if (i >= 2 && d->code.a[i - 1].op == I_LIT && d->code.a[i - 2].op == I_LIT) { l->known = 1; l->k = d->code.a[i - 2].v; }
            }
            if (w < 100000) w *= 8;
            break;
        }
        case I_LOOPI: idx_cell(g, x->a)->weight += w; break;
        case I_LOOP: case I_PLOOP:
            idx_cell(g, x->a)->weight += 2 * w;
            if (!g->loops[x->a].down) lim_cell(g, x->a)->weight += w;
            if (w > 1) w /= 8;
            break;
        default: break;
        }
    }
}

static void in_use(HCell *c, int i) { if (c->from < 0 || i < c->from) c->from = i; if (i > c->to) c->to = i; }

/* The ops between which each cell is in use: from the first that names it to the last, and to the
 * end of a loop that it comes into or goes out of */
static void cell_ranges(H *g)
{
    Def *d = g->d;
    int n = d->nslots + 2 * d->nloops, i, k, again;
    int *pos = xcalloc((size_t)d->nlabels + 1, sizeof(int));
    for (k = 0; k < n; k++) g->cells[k].from = g->cells[k].to = -1;
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        switch (x->op) {
        case I_LABEL: pos[x->a] = i; break;
        case I_RPUSH: case I_RPOP: case I_RFETCH: in_use(slot_cell(g, x->a), i); break;
        case I_DO: case I_LOOP: case I_PLOOP: case I_LOOPI: in_use(idx_cell(g, x->a), i); in_use(lim_cell(g, x->a), i); break;
        default: break;
        }
    }
    do {
        for (again = 0, i = 0; i < d->code.n; i++) {
            Ir *x = &d->code.a[i];
            int p = x->op == I_BRANCH || x->op == I_0BRANCH ? pos[x->a] : x->op == I_LOOP || x->op == I_PLOOP ? pos[x->b] : i;
            if (p >= i) continue;                           /* a loop: the ops p to i */
            for (k = 0; k < n; k++) {
                HCell *c = &g->cells[k];
                if (c->from < 0 || c->from > i || c->to < p) continue;
                if (c->from < p && c->to < i) { c->to = i; again = 1; }
                if (c->from > p && c->to > i) { c->from = p; again = 1; }
            }
        }
    } while (again);
    free(pos);
}

/* is register r free where the cell is in use? */
static int free_for(H *g, HCell *c, int r)
{
    int n = g->d->nslots + 2 * g->d->nloops, i;
    for (i = 0; i < n; i++) {
        HCell *o = &g->cells[i];
        if (o->reg == r && o->from <= c->to && c->from <= o->to) return 0;
    }
    return 1;
}

/* A place for each cell: a register for the most used, the first of them in $16 and $18 when the
 * word calls nothing (leaf), then in $20 and up; the rest in the frame. Cells that are never in
 * use at the same time share a register. */
static void place_cells(H *g, int leaf)
{
    int n = g->d->nslots + 2 * g->d->nloops, i, k, r;
    g->saved = g->frame = 0;
    for (i = 0; i < n; i++) { g->cells[i].reg = -1; g->cells[i].off = -1; }
    for (;;) {
        for (k = -1, i = 0; i < n; i++) {
            HCell *c = &g->cells[i];
            if (c->weight && c->reg < 0 && c->off < 0 && (k < 0 || c->weight > g->cells[k].weight)) k = i;
        }
        if (k < 0) return;
        for (r = leaf ? LEAF0 : SAVED0; r < SAVED0 + 2 * NSAVED && !free_for(g, &g->cells[k], r); r += 2) ;
        if (r < SAVED0 + 2 * NSAVED) {
            g->cells[k].reg = r;
            if (r >= SAVED0 && (r - SAVED0) / 2 + 1 > g->saved) g->saved = (r - SAVED0) / 2 + 1;
        } else if (g->cells[k].known) g->cells[k].weight = 0;
        else { g->cells[k].off = g->frame; g->frame += 2; }
    }
}

/* SS += n */
static void move_ss(H *g, int n)
{
    ins(g, "GRE     SS,$%d", T0);
    add_n(g, T0, n);
    ins(g, "PRE     SS,$%d", T0);
}

static void prologue(H *g)
{
    int n = g->saved, top = SAVED0 + 2 * n - 1;
    if (n == 1) ins(g, "PHSW    $%d", top);
    else if (n > 1 && n <= 4) ins(g, "PHSM    $%d,%d", top, 2 * n);
    else if (n) { ins(g, "PHSM    $%d,8", top); ins(g, "PHSW    $%d", top - 8); }
    if (g->frame) move_ss(g, -g->frame);
}

/* the registers back; the stack's are left alone */
static void restore(H *g)
{
    int n = g->saved;
    if (g->frame) move_ss(g, g->frame);
    if (n == 1) ins(g, "PPSW    $%d", SAVED0);
    else if (n > 1 && n <= 4) ins(g, "PPSM    $%d,%d", SAVED0, 2 * n);
    else if (n) { ins(g, "PPSW    $%d", SAVED0); ins(g, "PPSM    $%d,8", SAVED0 + 2); }
}

/* The body with its EXIT and tail-call markers expanded */
static void expand_body(H *g, const char *body, Buf *out)
{
    const char *p = body;
    Buf *saved = g->b.out;
    g->b.out = out;
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p), k = strlen(MARK_TAIL);
        if (!strncmp(p, MARK_EXIT, strlen(MARK_EXIT))) { restore(g); ins(g, "RTN"); }
        else if (!strncmp(p, MARK_TAIL, k)) { restore(g); ins(g, "JP      %.*s", (int)(n - k), p + k); }
        else buf_printf(out, "%.*s\n", (int)n, p);
        p = e ? e + 1 : p + n;
    }
    g->b.out = saved;
}

/* the word's body; leaf: as a word that calls nothing */
static void gen_body(H *g, int leaf, Buf *body)
{
    place_cells(g, leaf);
    g->late = xcalloc((size_t)g->d->nlabels + 1, sizeof *g->late);
    do {
        buf_free(body);
        memset(body, 0, sizeof *body);
        g->again = 0;
        g->b.klab = 0;
        g->b.last_file = NULL;
        g->b.reserved = 0;
        g->ix_ok = 0;
        vg_body(&g->b, g->d, body);
    } while (g->again);
    free(g->late);
    g->late = NULL;
}

static void gen_word(H *g, Word *w)
{
    Def *d = w->def;
    Buf body = { 0 }, full = { 0 }, load = { 0 };
    Lines ls = { 0 };
    int i, *step;
    g->b.w = w;
    g->d = d;
    g->b.wl = gen_word_label(&g->b, w);
    step = ptr_loops(d, g->b.p->opt_size, address_ok, &g->b.p->opt_size);
    g->cells = xcalloc((size_t)(d->nslots + 2 * d->nloops) + 1, sizeof(HCell));
    g->loops = xcalloc((size_t)d->nloops + 1, sizeof(HLoop));
    for (i = 0; i < d->nloops; i++) g->loops[i].step = step[i];
    free(step);
    weigh_cells(g);
    cell_ranges(g);
    gen_body(g, 1, &body);
    if (d->nslots + d->nloops && body.s && (strstr(body.s, "CAL ") || strstr(body.s, MARK_CODE))) {
        buf_free(&body);                                    /* it calls: its cells in saved registers */
        memset(&body, 0, sizeof body);
        gen_body(g, 0, &body);
    }
    if (body.s && !g->frame) {                              /* what the cells leave of the saved registers */
        lines_split(body.s, &ls);
        i = keep_constants(g, &ls, g->saved, &load);
        if (i) {
            g->saved += i;
            buf_free(&body);
            memset(&body, 0, sizeof body);
            for (i = 0; i < ls.n; i++) if (ls.a[i][0]) buf_printf(&body, "%s\n", ls.a[i]);
        }
        lines_free(&ls);
        memset(&ls, 0, sizeof ls);
    }
    g->b.out = &full;
    buf_printf(&full, "\n; ---- %s", w->name);
    if (w->loc.file) buf_printf(&full, "   (%s:%d)", gen_base_name(w->loc.file), w->loc.line);
    buf_puts(&full, "\n");
    gen_lab(&g->b, "%s", g->b.wl);
    prologue(g);
    if (load.s) buf_puts(&full, load.s);
    expand_body(g, body.s ? body.s : "", &full);
    lines_split(full.s, &ls);
    peephole(&ls);
    for (i = 0; i < ls.n; i++)
        if (ls.a[i][0]) { buf_puts(&g->b.o, ls.a[i]); buf_putc(&g->b.o, '\n'); }
    lines_free(&ls);
    buf_free(&body);
    buf_free(&full);
    buf_free(&load);
    free(g->cells);
    free(g->loops);
    g->cells = NULL;
    g->loops = NULL;
    g->b.out = &g->b.o;
}

/* ---------------------------------------------------------------- program */

static const char *line_end(const char *p) { const char *q = strchr(p, '\n'); return q ? q + 1 : p + strlen(p); }

/* The last statement of [s, e) goes nowhere else than on: it is not RTN, RTNI, JP or JR without a
 * condition, nor an operation with a jump (its last operand is JR and a label); data has no code
 * after it. */
static int falls_through(const char *s, const char *e)
{
    char last[256] = "", mn[8] = "";
    const char *p = s, *q;
    size_t n = 0;
    while (p < e) {
        const char *le = line_end(p);
        size_t m = 0;
        if (le > e) le = e;
        q = p;
        if (*q != ' ' && *q != '\t' && *q != ';') {         /* past a label */
            const char *c = q;
            while (c < le && *c != ':' && *c != ';' && *c != '\n') c++;
            if (c < le && *c == ':') q = c + 1;
        }
        while (q < le && (*q == ' ' || *q == '\t')) q++;
        while (q + m < le && q[m] != ';' && q[m] != '\n' && m < sizeof last - 1) m++;
        while (m && q[m - 1] == ' ') m--;
        if (m) { memcpy(last, q, m); last[m] = 0; }
        p = le;
    }
    while (last[n] && last[n] != ' ' && n < sizeof mn - 1) { mn[n] = last[n]; n++; }
    mn[n] = 0;
    if (!strcmp(mn, "DB") || !strcmp(mn, "DW") || !strcmp(mn, "DS") || !strcmp(mn, "RTNI")) return 0;
    if (!strcmp(mn, "RTN")) return last[n] != 0;
    if (!strcmp(mn, "JP") || !strcmp(mn, "JR")) return strchr(last, ',') != NULL;
    return strstr(last, ",JR ") == NULL;
}

static const char *const h_builtin[] = { "rt_exit", "rt_ss0", "rt_sp0", NULL };
static const AsmSyntax h_syntax = { "DB", "DW", "DB", h_builtin, falls_through, NULL, 0, NULL, NULL };

static int h_generate(Program *p, Analysis *an, Buf *out)
{
    H g;
    int i;
    const char *const *l;
    Buf head = { 0 };
    memset(&g, 0, sizeof g);
    g.b.p = p;
    g.b.an = an;
    g.b.syn = &h_syntax;
    g.b.vops = &h_vops;
    g.b.out = &g.b.o;
    for (i = 0; i < an->code.n; i++) gen_word(&g, an->code.a[i]);
    buf_puts(&g.b.o, "\n; ======== data ========\n");
    gen_data(&g.b);
    gen_strings(&g.b);
    gen_runtime(&g.b);

    buf_puts(&head, "; Generated by pkforth " PKFORTH_VERSION ". HD61's syntax: pkforth -o file.bin assembles it.\n");
    buf_printf(&head, "; HD61700: 16-bit cells. Data stack: TOS in $0, the rest at US. Return stack: SS. Entry word: %s\n", p->entry->name);
    buf_printf(&head, "; Target: %s\n\n", p->plat->desc);
    buf_printf(&head, "        ORG     &H%04X\n", p->org);
    buf_puts(&head, "forth_org:\n");
    if (p->plat->head) for (l = p->plat->head; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "\n; ======== start: set up the stacks, run the entry word, return ========\n");
    buf_puts(&head, "forth_start:\n");
    buf_puts(&head, "        GRE     SS,$0                   ; the caller's stack\n");
    buf_puts(&head, "        PRE     IX,rt_ss0\n");
    buf_puts(&head, "        STW     $0,(IX+$31)\n");
    for (l = p->plat->start; *l; l++) buf_printf(&head, "%s\n", *l);
    if (gen_names(&g.b, "rt_sp0")) buf_puts(&head, "        GRE     US,$0                   ; the empty data stack\n"
                                                    "        PRE     IX,rt_sp0\n"
                                                    "        STW     $0,(IX+$31)\n");
    buf_puts(&head, "        XRW     $0,$0                   ; the cell under it, in $0\n");
    buf_printf(&head, "        CAL     %s\n", gen_word_label(&g.b, p->entry));
    buf_puts(&head, "rt_exit:\n");
    for (l = p->plat->exit; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        PRE     IX,rt_ss0\n        LDW     $0,(IX+$31)\n        PRE     SS,$0\n");
    buf_printf(&head, "%s\n", p->plat->ret ? p->plat->ret : "        RTN");
    buf_puts(&head, "rt_ss0: DW      0\n");
    if (gen_names(&g.b, "rt_sp0")) buf_puts(&head, "rt_sp0: DW      0\n");

    buf_puts(out, head.s);
    buf_puts(out, g.b.o.s ? g.b.o.s : "");
    buf_puts(out, "\nforth_end:\n");
    buf_free(&head);
    return g_errors ? 1 : 0;
}

const Target target_hd61700 = { "hd61700", h_generate };
