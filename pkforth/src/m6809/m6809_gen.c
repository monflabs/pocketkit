/* m6809_gen.c - Motorola 6809 code generation. 16-bit cells, high byte first. The assembly is in
 * Motorola's syntax, which lwasm takes, and pkforth's own assembler (src/asm/m6809asm.c). The
 * rest of the back end:
 *   m6809_prim.c   the generic code of each primitive, for the canonical stack
 *   m6809_opt.c    the specialised code of the primitives, on the virtual stack
 *   m6809_peep.c   the peephole passes
 *   m6809.h        what they share (N, the generator's state)
 *
 * Runtime model (the conventions of rt/6809/):
 *   D      the top of the data stack (TOS)
 *   U      the rest of the data stack: ,u is the second item, 2,u the third...; the stack grows
 *          down. rt_sp0 holds U of the empty stack; DEPTH = (rt_sp0 - U) / 2.
 *   S      the return stack: return addresses, and a frame for each word that has >R cells or DO
 *          loops, at fixed offsets from S inside the word.
 *   DP     0: the scratch cells zw and z1 to z15 are in the direct page, at the platform's
 *          zero_page. The code uses zw within an operation, the runtime routines all of them.
 *   X, Y   scratch: the code keeps nothing in them across a call of a word. A runtime routine
 *          may change X; rt_emit changes no register, and those that m6809_opt.c calls keep Y.
 *          Y holds the index, the count or the address of an innermost loop whose body calls no
 *          word, or a >R value that only code without calls uses.
 *
 * A DEFER is "jmp action", in the data space: a word calls it as another word.
 *
 * The code is made by the optimising generator's engine (src/gen/vgen.c): between calls, the
 * top items of the stack stay in D, X and Y, as constants, or as a condition in the flags, and
 * the operations work on them there (m6809_opt.c). This file gives the engine the processor's
 * instructions (m6809_vops) and the IR ops that are the back end's own (m6809_ir): primitives,
 * DO loops, I, >R, R@ and R>. What every back end shares is in src/gen/.
 */
#include "../version.h"
#include "m6809.h"

/* ---------------------------------------------------------------- the engine's operations */

/* the moves of a cell to or from the data stack are lines that m6809_peep.c expands; "f": the
 * flags hold a condition */
static const char *live(Gen *g) { return g->flags_live ? "f" : ""; }

static void op_push(Gen *g, int r) { gen_ins(g, "%%push%s %s", live(g), rn(r)); }
static void op_pop(Gen *g, int r) { gen_ins(g, "%%pop%s %s", live(g), rn(r)); }
static void op_drop_mem(Gen *g) { gen_ins(g, "%%drop%s", live(g)); }

/* A load changes the flags: while they are live, they are kept on the return stack (the
 * peephole pass takes that away when only the carry is read, which a load leaves alone). */
static void op_ld_const(Gen *g, int r, Value v)
{
    if (g->flags_live) gen_ins(g, "pshs    cc");
    if (r == D && !v.sym && !cell_of(v.n) && g->p->opt_size && !g->flags_live) { gen_ins(g, "clra"); gen_ins(g, "clrb"); }
    else gen_ins(g, "ld%s     #%s", rn(r), gen_val_expr(g, v));
    if (g->flags_live) gen_ins(g, "puls    cc");
}

static void op_push_const(Gen *g, Value v, int f)
{
    if (f >= 0) { op_ld_const(g, f, v); op_push(g, f); return; }
    gen_ins(g, g->flags_live ? "pshs    cc,d" : "pshs    d");
    gen_ins(g, "ldd     #%s", gen_val_expr(g, v));
    op_push(g, D);
    gen_ins(g, g->flags_live ? "puls    cc,d" : "puls    d");
}

/* (LEA changes Z) */
static void op_mov(Gen *g, int d, int s)
{
    if (d != D && s != D && !g->flags_live) gen_ins(g, "lea%s    ,%s", rn(d), rn(s));
    else gen_ins(g, "tfr     %s,%s", rn(s), rn(d));
}

/* (not into a register that holds nothing: TFR is faster) */
static int op_xchg(Gen *g, int a, int b)
{
    if (!refs(a) || !refs(b)) return 0;
    gen_ins(g, "exg     %s,%s", rn(a), rn(b));
    return 1;
}

