/* m68k_gen.c - 68000 code generation: 32-bit cells, high byte first, words and longs at even
 * addresses. The assembly is Motorola's syntax, which pkforth's own assembler
 * (src/asm/m68kasm.c) takes, and vasm, Devpac or A68k. The rest of the back end:
 *   m68k_prim.c   the generic code of each primitive, for the canonical stack
 *   m68k_opt.c    the specialised code of the primitives, on the virtual stack
 *   m68k.h        what they share (M, the generator's state)
 *
 * Runtime model (the conventions of rt/m68k/):
 *   D7     the top of the data stack (TOS)
 *   A6     the rest of the data stack: (A6) is the second item, 4(A6) the third...; the
 *          stack grows down. rt_sp0 holds A6 of the empty stack; DEPTH = (rt_sp0 - A6) / 4.
 *   SP     the return stack (A7): return addresses, and a frame for each word that has >R
 *          cells or DO loops, at fixed offsets from SP inside the word: d(SP).
 *   D0-D6, A0-A4   scratch: the code keeps nothing in them across a call, and runtime
 *          routines may change them (rt_emit keeps every register). A5 is left to the
 *          machine.
 *   D5-D3  in loops whose body calls no word, three nested ones: the index, or the count
 *   A4-A2  the limits of these loops, or their addresses in tables; and >R values that no other
 *          word's code runs under. They are saved, or not used, where a routine is called.
 *
 * The code is made by the optimising generator's engine (src/gen/vgen.c): between calls, the
 * top items of the stack stay in D7, D6, D5, D4, D3 and D2, as constants, or as a condition in
 * the flags, and the operations work on them there (m68k_opt.c). This file gives the engine
 * the 68000's instructions (m68k_vops) and the IR ops that are the back end's own (m68k_ir):
 * primitives, DO loops, I, >R, R@ and R>. A peephole pass then cleans up the moves between the
 * generic code of primitives. Branches inside a word have no size: the assembler makes them
 * short when it can. Calls and addresses are absolute (jsr label, #label): a machine that
 * moves the program relocates them with the assembler's --reloc list. What every back end
 * shares is in src/gen/.
 */
#include "../version.h"
#include "m68k.h"

/* ---------------------------------------------------------------- the engine's operations */

/* A move sets the flags on the 68000. While they are live (g->flags_live), a push or a pop is
 * a movem, which leaves them alone, and the other moves keep them in D0 (move from SR is not
 * privileged on the 68000). */
static void sr_save(Gen *g) { if (g->flags_live) gen_ins(g, "move.w  sr,d0"); }
static void sr_restore(Gen *g) { if (g->flags_live) gen_ins(g, "move.w  d0,ccr"); }

static void op_push(Gen *g, int r)
{
    if (g->flags_live) gen_ins(g, "movem.l d%d,-(a6)", r); else gen_ins(g, "move.l  d%d,-(a6)", r);
}

static void op_pop(Gen *g, int r)
{
    if (g->flags_live) gen_ins(g, "movem.l (a6)+,d%d", r); else gen_ins(g, "move.l  (a6)+,d%d", r);
}

static int small(Value v) { return !v.sym && (int32_t)cell_of(v.n) >= -128 && (int32_t)cell_of(v.n) <= 127; }

static void op_push_const(Gen *g, Value v, int f)
{
    if (!g->flags_live && f >= 0 && small(v)) {
        gen_ins(g, "moveq   #%d,d%d", (int)cell_of(v.n), f);
        gen_ins(g, "move.l  d%d,-(a6)", f);
        return;
    }
    sr_save(g);
    gen_ins(g, "move.l  #%s,-(a6)", gen_val_expr(g, v));
    sr_restore(g);
}

static void op_drop_mem(Gen *g) { gen_ins(g, "addq.l  #4,a6"); }

static void op_mov(Gen *g, int d, int s) { sr_save(g); gen_ins(g, "move.l  d%d,d%d", s, d); sr_restore(g); }

static int op_xchg(Gen *g, int a, int b) { gen_ins(g, "exg     d%d,d%d", a, b); return 1; }

static void op_ld_const(Gen *g, int r, Value v)
{
    sr_save(g);
    if (small(v)) gen_ins(g, "moveq   #%d,d%d", (int)cell_of(v.n), r);
    else gen_ins(g, "move.l  #%s,d%d", gen_val_expr(g, v), r);
    sr_restore(g);
}

/* r = cc ? -1 : 0: Scc sets the low byte to FFh or 0 */
static void op_cond_to_reg(Gen *g, const char *cc, int r)
{
    gen_ins(g, "s%-6s d%d", cc, r);
    gen_ins(g, "ext.w   d%d", r);
    gen_ins(g, "ext.l   d%d", r);
}

static void op_jump(Gen *g, const char *cc, int L) { gen_ins(g, "b%-6s %s__%d", cc ? cc : "ra", g->wl, L); }

static void op_call(Gen *g, Word *w) { gen_ins(g, "jsr     %s", gen_word_label(g, w)); }

/* CALL ; EXIT is a jump when the word has no frame to free */
static int tail_ok(Gen *g, Def *d, int i)
{
    return !((M *)g)->frame && i + 1 < d->code.n && d->code.a[i].op == I_CALL && d->code.a[i + 1].op == I_EXIT;
}

static void m68k_ir(Gen *gb, Def *d, int i);

/* an address register whose >R value is held no more */
static void op_start(Gen *gb, Def *d, int i)
{
    M *m = (M *)gb;
    int k;
    (void)d;
    for (k = 2; k <= 4; k++)
        if (m->rheld[k] && m->rend[m->rheld[k] - 1] < i) { m->rheld[k] = 0; m->areserved &= ~(1 << k); }
}