static void op_jump(Gen *g, const char *cc, int L) { gen_ins(g, "b%-6s %s__%d", cc ? cc : "ra", g->wl, L); }
static void op_call(Gen *g, Word *w) { gen_ins(g, "bsr     %s", gen_word_label(g, w)); }

/* CALL ; EXIT is a jump when the word has no frame to free */
static int tail_ok(Gen *g, Def *d, int i)
{
    return !((N *)g)->frame && i + 1 < d->code.n && d->code.a[i].op == I_CALL && d->code.a[i + 1].op == I_EXIT;
}

static void m6809_ir(Gen *gb, Def *d, int i);

/* past the last use of a >R value, Y is free */
static void op_start(Gen *gb, Def *d, int i)
{
    N *g = (N *)gb;
    (void)d;
    if (g->rheld && i >= g->rend[g->rheld - 1]) { g->rheld = 0; gb->reserved &= ~BIT(Y); }
}

static const int m6809_order[] = { D, X, Y };
static const int m6809_more[] = { Y };      /* a loop start's third item, unless Y is a loop's */

static const VOps m6809_vops = {
    TOS, X, m6809_order, 3,
    op_push, op_pop, op_push_const, op_drop_mem, op_mov, op_xchg, op_ld_const, set_flag, inv_cc,
    v_test_zero, "eq", op_jump, op_call, tail_ok, m6809_ir, op_start, m6809_more, 1, 0, 1, 1, 1,
};

/* ---------------------------------------------------------------- IR ops */

static void prologue(N *g) { if (g->frame) ins(g, "leas    -%d,s", g->frame); }

static void epilogue(N *g)
{
    if (g->frame == 2) { ins(g, "puls    x,pc"); return; }
    if (g->frame) ins(g, "leas    %d,s", g->frame);
    ins(g, "rts");
}

static void jump(N *g, const char *cc, int L) { op_jump(&g->b, cc, L); }

/* Flag c OR / AND before an IF, with c a condition in the flags and the flag (-1 or 0) in a
 * register or in memory: no cell is made. The code branches over the test of the flag when c
 * decides alone, with Z as the result has it: 0 after OR, 1 after AND. */
static int flags_combined(N *g, Def *d, int i)
{
    int or = d->code.a[i].a == P_OR, r, kd;
    const char *take;
    if (d->code.a[i].a != P_OR && d->code.a[i].a != P_AND) return 0;
    if (!nvs || top(0)->kind != IT_COND || (nvs > 1 && top(1)->kind != IT_REG) || !below_is_flag(d, i)) return 0;
    if (i + 1 >= d->code.n || d->code.a[i + 1].op != I_0BRANCH) return 0;
    take = or ? top(0)->cc : inv_cc(top(0)->cc);
    r = nvs > 1 ? top(1)->r : -1;
    vdrop();
    if (r >= 0) vdrop(); else ins(g, "leau    2,u");            /* (LEAU keeps the flags) */
    kd = newk(g);
    if (or ? strstr("ne lt gt lo hi mi", take) != NULL : !strcmp(take, "eq")) jk(g, take, kd);  /* Z is right */
    else {
        int k = newk(g);
        jk(g, inv_cc(take), k);
        ins(g, or ? "andcc   #$FB" : "orcc    #$04");
        jk(g, NULL, kd);
        klabel(g, k);
    }
    if (r < 0) ins(g, "tst     -1,u");
    else if (r == D) ins(g, "tstb");
    else ins(g, "lea%s    ,%s", rn(r), rn(r));
    klabel(g, kd);
    vpush_cond("ne");
    return 1;
}

/* The generic code of a primitive, on the canonical stack. A runtime routine it calls may change
 * Y (rt_emit does not): what is held in it is saved around it. */