static const int m68k_order[] = { 7, 6, 5, 4, 3, 2 };
static const int m68k_more[] = { 2 };       /* a loop start's third item; D5-D3 may hold loop indexes */

static const VOps m68k_vops = {
    TOS, 6, m68k_order, 6,
    op_push, op_pop, op_push_const, op_drop_mem, op_mov, op_xchg, op_ld_const, op_cond_to_reg, inv_cc,
    v_test_zero, "eq", op_jump, op_call, tail_ok, m68k_ir, op_start, m68k_more, 1, 0, 1, 0,
};

/* ---------------------------------------------------------------- IR ops */

static void prologue(M *m) { if (m->frame) ins(m, "lea     -%d(sp),sp", m->frame); }

static void epilogue(M *m)
{
    if (m->frame) ins(m, "lea     %d(sp),sp", m->frame);
    ins(m, "rts");
}

static void jump(M *m, const char *cc, int L) { op_jump(&m->b, cc, L); }

/* the registers that loops hold, as a movem list ("d5/a4"...) */
static const char *reserved_list(M *m)
{
    static Buf t;
    int r;
    t.n = 0;
    buf_putc(&t, 0);
    t.n = 0;
    for (r = 3; r <= 5; r++)
        if (m->b.reserved & 1 << r) buf_printf(&t, "%sd%d", t.n ? "/" : "", r);
    for (r = 2; r <= 4; r++)
        if (m->areserved & 1 << r) buf_printf(&t, "%sa%d", t.n ? "/" : "", r);
    return t.s;
}

/* A routine is called in the open loops: a limit in a register would be saved around it, and is
 * better in the code or in the frame, and so is a >R value. gen_word makes the word again without it. */
static void loops_call(M *m)
{
    int k;
    for (k = 0; k < m->d->nloops; k++) {
        MLoop *li = &m->loops[k];
        if (li->areg && !li->step && !li->calls && m->areserved & 1 << li->areg) li->calls = m->again = 1;
    }
    for (k = 2; k <= 4; k++)
        if (m->rheld[k]) { m->rreg[m->rheld[k] - 1] = -1; m->again = 1; }
}

/* The generic code of a primitive, on the canonical stack. A runtime routine it calls may change
 * D0-D6 (rt_emit keeps them all): the loop indexes in registers are saved around it. */
static void ir_prim(M *m, Def *d, int i)
{
    Ir *x = &d->code.a[i];
    Buf snip = { 0 };
    Buf *out = m->b.out;
    /* flag c OR / AND, with c a condition in the flags and the flag (-1 or 0) in a register: its
       truth in Z, from the low bytes (Scc leaves the flags; OR and AND set Z) */
    if ((x->a == P_OR || x->a == P_AND) && nvs >= 2 && top(0)->kind == IT_COND && top(1)->kind == IT_REG
        && below_is_flag(d, i)) {
        ins(m, "s%-6s d1", top(0)->cc);
        ins(m, "%s   d%d,d1", x->a == P_OR ? "or.b " : "and.b", top(1)->r);
        vdrop(); vdrop();
        vpush_cond("ne");
        return;
    }
    if (v_indexed(m, d, i)) return;
    if (x->a == P_CFETCH && fill(m, 1) && top(0)->kind != IT_COND) {    /* C@ and a byte test */
        Item it = *top(0);
        char ea[GEN_MAX_LABEL + 32];
        int used;
        if (it.kind == IT_CONST) snprintf(ea, sizeof ea, "%s", val_expr(m, it.v)); else snprintf(ea, sizeof ea, "(a0)");
        vdrop();
        if (it.kind == IT_REG) {
            Buf *out0 = m->b.out;
            m->b.out = &snip;
            used = v_cfetch_test(m, d, i, ea);
            m->b.out = out0;
            if (used >= 0) { ins(m, "move.l  d%d,a0", it.r); buf_puts(out0, snip.s); }
        } else used = v_cfetch_test(m, d, i, ea);
        buf_free(&snip);
        if (used >= 0) { m->b.skip_ops = used; return; }
        vs[nvs++] = it;
    }
    if (v_prim(m, (Prim)x->a)) return;
    flush(m);
    m->b.out = &snip;
    gen_prim(m, (Prim)x->a, x->loc);
    m->b.out = out;
    if ((m->b.reserved || m->areserved) && snip.s && strstr(snip.s, "jsr") && !strstr(snip.s, "jsr     rt_emit")) {
        const char *l = reserved_list(m);
        loops_call(m);
        ins(m, "%s  %s,-(sp)", strchr(l, '/') ? "movem.l" : "move.l ", l);
        buf_puts(out, snip.s);
        ins(m, "%s  (sp)+,%s", strchr(l, '/') ? "movem.l" : "move.l ", l);
    } else if (snip.s) buf_puts(out, snip.s);
    buf_free(&snip);
    nvs = 0;
    vpush_reg(TOS);
}

/* Empty register f for a loop index: the items in it move to another register, except the
 * index itself (on top) when it is alone there. 0 if no register is free. */
static int index_to_reg(M *m, int f)
{
    int r, i;
    if (!refs(f) || (top(0)->kind == IT_REG && top(0)->r == f && refs(f) == 1)) return 1;
    r = get_free(m, 1 << f, 2);
    if (r < 0) return 0;
    op_mov(&m->b, r, f);
    for (i = 0; i < nvs; i++) if (vs[i].kind == IT_REG && vs[i].r == f) vs[i].r = r;
    return 1;
}