static void ir_prim(N *g, Def *d, int i)
{
    Ir *x = &d->code.a[i];
    Buf snip = { 0 };
    Buf *out = g->b.out;
    int save;
    if (flags_combined(g, d, i) || v_prim(g, d, i)) return;
    flush(g);
    g->b.out = &snip;
    gen_prim(g, (Prim)x->a, x->loc);
    g->b.out = out;
    save = g->b.reserved && snip.s && strstr(snip.s, "bsr") && !strstr(snip.s, "bsr     rt_emit");
    if (save) ins(g, "pshs    y");
    if (snip.s) buf_puts(out, snip.s);
    if (save) ins(g, "puls    y");
    buf_free(&snip);
    nvs = 0;
    vpush_reg(TOS);
}

/* The item on top into Y, to stay there: the other items in Y move to another register. 0 if no
 * register is free. Y is reserved then, and the item dropped; with test, the flags tell whether
 * it is zero. */
static int take_y(N *g, int test)
{
    int r, i;
    Item *t = top(0);
    if (refs(Y) && !(t->kind == IT_REG && t->r == Y && refs(Y) == 1)) {
        r = get_free(g, BIT(Y), 2);
        if (r < 0) return 0;
        if (refs(Y)) op_mov(&g->b, r, Y);
        for (i = 0; i < nvs; i++) if (vs[i].kind == IT_REG && vs[i].r == Y) vs[i].r = r;
        t = top(0);
    }
    if (t->kind == IT_CONST) op_ld_const(&g->b, Y, t->v);
    else if (t->r == D) { if (test) ins(g, "subd    #0"); op_mov(&g->b, Y, D); }
    else if (t->r != Y || test) ins(g, "leay    ,%s", rn(t->r));
    vdrop();
    g->b.reserved |= BIT(Y);
    return 1;
}

/* the ?DO at x does not run its loop when the flags say "equal" */
static void skip_loop(N *g, Ir *x)
{
    g->b.flags_live++; to_label(g, x->c); g->b.flags_live--;
    jump(g, "eq", x->c);
}

/* DO / ?DO of a loop that counts down: the count, limit - index, in Y, in a byte of the frame, or
 * in two that LOOP decrements one at a time, the low one first: the high one is then 1 more,
 * unless the low one is 0 */
static void do_count(N *g, Ir *x)
{
    NLoop *li = &g->loops[x->a];
    int test = x->b && !(top(0)->kind == IT_CONST && top(1)->kind == IT_CONST), k;
    const char *m;
    if (!v_minus(g)) { flush(g); gen_prim(g, P_MINUS, x->loc); nvs = 0; vpush_reg(TOS); }
    if (li->reg && take_y(g, test)) { if (test) skip_loop(g, x); return; }
    li->reg = 0;
    m = frame_cell(g, idx_off(g, x->a));
    if (is_num(top(0))) {
        int n = (int)ucell_of(num(top(0)));
        li->byte = n >= 1 && n <= 256;
        top(0)->v = val_num(li->byte ? cell_of((long)n << 8) : cell_of(n + (n & 255 ? 256 : 0)));
        v_store_cell(g, m);
    } else {
        if (!own(g, 0, D)) { flush(g); }
        k = newk(g);
        ins(g, "tstb"); jk(g, "eq", k); ins(g, "inca"); klabel(g, k);
        ins(g, "std     %s", m);
        vdrop();
    }
    if (test) skip_loop(g, x);
}

/* DO / ?DO ( limit index -- ): the index into Y (loops[].reg) or its cell; a constant limit
 * stays in the code, where LOOP compares with it */
static void ir_do(N *g, Ir *x)
{
    NLoop *li = &g->loops[x->a];
    Item *lim, *idx;
    const char *m;
    int r;
    materialize(g);
    fill(g, 2);                                 /* (at most Y is reserved: D and X are left) */
    lim = top(1); idx = top(0);
    if (x->b && lim->kind == IT_CONST && idx->kind == IT_CONST && lim->v.sym == idx->v.sym && lim->v.n == idx->v.n) {
        li->reg = 0;
        vdrop(); vdrop();                       /* ?DO that never runs */
        to_label(g, x->c);
        jump(g, NULL, x->c);
        g->b.dead = 1;
        return;
    }
    li->lim_const = lim->kind == IT_CONST;
    li->lim = lim->v;
    if (li->down) { do_count(g, x); return; }
    if (li->lim_const) {
        Item t = *lim;                          /* the index and its limit: the test before the loop */
        r = idx->kind == IT_REG ? idx->r : -1;
        if (li->reg) {
            if (!take_y(g, 0)) li->reg = 0; else r = Y;
        }
        if (!li->reg) v_store_cell(g, frame_cell(g, idx_off(g, x->a)));
        vdrop();
        if (!x->b || r < 0) return;
        ins(g, "cmp%s    #%s", rn(r), val_expr(g, t.v));
        skip_loop(g, x);
        return;
    }
    /* the limit's register into its cell first, then the index */
    m = frame_cell(g, lim_off(g, x->a));
    ins(g, "st%s     %s", rn(lim->r), m);
    if (li->reg && take_y(g, 0)) {
        vdrop();
        if (!x->b) return;
        ins(g, "cmpy    %s", frame_cell(g, lim_off(g, x->a)));
        skip_loop(g, x);
        return;
    }
    li->reg = 0;
    if (idx->kind == IT_CONST) {
        Value v = idx->v;
        r = top(1)->r;
        v_store_cell(g, frame_cell(g, idx_off(g, x->a)));
        vdrop();
        if (!x->b) return;
        if (!v.sym && !cell_of(v.n)) ins(g, "ld%s     %s", rn(r), frame_cell(g, lim_off(g, x->a)));
        else ins(g, "cmp%s    #%s", rn(r), val_expr(g, v));
    } else {
        r = idx->r;
        v_store_cell(g, frame_cell(g, idx_off(g, x->a)));
        vdrop();
        if (!x->b) return;
        ins(g, "cmp%s    %s", rn(r), frame_cell(g, lim_off(g, x->a)));
    }
    skip_loop(g, x);
}

static void ir_loop(N *g, Ir *x)
{
    NLoop *li = &g->loops[x->a];
    int off = idx_off(g, x->a), r, step = li->step ? li->step : 1, save = 0;
    to_label(g, x->b);
    if (li->down) {
        if (li->reg) { ins(g, "leay    -1,y"); g->b.reserved &= ~BIT(Y); }
        else {
            if (!li->byte) { ins(g, "dec     %s", frame_cell(g, off + 1)); jump(g, "ne", x->b); }
            ins(g, "dec     %s", frame_cell(g, off));
        }
        jump(g, "ne", x->b);
        return;
    }
    if (li->reg) {
        ins(g, "leay    %d,y", step);
        if (li->lim_const) ins(g, "cmpy    #%s", val_expr(g, li->lim));
        else ins(g, "cmpy    %s", frame_cell(g, lim_off(g, x->a)));
        jump(g, "ne", x->b);
        g->b.reserved &= ~BIT(Y);
        return;
    }
    r = vg_free_reg(&g->b, BIT(D));
    if (r < 0) { r = X; g->pushed = save = 2; ins(g, "pshs    x"); }
    ins(g, "ld%s     %s", rn(r), frame_cell(g, off + save));
    ins(g, "lea%s    %d,%s", rn(r), step, rn(r));
    ins(g, "st%s     %s", rn(r), frame_cell(g, off + save));
    if (li->lim_const) ins(g, "cmp%s    #%s", rn(r), val_expr(g, li->lim));
    else ins(g, "cmp%s    %s", rn(r), frame_cell(g, lim_off(g, x->a) + save));
    if (save) { ins(g, "puls    x"); g->pushed = 0; }
    jump(g, "ne", x->b);
}

/* +LOOP: the loop ends when the index crosses the boundary between limit-1 and limit. By a
 * constant step c, with a constant limit: when index - limit, after a step up, or before a step
 * down, is less than |c| (unsigned). Else, with v = (index - limit) + 8000h after the step: when
 * v - step overflows. */