static int small_item(Item *it) { return it->kind == IT_CONST && small(it->v); }

/* aR = the item */
static void to_areg(M *m, int r, Item *it)
{
    if (is_num(it) && num(it) >= -32768 && num(it) <= 32767) ins(m, "move.w  #%d,a%d", (int)num(it), r);
    else ins(m, "move.l  %s,a%d", opnd(m, it), r);
}

/* dR = the item, on top, which goes; the other items in dR move out of it */
static void to_loop_reg(M *m, int r)
{
    Loc l = { NULL, 0, 0 };
    Item *it;
    if (!index_to_reg(m, r)) diag_fatal(l, "internal: 68000 loop register");
    it = top(0);
    if (it->kind == IT_CONST) op_ld_const(&m->b, r, it->v);
    else if (it->r != r) ins(m, "move.l  d%d,d%d", it->r, r);
    vdrop();
    m->b.reserved |= 1 << r;
}

/* DO / ?DO ( limit index -- ). In a loop that calls no word, the index is in a data register
 * (m->loops[].reg), and the limit in an address register unless the loop calls a routine; a loop
 * over a table has its address in the address register. A loop that does not read its index has
 * its count there instead. When the count is a constant, both of these end with DBF. Otherwise
 * the index and the limit are in their cells, or a constant limit in the code. */
static void ir_do(M *m, Ir *x)
{
    MLoop *li = &m->loops[x->a];
    Item *lim, *idx;
    int both, step = li->step ? li->step : 1;
    uint32_t n = 0;
    materialize(m);
    if (!fill(m, 2)) flush(m);
    if (nvs < 2) {                              /* no register for both: from memory */
        li->lim_const = li->reg = li->areg = li->down = 0;
        ins(m, "move.l  d7,%d(sp)", idx_off(m, x->a));
        ins(m, "move.l  (a6)+,%d(sp)", lim_off(m, x->a));
        pop_tos(m);
        if (x->b) {
            ins(m, "move.l  %d(sp),d0", idx_off(m, x->a));
            ins(m, "cmp.l   %d(sp),d0", lim_off(m, x->a));
            m->b.flags_live++; to_label(m, x->c); m->b.flags_live--;
            jump(m, "eq", x->c);
        }
        return;
    }
    lim = top(1); idx = top(0);
    both = lim->kind == IT_CONST && idx->kind == IT_CONST && lim->v.sym == idx->v.sym;
    if (both) n = (uint32_t)cell_of((int64_t)lim->v.n - idx->v.n) / (uint32_t)step;
    if (x->b && both && !n) {
        li->reg = 0;
        vdrop(); vdrop();                       /* ?DO that never runs */
        to_label(m, x->c);
        jump(m, NULL, x->c);
        m->b.dead = 1;
        return;
    }
    li->lim_const = lim->kind == IT_CONST;
    li->lim = lim->v;
    li->dbf = li->reg && (li->step || li->down) && both && n >= 1 && n <= 65536;
    if (li->down) {                             /* the count: limit - index */
        if (li->dbf) { top(1)->v = val_num((int)n - 1); vdrop(); }
        else if (both) { top(1)->v = val_num((int)n); vdrop(); }
        else {
            v_prim(m, P_MINUS);
            if (top(0)->kind == IT_CONST) own_any(m, 0);
        }
        if (li->dbf && n > 128) {
            vdrop();
            vpush_reg(li->reg);                 /* (so that the items in it move out) */
            index_to_reg(m, li->reg);
            ins(m, "move.w  #%d,d%d", (int)n - 1, li->reg);
            vdrop();
            m->b.reserved |= 1 << li->reg;
        } else if (li->reg) to_loop_reg(m, li->reg);
        else { ins(m, "move.l  %s,%d(sp)", opnd(m, top(0)), idx_off(m, x->a)); vdrop(); }
        if (x->b && !both) {
            if (li->reg) ins(m, "tst.l   d%d", li->reg);
            m->b.flags_live++; to_label(m, x->c); m->b.flags_live--;
            jump(m, "eq", x->c);
        }
        return;
    }
    if (li->step && li->reg) {                  /* the address; then the count or the limit */
        to_areg(m, li->areg, idx);
        m->areserved |= 1 << li->areg;
        vdrop();
        if (li->dbf) {
            vdrop();
            vpush_reg(li->reg);
            index_to_reg(m, li->reg);
            if (n <= 128) ins(m, "moveq   #%d,d%d", (int)n - 1, li->reg);
            else ins(m, "move.w  #%d,d%d", (int)n - 1, li->reg);
            vdrop();
            m->b.reserved |= 1 << li->reg;
        } else to_loop_reg(m, li->reg);
        if (x->b && !both) {
            ins(m, "cmp.l   d%d,a%d", li->reg, li->areg);
            m->b.flags_live++; to_label(m, x->c); m->b.flags_live--;
            jump(m, "eq", x->c);
        }
        return;
    }
    if (li->reg && !index_to_reg(m, li->reg)) li->reg = 0;
    if (!li->reg || li->calls || (m->b.p->opt_size && lim->kind == IT_CONST && lim->v.sym)) li->areg = 0;
    lim = top(1); idx = top(0);
    if (li->reg) {
        if (!(idx->kind == IT_REG && idx->r == li->reg)) {
            if (small_item(idx)) ins(m, "moveq   #%d,d%d", (int)num(idx), li->reg);
            else ins(m, "move.l  %s,d%d", opnd(m, idx), li->reg);
            idx->kind = IT_REG;
            idx->r = li->reg;
        }
        m->b.reserved |= 1 << li->reg;
    } else if (is_num(idx) && num(idx) == 0) ins(m, "clr.l   %d(sp)", idx_off(m, x->a));
    else ins(m, "move.l  %s,%d(sp)", opnd(m, idx), idx_off(m, x->a));
    if (li->areg) { to_areg(m, li->areg, lim); m->areserved |= 1 << li->areg; }
    else if (!li->lim_const) ins(m, "move.l  d%d,%d(sp)", lim->r, lim_off(m, x->a));
    if (x->b && !both) {
        if (idx->kind == IT_REG) ins(m, "cmp.l   %s,d%d", opnd(m, lim), idx->r);
        else ins(m, "cmp.l   %s,d%d", opnd(m, idx), lim->r);
        vdrop(); vdrop();
        m->b.flags_live++; to_label(m, x->c); m->b.flags_live--;
        jump(m, "eq", x->c);
        return;
    }
    vdrop(); vdrop();
}

static void cmp_limit(M *m, MLoop *li, int id, const char *reg)
{
    if (li->areg && li->reg && !li->step) ins(m, "cmp.l   a%d,%s", li->areg, reg);
    else if (li->lim_const) ins(m, "cmp.l   #%s,%s", val_expr(m, li->lim), reg);
    else ins(m, "cmp.l   %d(sp),%s", lim_off(m, id), reg);
}

static void ir_loop(M *m, Ir *x)
{
    MLoop *li = &m->loops[x->a];
    int step = li->step ? li->step : 1;
    to_label(m, x->b);                          /* the code below uses D0 only */
    if (li->reg) {
        char r[4];
        snprintf(r, sizeof r, "d%d", li->reg);
        if (li->step) ins(m, "addq.l  #%d,a%d", step, li->areg);
        else if (!li->down) ins(m, "addq.l  #1,%s", r);
        if (li->dbf) ins(m, "dbf     %s,%s__%d", r, m->b.wl, x->b);
        else {
            if (li->step) ins(m, "cmp.l   %s,a%d", r, li->areg);
            else if (li->down) ins(m, "subq.l  #1,%s", r);
            else cmp_limit(m, li, x->a, r);
            jump(m, "ne", x->b);
        }
        m->b.reserved &= ~(1 << li->reg);
        m->areserved &= ~(1 << li->areg);
        return;
    }
    if (li->down) {
        ins(m, "subq.l  #1,%d(sp)", idx_off(m, x->a));
        jump(m, "ne", x->b);
        return;
    }
    ins(m, "move.l  %d(sp),d0", idx_off(m, x->a));
    ins(m, "addq.l  #%d,d0", step);
    ins(m, "move.l  d0,%d(sp)", idx_off(m, x->a));
    cmp_limit(m, li, x->a, "d0");
    jump(m, "ne", x->b);
}

/* +LOOP: the loop ends when the index crosses the boundary between limit-1 and limit: with
   v = (index - limit) + 2^31, that is a signed overflow of v + step */
static void ir_ploop(M *m, Ir *x)
{
    MLoop *li = &m->loops[x->a];
    flush(m);                                   /* the step in D7; the label's layout is 1 (force1) */
    ins(m, "move.l  %d(sp),d0", idx_off(m, x->a));
    if (li->lim_const) ins(m, "sub.l   #%s,d0", val_expr(m, li->lim));
    else ins(m, "sub.l   %d(sp),d0", lim_off(m, x->a));
    ins(m, "bchg    #31,d0");
    ins(m, "add.l   d7,%d(sp)", idx_off(m, x->a));
    ins(m, "add.l   d7,d0");                    /* V: the boundary was crossed */
    ins(m, "movem.l (a6)+,d7");                 /* movem keeps the flags */
    jump(m, "vc", x->b);
}

/* I, R@, R>: a frame cell into a free register */
static void cell_load(M *m, int off)
{
    int r;
    materialize(m);
    r = get_free(m, 0, 0);
    if (r < 0 || nvs >= VS_MAX - 1) { flush(m); push_tos(m); ins(m, "move.l  %d(sp),d7", off); return; }
    ins(m, "move.l  %d(sp),d%d", off, r);
    vpush_reg(r);
}

/* I of a loop whose index is in register f: the item is there, until something changes it */
static void reg_copy(M *m, int f)
{
    materialize(m);
    if (nvs >= VS_MAX - 1) vg_spill_bottom(&m->b);
    vpush_reg(f);
}

/* I of a loop on an address, in aR: with the @ ! or +! after it, and the operation after @ (the
 * number of ops it took is in m->b.skip_ops) */