static void ir_ploop(N *g, Ir *x)
{
    NLoop *li = &g->loops[x->a];
    const char *m = li->reg ? NULL : frame_cell(g, idx_off(g, x->a));
    int c = nvs && is_num(top(0)) ? num(top(0)) : 0;
    if (c && c != -32768 && li->lim_const && !li->lim.sym) {
        int a = c < 0 ? -c : c, off = cell_of((c < 0 ? a : 0) - (long)li->lim.n);
        vdrop();
        to_label(g, x->b);                      /* (the TOS in D, the rest in memory: X is free) */
        if (li->reg) ins(g, "leay    %d,y", c);
        else { ins(g, "ldx     %s", m); ins(g, "leax    %d,x", c); ins(g, "stx     %s", m); }
        if (off || li->reg) ins(g, "leax    %d,%s", off, li->reg ? "y" : "x");
        ins(g, "cmpx    #%d", a);
        jump(g, "hs", x->b);
        if (li->reg) g->b.reserved &= ~BIT(Y);
        return;
    }
    flush(g);                                   /* the step in D; the label's layout is 1 (force1) */
    ins(g, "std     zw");
    if (li->reg) { ins(g, "leay    d,y"); ins(g, "tfr     y,d"); }
    else { ins(g, "addd    %s", m); ins(g, "std     %s", m); }
    if (li->lim_const) {
        Value v = li->lim;
        v.n = cell_of((long)v.n - 32768);
        ins(g, "subd    #%s", val_expr(g, v));
    } else { ins(g, "subd    %s", frame_cell(g, lim_off(g, x->a))); ins(g, "eora    #$80"); }
    ins(g, "subd    zw");
    ins(g, "%%popf d");
    jump(g, "vc", x->b);
    if (li->reg) g->b.reserved &= ~BIT(Y);
}

/* I, R@, R>: a frame cell */
static void cell_load(N *g, Def *d, int i, int off)
{
    materialize(g);
    while (nvs >= VS_MAX - 1) vg_spill_bottom(&g->b);
    if (i + 1 < d->code.n && d->code.a[i + 1].op == I_CALL) while (nvs) vg_spill_bottom(&g->b);     /* as the call needs it: D is free */
    g->b.skip_ops = v_fetch_cell(g, d, i, off);
}

/* the same, when it is in Y */
static void y_load(N *g, Def *d, int i)
{
    materialize(g);
    while (nvs >= VS_MAX - 1) vg_spill_bottom(&g->b);
    v_loop_index(g, d, i);
}

static void m6809_ir(Gen *gb, Def *d, int i)
{
    N *g = (N *)gb;
    Ir *x = &d->code.a[i];
    switch (x->op) {
    case I_PRIM: ir_prim(g, d, i); break;
    case I_DO: ir_do(g, x); break;
    case I_LOOP: ir_loop(g, x); break;
    case I_PLOOP: ir_ploop(g, x); break;
    case I_LOOPI: if (g->loops[x->a].reg) y_load(g, d, i); else cell_load(g, d, i, idx_off(g, x->a)); break;
    case I_RPUSH:
        materialize(g);
        if (!fill(g, 1)) flush(g);
        if (g->rend[i] && take_y(g, 0)) { g->rheld = i + 1; break; }
        v_store_cell(g, frame_cell(g, slot_off(g, x->a)));
        break;
    case I_RPOP: case I_RFETCH:
        if (g->rheld && d->code.a[g->rheld - 1].a == x->a) y_load(g, d, i); else cell_load(g, d, i, slot_off(g, x->a));
        break;
    default:
        diag_error(x->loc, "internal: IR op %s in compiled code", ir_opname(x->op));
        break;
    }
}

/* ---------------------------------------------------------------- words */

/* The body with its EXIT and tail-call markers expanded */
static void expand_body(N *g, const char *body, Buf *out)
{
    const char *p = body;
    Buf *saved = g->b.out;
    g->b.out = out;
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p), k = strlen(MARK_TAIL);
        if (!strncmp(p, MARK_EXIT, strlen(MARK_EXIT))) epilogue(g);
        else if (!strncmp(p, MARK_TAIL, k)) ins(g, "bra     %.*s", (int)(n - k), p + k);
        else buf_printf(out, "%.*s\n", (int)n, p);
        p = e ? e + 1 : p + n;
    }
    g->b.out = saved;
}

/* no other word runs at IR op x */
static int no_call(Ir *x) { return !(x->op == I_CALL || (x->op == I_PRIM && (x->a == P_EXECUTE || x->a == P_CATCH))); }

/* A DO loop whose body calls no word, runs none through EXECUTE or CATCH, and has no other loop in
 * it keeps its index in Y. */
static int loop_reg_ok(Def *d, int i, void *ctx)
{
    int id = d->code.a[i].a, j;
    (void)ctx;
    for (j = i + 1; j < d->code.n; j++) {
        Ir *x = &d->code.a[j];
        if ((x->op == I_LOOP || x->op == I_PLOOP) && x->a == id) return 1;
        if (x->op == I_DO || !no_call(x)) return 0;
    }
    return 0;
}

/* Y for a >R value that only code that runs no other word uses (R@ R>), where no loop has its
 * index in Y: in g->rend[], the op after its last use, at the >R */
static void choose_held(N *g, Def *d)
{
    int i, j, last = -1;
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        int end = -1;
        if (x->op != I_RPUSH || i < last) continue;
        for (j = i + 1; j < d->code.n; j++) {           /* its last use before the slot has another value */
            Ir *y = &d->code.a[j];
            if (y->op == I_RPUSH && y->a == x->a) break;
            if ((y->op == I_RPOP || y->op == I_RFETCH) && y->a == x->a) end = j;
        }
        if (end < 0 || (d->rsplit && j < d->code.n) || !held_alone(d, i, end)) continue;
        end = held_to(d, i, end);
        for (j = i + 1; j < end && no_call(&d->code.a[j]); j++) ;
        if (j < end) continue;
        for (j = 0; j < d->code.n; j++) {
            Ir *y = &d->code.a[j];
            if (y->op != I_DO || !g->loops[y->a].reg) continue;
            if (j < end && i < (loop_end(d, j) < 0 ? d->code.n : loop_end(d, j))) break;
        }
        if (j < d->code.n) continue;
        g->rend[i] = last = end + 1;
    }
}

/* The word's code, as lines, made as g->want, g->no_hold and g->keep_copies say; step: ptr_loops's */
static void make_word(N *g, Word *w, const int *step, Lines *ls)
{
    Def *d = w->def;
    Buf body = { 0 }, full = { 0 };
    int i, k, again, cells = d->nslots + 2 * d->nloops;
    g->frame = 2 * cells;
    for (i = 0; i < cells; i++) g->cell[i] = i;
    memset(g->b.late_k, 0, (size_t)d->nlabels + 1);
    do {
        buf_free(&body);
        for (i = 0; i < d->code.n; i++) {
            NLoop *li = &g->loops[d->code.a[i].a];
            if (d->code.a[i].op != I_DO) continue;
            li->reg = loop_reg_ok(d, i, NULL);
            li->step = step[d->code.a[i].a];
            li->down = loop_end(d, i) >= 0 && !loop_uses_i(d, i);
            li->byte = 0;
        }
        memset(g->rend, 0, (size_t)d->code.n * sizeof(int));
        if (!g->no_hold) choose_held(g, d);
        g->b.klab = g->b.reserved = g->rheld = again = 0;
        memset(g->used, 0, (size_t)cells + 1);
        vg_body(&g->b, d, &body);
        for (i = k = 0; i < g->frame / 2; i++) k += g->used[i];
        if (2 * k < g->frame && !g->b.late_again) {     /* the frame without the cells that no code uses */
            for (i = 0; i < cells; i++) {
                int at = g->cell[i], j, n = 0;
                for (j = 0; j < at; j++) n += g->used[j];
                g->cell[i] = g->used[at] ? n : k;   /* (k: past the frame; not used) */
            }
            g->frame = 2 * k;
            again = 1;
        }
    } while (again || g->b.late_again);
    g->b.out = &full;
    gen_word_header(&full, w, NULL);
    gen_lab(&g->b, "%s", g->b.wl);
    prologue(g);
    expand_body(g, body.s ? body.s : "", &full);
    lines_free(ls);
    lines_split(full.s, ls);
    peephole(ls);
    buf_free(&body);
    buf_free(&full);
    g->b.out = &g->b.o;
}

/* can the layout of label L be chosen: is it a loop start whose body runs no other word, and that
 * no +LOOP jumps to? */