static void ptr_index(M *m, Def *d, int i, int a)
{
    int p = i + 1 < d->code.n && d->code.a[i + 1].op == I_PRIM ? (int)d->code.a[i + 1].a : -1;
    int q = i + 2 < d->code.n && d->code.a[i + 2].op == I_PRIM ? (int)d->code.a[i + 2].a : -1;
    const char *op = q == P_PLUS ? "add.l" : q == P_MINUS ? "sub.l" : q == P_AND ? "and.l" : q == P_OR ? "or.l" : NULL;
    int r;
    materialize(m);
    if (p == P_FETCH && op && fill(m, 1) && (r = own_any(m, 0)) >= 0) {
        ins(m, "%-7s (a%d),d%d", op, a, r);
        m->b.skip_ops = 2;
        return;
    }
    if ((p == P_STORE || p == P_CSTORE || p == P_PSTORE) && fill(m, 1) && !(p == P_CSTORE && top(0)->kind == IT_CONST && top(0)->v.sym)) {
        Item *x = top(0);
        if (p == P_CSTORE && x->kind == IT_CONST) ins(m, "move.b  #%d,(a%d)", (int)(num(x) & 255), a);
        else if (p == P_CSTORE) ins(m, "move.b  d%d,(a%d)", x->r, a);
        else if (p == P_STORE && is_num(x) && num(x) == 0) ins(m, "clr.l   (a%d)", a);
        else if (p == P_STORE) ins(m, "move.l  %s,(a%d)", opnd(m, x), a);
        else if (is_num(x) && num(x) >= 1 && num(x) <= 8) ins(m, "addq.l  #%d,(a%d)", (int)num(x), a);
        else if (is_num(x) && num(x) >= -8 && num(x) <= -1) ins(m, "subq.l  #%d,(a%d)", (int)-num(x), a);
        else ins(m, "add.l   %s,(a%d)", opnd(m, x), a);
        vdrop();
        m->b.skip_ops = 1;
        return;
    }
    if (nvs >= VS_MAX - 1) vg_spill_bottom(&m->b);
    r = get_free(m, 0, 0);
    if (r < 0) { flush(m); push_tos(m); r = TOS; vdrop(); }
    if (p == P_FETCH) { ins(m, "move.l  (a%d),d%d", a, r); m->b.skip_ops = 1; }
    else if (p == P_CFETCH) {
        char ea[8];
        int used;
        snprintf(ea, sizeof ea, "(a%d)", a);
        if ((used = v_cfetch_test(m, d, i + 1, ea)) >= 0) { m->b.skip_ops = 1 + used; return; }
        ins(m, "moveq   #0,d%d", r); ins(m, "move.b  (a%d),d%d", a, r); m->b.skip_ops = 1; }
    else ins(m, "move.l  a%d,d%d", a, r);
    vpush_reg(r);
}

static void m68k_ir(Gen *gb, Def *d, int i)
{
    M *m = (M *)gb;
    Ir *x = &d->code.a[i];
    switch (x->op) {
    case I_PRIM: ir_prim(m, d, i); break;
    case I_DO: ir_do(m, x); break;
    case I_LOOP: ir_loop(m, x); break;
    case I_PLOOP: ir_ploop(m, x); break;
    case I_LOOPI:
        if (m->loops[x->a].reg && m->loops[x->a].step) ptr_index(m, d, i, m->loops[x->a].areg);
        else if (m->loops[x->a].reg) reg_copy(m, m->loops[x->a].reg);
        else cell_load(m, idx_off(m, x->a));
        break;
    case I_RPUSH:
        materialize(m);
        if (!fill(m, 1)) flush(m);
        if (m->rreg[i] > 0) {
            to_areg(m, m->rreg[i], top(0));
            m->areserved |= 1 << m->rreg[i];
            m->rheld[m->rreg[i]] = i + 1;
        } else ins(m, "move.l  %s,%d(sp)", opnd(m, top(0)), slot_off(x->a));
        vdrop();
        break;
    case I_RPOP: case I_RFETCH:
        if (m->rreg[i] > 0) { ptr_index(m, d, i, m->rreg[i]); break; }
        cell_load(m, slot_off(x->a));
        break;
    default:
        diag_error(x->loc, "internal: IR op %s in compiled code", ir_opname(x->op));
        break;
    }
}

/* ---------------------------------------------------------------- peephole */

static int is(const char *l, const char *t) { return line_is_code(l) && !strcmp(line_op(l), t); }

/* "move.l  #X,d7" or "moveq   #X,d7": X, else NULL */
static const char *lit_d7(const char *l, char *buf, size_t n)
{
    const char *op = line_op(l);
    size_t len;
    if (!line_is_code(l) || (strncmp(op, "move.l  #", 9) && strncmp(op, "moveq   #", 9))) return NULL;
    len = strlen(op);
    if (len < 13 || strcmp(op + len - 3, ",d7")) return NULL;
    if (len - 12 >= n) return NULL;                 /* too long to hold: left as it is */
    snprintf(buf, n, "%.*s", (int)(len - 12), op + 9);
    return buf;
}

/* Between snippets the TOS is often pushed and popped at once. On consecutive code lines:
 *   push TOS, pop TOS                          -> nothing
 *   pop TOS, push TOS                          -> move.l (a6),d7
 *   push TOS, D7 = #X, OP.l (a6)+,d7           -> OP.l #X,d7         (OP: add, and, or)
 *   D7 = #X, move.l d7,a0, move.l (a0),d7      -> move.l X,d7        (@ of a constant address)
 */
/* the line's mnemonic into m and its last operand into d (the destination), without comment */
static void ins_parts(const char *l, char *m, size_t mn, char *d, size_t dn)
{
    const char *s = line_op(l), *e, *c;
    size_t k = 0;
    while (*s && *s != ' ' && k + 1 < mn) m[k++] = *s++;
    m[k] = 0;
    while (*s == ' ') s++;
    e = s + strcspn(s, ";");
    while (e > s && e[-1] == ' ') e--;
    for (c = e; c > s && c[-1] != ','; c--) ;
    k = 0;
    while (c < e && k + 1 < dn) d[k++] = *c++;
    d[k] = 0;
}

/* a label line ("name:"), where other paths may join */
static int is_label(const char *l) { return l[0] && l[0] != ' ' && l[0] != ';' && l[strlen(l) - 1] == ':'; }

/* Is "tst.l dN" at line i redundant? The instruction just before it set the flags from dN:
 * move, moveq, and, or, eor, not set them as tst does (N Z, V and C cleared); add, sub, addq,
 * subq, neg set N and Z alike but not V and C, so only when the flags are next read by beq,
 * bne, bmi or bpl (exg, movem and lea in between change no flag). */