static int free_loop_start(Def *d, int L)
{
    int i, start = -1, end = -1;
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        int to = x->op == I_BRANCH || x->op == I_0BRANCH ? x->a : x->op == I_LOOP || x->op == I_PLOOP ? x->b : -1;
        if (x->op == I_LABEL && x->a == L) start = i;
        if (to == L && start >= 0) { if (x->op == I_PLOOP) return 0; end = i; }
    }
    if (end < 0) return 0;
    for (i = start; i < end; i++) if (!no_call(&d->code.a[i])) return 0;
    return 1;
}

/* A word is made in the usual way, then with each choice changed in turn (the layout at each loop
 * start, a >R value in Y or not, a copy of an address left in D or not, OVER from memory or not),
 * and a change stays when the code costs less. */
static void gen_word(N *g, Word *w)
{
    Def *d = w->def;
    Lines ls = { 0 }, best = { 0 };
    int i, L, cells, *step, size = g->b.p->opt_size;
    long long c, min;
    g->b.w = w;
    g->d = d;
    g->b.wl = gen_word_label(&g->b, w);
    step = ptr_loops(d, size, loop_reg_ok, NULL);
    cells = d->nslots + 2 * d->nloops;
    g->cell = xcalloc((size_t)cells + 1, sizeof(int));
    g->used = xcalloc((size_t)cells + 1, 1);
    g->loops = xcalloc((size_t)d->nloops + 1, sizeof(NLoop));
    g->rend = xcalloc((size_t)d->code.n + 1, sizeof(int));
    g->b.late_k = xcalloc((size_t)d->nlabels + 1, 1);
    g->want = xcalloc((size_t)d->nlabels + 1, 1);
    g->b.lay_want = g->want;
    g->no_hold = g->keep_copies = g->copy_over = 0;
    make_word(g, w, step, &best);
    min = m6809_cost(&best, g->b.wl, size);
#define TRY(set, back) do { \
        set; \
        make_word(g, w, step, &ls); \
        c = m6809_cost(&ls, g->b.wl, size); \
        if (c < min) { Lines t = best; best = ls; ls = t; min = c; } else { back; } \
    } while (0)
    TRY(g->keep_copies = 1, g->keep_copies = 0);
    TRY(g->copy_over = 1, g->copy_over = 0);
    if (d->nslots) TRY(g->no_hold = 1, g->no_hold = 0);
    for (L = d->nlabels - 1; L >= 0; L--) {
        if (!free_loop_start(d, L)) continue;
        for (i = LAY_USUAL + 1; i < LAY_WAYS; i++) {
            signed char old = g->want[L];
            TRY(g->want[L] = (signed char)i, g->want[L] = old);
        }
    }
#undef TRY
    free(step);
    free(g->want);
    g->b.lay_want = g->want = NULL;
    free(g->b.late_k);
    g->b.late_k = NULL;
    free(g->rend);
    g->rend = NULL;
    free(g->loops);
    g->loops = NULL;
    free(g->cell);
    free(g->used);
    for (i = 0; i < best.n; i++)
        if (best.a[i][0]) { buf_puts(&g->b.o, best.a[i]); buf_putc(&g->b.o, '\n'); }
    lines_free(&best);
    lines_free(&ls);
}

/* ---------------------------------------------------------------- program */

static const char *line_end(const char *p) { const char *q = strchr(p, '\n'); return q ? q + 1 : p + strlen(p); }

/* the last instruction of [s, e) is not a return or a jump; data has no code after it */
static int falls_through(const char *s, const char *e)
{
    static const char *const ends[] = { "rts", "rti", "bra", "lbra", "jmp", "fcb", "fdb", "fcc", "rmb", NULL };
    char last[16] = "", arg[32] = "";
    const char *p = s;
    int k;
    while (p < e) {
        const char *le = line_end(p), *q = p;
        size_t n = 0, a = 0;
        if (le > e) le = e;
        if (*q != ' ' && *q != '\t' && *q != ';') {     /* past a label */
            const char *c = q;
            while (c < le && *c != ':' && *c != ';') c++;
            if (c < le && *c == ':') q = c + 1;
        }
        while (q < le && (*q == ' ' || *q == '\t')) q++;
        while (q + n < le && isalnum((unsigned char)q[n]) && n < sizeof last - 1) n++;
        if (n) {
            memcpy(last, q, n); last[n] = 0;
            for (q += n; q < le && *q == ' '; q++) ;
            while (q < le && *q > ' ' && *q != ';' && a < sizeof arg - 1) arg[a++] = *q++;
            arg[a] = 0;
        }
        p = le;
    }
    if (!strcmp(last, "puls") && strstr(arg, "pc")) return 0;
    for (k = 0; ends[k]; k++) if (!strcmp(last, ends[k])) return 0;
    return 1;
}