static int tst_redundant(Lines *ls, int i)
{
    static const char *const same[] = { "move.l", "moveq", "and.l", "or.l", "eor.l", "not.l", NULL };
    static const char *const nz[] = { "add.l", "sub.l", "addq.l", "subq.l", "neg.l", NULL };
    char m[16], d[64], r[64];
    int j, k, kind = 0;
    ins_parts(ls->a[i], m, sizeof m, r, sizeof r);
    if (strcmp(m, "tst.l") || r[0] != 'd' || !r[1] || r[2]) return 0;
    for (j = i - 1; j >= 0 && (!line_is_code(ls->a[j]) || *line_op(ls->a[j]) == ';'); j--)
        if (is_label(ls->a[j])) return 0;
    if (j < 0) return 0;
    ins_parts(ls->a[j], m, sizeof m, d, sizeof d);
    if (strcmp(d, r)) return 0;
    for (k = 0; same[k]; k++) if (!strcmp(m, same[k])) return 1;
    for (k = 0; nz[k]; k++) if (!strcmp(m, nz[k])) kind = 1;
    if (!kind) return 0;
    for (j = i + 1; j < ls->n; j++) {
        if (is_label(ls->a[j])) return 0;
        if (!line_is_code(ls->a[j]) || *line_op(ls->a[j]) == ';') continue;
        ins_parts(ls->a[j], m, sizeof m, d, sizeof d);
        if (!strcmp(m, "exg") || !strcmp(m, "movem.l") || !strcmp(m, "lea")) continue;
        return !strcmp(m, "beq") || !strcmp(m, "bne") || !strcmp(m, "seq") || !strcmp(m, "sne") || !strcmp(m, "bmi") || !strcmp(m, "bpl");
    }
    return 0;
}

/* "addq.l #4,aN" at line i: the last (aN) before it on the straight code becomes (aN)+, when
 * the size is that of the step. ADDQ to an address register changes no flag. */
static int post_increment(Lines *ls, int i)
{
    int step, a, j;
    char reg[8], *at;
    const char *op;
    if (!line_is_code(ls->a[i]) || sscanf(line_op(ls->a[i]), "addq.l #%d,a%d", &step, &a) != 2 || (step != 4 && step != 1) || a < 2 || a > 4) return 0;
    snprintf(reg, sizeof reg, "(a%d)", a);
    for (j = i - 1; j >= 0; j--) {
        if (is_label(ls->a[j])) return 0;
        if (!line_is_code(ls->a[j]) || *(op = line_op(ls->a[j])) == ';') continue;
        if (*op == 'b' || !strncmp(op, "db", 2) || !strncmp(op, "js", 2) || !strncmp(op, "jm", 2) || !strncmp(op, "movem", 5)) return 0;
        if ((at = strstr(ls->a[j], reg)) != NULL) {
            const char *dot = strchr(op, '.');
            Buf t = { 0 };
            if (!dot || dot > at || at[4] == '+' || dot[1] != (step == 4 ? 'l' : 'b')) return 0;
            buf_printf(&t, "%.*s+%s", (int)(at - ls->a[j]) + 4, ls->a[j], at + 4);
            lines_set(ls, j, t.s);
            buf_free(&t);
            line_kill(ls, i);
            return 1;
        }
        {   /* the register alone, as an operand */
            char r[4];
            snprintf(r, sizeof r, "a%d", a);
            if (strstr(op, r)) return 0;
        }
    }
    return 0;
}

static void peephole(Lines *ls)
{
    int changed = 1, i, j, n;
    int c[4];
    char x[128], t[200];
    while (changed) {
        changed = 0;
        for (i = 0; i < ls->n; i++) {
            if (!line_is_code(ls->a[i])) continue;
            if (post_increment(ls, i)) { changed = 1; continue; }
            if (tst_redundant(ls, i)) { line_kill(ls, i); changed = 1; continue; }
            c[0] = i;
            for (n = 1, j = i; n < 4; n++) {
                j = lines_next_code(ls, j);
                if (j < 0 || !line_is_code(ls->a[j])) break;
                c[n] = j;
            }
            if (n >= 2 && is(ls->a[c[0]], "move.l  d7,-(a6)") && is(ls->a[c[1]], "move.l  (a6)+,d7")) {
                line_kill(ls, c[0]); line_kill(ls, c[1]);
                changed = 1;
            } else if (n >= 2 && is(ls->a[c[0]], "move.l  (a6)+,d7") && is(ls->a[c[1]], "move.l  d7,-(a6)")) {
                lines_set(ls, c[0], "        move.l  (a6),d7");
                line_kill(ls, c[1]);
                changed = 1;
            } else if (n >= 3 && is(ls->a[c[0]], "move.l  d7,-(a6)") && lit_d7(ls->a[c[1]], x, sizeof x)
                       && (is(ls->a[c[2]], "add.l   (a6)+,d7") || is(ls->a[c[2]], "and.l   (a6)+,d7") || is(ls->a[c[2]], "or.l    (a6)+,d7"))) {
                snprintf(t, sizeof t, "        %.8s#%s,d7", line_op(ls->a[c[2]]), x);
                lines_set(ls, c[0], t);
                line_kill(ls, c[1]); line_kill(ls, c[2]);
                changed = 1;
            } else if (n >= 3 && lit_d7(ls->a[c[0]], x, sizeof x) && !strncmp(line_op(ls->a[c[0]]), "move.l", 6)
                       && is(ls->a[c[1]], "move.l  d7,a0") && is(ls->a[c[2]], "move.l  (a0),d7")) {
                snprintf(t, sizeof t, "        move.l  %s,d7", x);
                lines_set(ls, c[0], t);
                line_kill(ls, c[1]); line_kill(ls, c[2]);
                changed = 1;
            }
        }
    }
}

/* ---------------------------------------------------------------- words */

/* The body with its EXIT and tail-call markers expanded */
static void expand_body(M *m, const char *body, Buf *out)
{
    const char *p = body;
    Buf *saved = m->b.out;
    m->b.out = out;
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        if (!strncmp(p, MARK_EXIT, strlen(MARK_EXIT))) epilogue(m);
        else if (!strncmp(p, MARK_TAIL, strlen(MARK_TAIL)))
            ins(m, "jmp     %.*s", (int)(n - strlen(MARK_TAIL)), p + strlen(MARK_TAIL));
        else { buf_printf(out, "%.*s\n", (int)n, p); }
        p = e ? e + 1 : p + n;
    }
    m->b.out = saved;
}

/* A DO loop whose body calls no word and runs no word through EXECUTE or CATCH keeps its index
 * in a register: D5, D4 and D3 for three nested ones. */
static int loop_reg_ok(Def *d, int i, void *ctx)
{
    int id = d->code.a[i].a, j;
    (void)ctx;
    for (j = i + 1; j < d->code.n; j++) {
        Ir *x = &d->code.a[j];
        if (x->op == I_LOOP && x->a == id) return 1;
        if ((x->op == I_PLOOP && x->a == id) || x->op == I_CALL) return 0;
        if (x->op == I_PRIM && (x->a == P_EXECUTE || x->a == P_CATCH)) return 0;
    }
    return 0;
}

static void choose_loop_regs(M *m, Def *d)
{
    int i, depth = 0, *open = xcalloc((size_t)d->nloops + 1, sizeof(int));
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        if (x->op == I_DO && depth < 3 && loop_reg_ok(d, i, NULL)) { m->loops[x->a].reg = 5 - depth++; m->loops[x->a].areg = m->loops[x->a].reg - 1; open[x->a] = 1; }
        else if ((x->op == I_LOOP || x->op == I_PLOOP) && open[x->a]) { open[x->a] = 0; depth--; }
    }
    free(open);
}

/* An address register for each >R value that only code that runs no other word uses (R@ R>), of
 * those that the loops it is held in or that it is held around do not use: in m->rreg[], at the
 * >R and its uses. */
static void choose_rregs(M *m, Def *d)
{
    int i, j, k, last[5] = { -1, -1, -1, -1, -1 };
    for (i = 0; i < d->code.n; i++) if (m->rreg[i] > 0) m->rreg[i] = 0;
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        int end = -1, used = 0;
        if (x->op != I_RPUSH || m->rreg[i] < 0) continue;
        for (j = i + 1; j < d->code.n; j++) {           /* its last use before the slot has another value */
            Ir *y = &d->code.a[j];
            if (y->op == I_RPUSH && y->a == x->a) break;
            if ((y->op == I_RPOP || y->op == I_RFETCH) && y->a == x->a) end = j;
        }
        if (end < 0 || (d->rsplit && j < d->code.n)) continue;
        if (!held_alone(d, i, end)) continue;
        end = held_to(d, i, end);
        for (j = i + 1; j < end; j++) {
            Ir *y = &d->code.a[j];
            if (y->op == I_CALL || (y->op == I_PRIM && (y->a == P_EXECUTE || y->a == P_CATCH))) break;
        }
        if (j < end) continue;
        for (j = 0; j < d->code.n; j++) {
            Ir *y = &d->code.a[j];
            int e;
            if (y->op != I_DO || !m->loops[y->a].areg) continue;
            e = loop_end(d, j);
            if (e < 0 || (j < end && i < e)) used |= 1 << m->loops[y->a].areg;
        }
        for (k = 4; k >= 2 && (used >> k & 1 || last[k] >= i); k--) ;
        if (k < 2) continue;
        last[k] = end;
        m->rend[i] = end;
        m->rreg[i] = (signed char)k;
        for (j = i + 1; j <= end; j++) {
            Ir *y = &d->code.a[j];
            if ((y->op == I_RPOP || y->op == I_RFETCH) && y->a == x->a) m->rreg[j] = (signed char)k;
        }
    }
}

/* is a cell of the frame used in the code? "8(sp)" */
static int uses_frame(const char *s)
{
    for (; (s = strstr(s, "(sp)")) != NULL; s++) if (isdigit((unsigned char)s[-1])) return 1;
    return 0;
}