static const char *const m6809_builtin[] = { "rt_exit", "rt_bsp", "rt_sp0", NULL };
static const AsmSyntax m6809_syntax = { "fcb", "fdb", "fcc", m6809_builtin, falls_through, NULL, 0, NULL, NULL };

static int m6809_generate(Program *p, Analysis *an, Buf *out)
{
    N g;
    int i;
    const char *const *l;
    Buf head = { 0 };
    memset(&g, 0, sizeof g);
    g.b.p = p;
    g.b.an = an;
    g.b.syn = &m6809_syntax;
    g.b.vops = &m6809_vops;
    g.b.out = &g.b.o;
    for (i = 0; i < an->code.n; i++) gen_word(&g, an->code.a[i]);
    buf_puts(&g.b.o, "\n; ======== data ========\n");
    gen_data(&g.b);
    gen_strings(&g.b);
    gen_runtime(&g.b);

    buf_puts(&head, "; Generated by pkforth " PKFORTH_VERSION ". Motorola's syntax: pkforth -o file.bin assembles it, or lwasm --raw.\n");
    buf_printf(&head, "; 6809: 16-bit cells. Data stack: TOS in D, the rest at U. Return stack: S. Entry word: %s\n", p->entry->name);
    buf_printf(&head, "; Target: %s\n%s\n", p->plat->desc, gen_legend(p));
    buf_puts(&head, "; ---- the direct page\n");
    buf_printf(&head, "zw      equ     $%02X                     ; scratch of one operation\n", p->plat->zero_page);
    for (i = 1; i < 16; i++) {
        char z[4];
        snprintf(z, sizeof z, "z%d", i);
        if (gen_names(&g.b, z)) buf_printf(&head, "%-7s equ     $%02X                     ; scratch of the runtime routines\n", z, p->plat->zero_page + 2 * i);
    }
    buf_puts(&head, "\n");
    if (p->plat->include) buf_printf(&head, "        include \"%s\"\n", p->plat->include);
    buf_printf(&head, "        org     $%04X\n", p->org);
    if (p->plat->head) for (l = p->plat->head; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "\n");
    buf_puts(&head, "; ======== start: set up the direct page and the stacks, run the entry word, return ========\n");
    buf_puts(&head, "forth_start:\n");
    buf_puts(&head, "        pshs    dp,x,y,u                ; the caller's\n");
    buf_puts(&head, "        clra\n        tfr     a,dp                    ; the direct page is page 0\n");
    buf_puts(&head, "        sts     rt_bsp                  ; the caller's stack\n");
    for (l = p->plat->start; *l; l++) buf_printf(&head, "%s\n", *l);
    if (gen_names(&g.b, "rt_sp0")) buf_puts(&head, "        stu     rt_sp0                  ; the empty data stack\n");
    buf_puts(&head, "        clrb                            ; the cell under it, 0, in D\n");
    buf_printf(&head, "        bsr     %s\n", gen_word_label(&g.b, p->entry));
    buf_puts(&head, "rt_exit:\n");
    for (l = p->plat->exit; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        lds     rt_bsp\n        puls    dp,x,y,u,pc\n");
    buf_puts(&head, "rt_bsp: fdb     0\n");
    if (gen_names(&g.b, "rt_sp0")) buf_puts(&head, "rt_sp0: fdb     0\n");

    buf_puts(out, head.s);
    buf_puts(out, g.b.o.s ? g.b.o.s : "");
    buf_puts(out, "\nforth_end:\n");
    buf_free(&head);
    return g_errors ? 1 : 0;
}

const Target target_6809 = { "6809", m6809_generate };