static void gen_word(M *m, Word *w)
{
    Def *d = w->def;
    Buf body = { 0 }, full = { 0 };
    Lines ls = { 0 };
    int i, *step;
    m->b.w = w;
    m->d = d;
    m->b.wl = gen_word_label(&m->b, w);
    m->b.klab = 0;
    m->b.last_file = NULL;
    m->b.reserved = 0;
    step = ptr_loops(d, m->b.p->opt_size, loop_reg_ok, NULL);
    m->frame = 4 * (d->nslots + 2 * d->nloops);
    m->loops = xcalloc((size_t)d->nloops + 1, sizeof(MLoop));
    m->b.late_k = xcalloc((size_t)d->nlabels + 1, 1);
    m->rreg = xcalloc((size_t)d->code.n + 1, 1);
    m->rend = xcalloc((size_t)d->code.n + 1, sizeof(int));
    do {                                        /* again when a loop is found to call a routine */
        buf_free(&body);
        for (i = 0; i < d->nloops; i++) { int c = m->loops[i].calls; memset(&m->loops[i], 0, sizeof *m->loops); m->loops[i].calls = c; m->loops[i].step = step[i]; }
        for (i = 0; i < d->code.n; i++)
            if (d->code.a[i].op == I_DO) m->loops[d->code.a[i].a].down = loop_end(d, i) >= 0 && !loop_uses_i(d, i);
        choose_loop_regs(m, d);
        choose_rregs(m, d);
        memset(m->rheld, 0, sizeof m->rheld);
        m->b.klab = m->b.reserved = m->areserved = m->again = 0;
        vg_body(&m->b, d, &body);
        if (m->frame && !m->again && !m->b.late_again && !uses_frame(body.s ? body.s : "")) {
            m->frame = 0;                       /* nothing is in the frame: without one, and its last call a jump */
            m->again = 1;
        }
    } while (m->again || m->b.late_again);
    free(m->rreg);
    m->rreg = NULL;
    free(m->rend);
    m->rend = NULL;
    free(m->b.late_k);
    m->b.late_k = NULL;
    free(step);
    free(m->loops);
    m->loops = NULL;
    m->b.out = &full;
    buf_printf(&full, "\n; ---- %s", w->name);
    if (w->loc.file) buf_printf(&full, "   (%s:%d)", gen_base_name(w->loc.file), w->loc.line);
    buf_puts(&full, "\n");
    lab(m, "%s", m->b.wl);
    prologue(m);
    expand_body(m, body.s ? body.s : "", &full);
    lines_split(full.s, &ls);
    peephole(&ls);
    for (i = 0; i < ls.n; i++)
        if (ls.a[i][0]) { buf_puts(&m->b.o, ls.a[i]); buf_putc(&m->b.o, '\n'); }
    lines_free(&ls);
    buf_free(&body);
    buf_free(&full);
    m->b.out = &m->b.o;
}

/* ---------------------------------------------------------------- program */

static const char *line_end(const char *p) { const char *q = strchr(p, '\n'); return q ? q + 1 : p + strlen(p); }

/* the last instruction of [s, e) is not rts, rte, bra or jmp */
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
        if (n && t[0] != '*') strcpy(last, t);
        p = le;
    }
    if (!strncmp(last, "rts", 3) || !strncmp(last, "rte", 3) || !strncmp(last, "rtr", 3)) return 0;
    if (!strncmp(last, "bra", 3) || !strncmp(last, "jmp", 3)) return 0;
    return 1;
}

static const char *const m68k_builtin[] = { "rt_exit", "rt_bsp", "rt_sp0", NULL };
static const AsmSyntax m68k_syntax = { "dc.b", "dc.l", "dc.b", m68k_builtin, falls_through, "even", 0, NULL, NULL };

static int m68k_generate(Program *p, Analysis *an, Buf *out)
{
    M m;
    int i;
    const char *const *l;
    Buf head = { 0 };
    memset(&m, 0, sizeof m);
    m.b.p = p;
    m.b.an = an;
    m.b.syn = &m68k_syntax;
    m.b.vops = &m68k_vops;
    m.b.out = &m.b.o;
    for (i = 0; i < an->code.n; i++) gen_word(&m, an->code.a[i]);
    buf_puts(&m.b.o, "\n; ======== data ========\n");
    gen_data(&m.b);
    gen_strings(&m.b);
    gen_runtime(&m.b);

    if (p->org) buf_printf(&head, "; Generated by pkforth " PKFORTH_VERSION ". Motorola's syntax: pkforth -o file.bin assembles it.\n");
    else buf_printf(&head, "; Generated by pkforth " PKFORTH_VERSION ". Motorola's syntax, at 0 with its relocations:\n"
                    ";   pkforth --target %s file.asm -o file.9xz assembles and packs it.\n", p->plat->name);
    buf_printf(&head, "; 68000: 32-bit cells. Data stack: TOS in D7, the rest at A6. Return stack: SP. Entry word: %s\n",
               p->entry->name);
    buf_printf(&head, "; Target: %s\n\n", p->plat->desc);
    if (p->plat->include) buf_printf(&head, "        include \"%s\"\n", p->plat->include);
    buf_printf(&head, "        org     $%X\n", p->org);
    if (p->plat->head) for (l = p->plat->head; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "\n");
    buf_puts(&head, "; ======== start: set up the stacks, run the entry word, return ========\n");
    buf_puts(&head, "forth_start:\n");
    buf_puts(&head, "        move.l  sp,rt_bsp               ; the caller's stack\n");
    for (l = p->plat->start; *l; l++) buf_printf(&head, "%s\n", *l);
    if (gen_names(&m.b, "rt_sp0")) buf_puts(&head, "        move.l  a6,rt_sp0               ; the empty data stack\n");
    buf_puts(&head, "        moveq   #0,d7                   ; the cell under it, in D7\n");
    buf_printf(&head, "        jsr     %s\n", gen_word_label(&m.b, p->entry));
    buf_puts(&head, "rt_exit:\n");
    buf_puts(&head, "        move.l  rt_bsp,sp\n");
    for (l = p->plat->exit; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        rts\n");
    buf_puts(&head, "rt_bsp: dc.l    0\n");
    if (gen_names(&m.b, "rt_sp0")) buf_puts(&head, "rt_sp0: dc.l    0\n");

    buf_puts(out, head.s);
    buf_puts(out, m.b.o.s ? m.b.o.s : "");
    buf_puts(out, "\nforth_end:\n");
    buf_free(&head);
    return g_errors ? 1 : 0;
}

const Target target_m68k = { "m68k", m68k_generate };
