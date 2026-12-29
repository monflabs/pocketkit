/* vgen.c - the optimising code generator's engine, for any processor (gen.h, VOps): the
 * virtual stack's items moved between registers and memory, the stack layouts at labels,
 * constant folding, the stack operations, and the walk over a word's IR. The instructions
 * are the processor's (g->vops); its specialised operations (+ with a constant, @ at a known
 * address, a comparison straight into a branch...) are in its back end, built on these. */
#include "gen.h"
#include <string.h>
#include <stdlib.h>

#define OPS (g->vops)

/* ---------------------------------------------------------------- registers and memory */

int vg_free_reg(Gen *g, int avoid)
{
    return vs_free_reg(OPS->order, OPS->norder, avoid | g->reserved);
}

int vg_get_free(Gen *g, int avoid, int keep)
{
    int f = vg_free_reg(g, avoid);
    while (f < 0 && nvs > keep) {
        vg_spill_bottom(g);
        f = vg_free_reg(g, avoid);
    }
    return f;
}

void vg_spill_bottom(Gen *g)
{
    Item it = vs[0];
    int i;
    if (it.kind == IT_COND) { vg_materialize(g); it = vs[0]; }
    for (i = 1; i < nvs; i++) vs[i - 1] = vs[i];
    nvs--;
    if (it.kind == IT_REG) OPS->push(g, it.r);
    else OPS->push_const(g, it.v, vg_free_reg(g, 0));
}

int vg_fill(Gen *g, int k)
{
    if (k > VS_MAX - 1) return 0;
    while (nvs < k) {
        int f = vg_free_reg(g, 0), i;
        if (f < 0) return 0;
        OPS->pop(g, f);
        for (i = nvs; i > 0; i--) vs[i] = vs[i - 1];
        vs[0].kind = IT_REG;
        vs[0].r = f;
        nvs++;
    }
    return 1;
}

void vg_materialize(Gen *g)
{
    const char *cc;
    int r;
    if (!nvs || top(0)->kind != IT_COND) return;
    cc = top(0)->cc;
    vdrop();
    g->flags_live++;                    /* spilling must leave the flags alone */
    r = vg_get_free(g, 0, 0);
    g->flags_live--;
    OPS->cond_to_reg(g, cc, r);
    vpush_reg(r);
}

/* A reserved register (a loop's index) may hold an item, a copy of the index that costs nothing;
 * it is read there and never changed: neither exchanged nor owned. */
static int is_reserved(Gen *g, int r) { return g->reserved >> r & 1; }

/* every item in register a now in b */
static void rename_reg(int a, int b)
{
    int i;
    for (i = 0; i < nvs; i++) if (vs[i].kind == IT_REG && vs[i].r == a) vs[i].r = b;
}

/* While conform() makes a layout of k items, it places them from the deepest up: an item
 * deeper than d that it has already put in its register r must stay there. */
static int placing_k;
static const int *placing_r;                    /* the registers of the layout */
static int placed_in(int d, int r)
{
    int e;
    for (e = d + 1; e < placing_k && e < nvs; e++)
        if (top(e)->kind == IT_REG && top(e)->r == r && placing_r[e] == r) return 1;
    return 0;
}

/* how many items must stay in registers while the item at depth d gets one: it and those above it,
 * two at least (the other operand) */
static int keep(Gen *g, int d) { return OPS->keep_below ? d + 2 : d + 1 > 2 ? d + 1 : 2; }

int vg_to_reg(Gen *g, int d, int r)
{
    Item *it = top(d);
    if (it->kind == IT_COND) return 0;
    if (it->kind == IT_REG && it->r == r) return 1;
    if (refs(r)) {
        int s = it->kind == IT_REG ? it->r : -1, f, i;
        /* an exchange moves every item of both registers: not when a deeper item shares s */
        if (s >= 0 && !is_reserved(g, s) && !placed_in(d, s) && OPS->xchg && OPS->xchg(g, r, s)) {
            for (i = 0; i < nvs; i++)
                if (vs[i].kind == IT_REG) {
                    if (vs[i].r == r) vs[i].r = s;
                    else if (vs[i].r == s) vs[i].r = r;
                }
            return 1;
        }
        f = vg_get_free(g, (1 << r) | (s >= 0 ? 1 << s : 0), keep(g, d));
        it = top(d);
        if (refs(r)) {                          /* still occupied after spilling */
            if (f < 0) return 0;
            OPS->mov(g, f, r);
            rename_reg(r, f);
            it = top(d);
        }
    }
    if (it->kind == IT_REG) {
        int s = it->r;
        if (!(refs(s) == 1 && !is_reserved(g, s) && OPS->xchg && OPS->xchg(g, r, s))) OPS->mov(g, r, s);
    } else OPS->ld_const(g, r, it->v);
    it->kind = IT_REG;
    it->r = r;
    return 1;
}

int vg_own(Gen *g, int d, int r)
{
    int f, i;
    if (!vg_to_reg(g, d, r)) return 0;
    if (refs(r) == 1) return 1;
    f = vg_get_free(g, 1 << r, keep(g, d));
    if (f < 0) return 0;
    OPS->mov(g, f, r);
    for (i = 0; i < nvs; i++)
        if (i != nvs - 1 - d && vs[i].kind == IT_REG && vs[i].r == r) vs[i].r = f;
    return 1;
}

int vg_own_any(Gen *g, int d)
{
    Item *it = top(d);
    int r;
    if (it->kind == IT_REG && !is_reserved(g, it->r))
        return vg_own(g, d, it->r) ? top(d)->r : -1;    /* top(d): spilling shifts vs */
    if (it->kind == IT_COND) return -1;
    r = vg_get_free(g, 0, d + 1);
    if (r < 0) return -1;
    return vg_own(g, d, r) ? top(d)->r : -1;
}

void vg_flush(Gen *g)
{
    vg_materialize(g);
    if (nvs == 0) { OPS->pop(g, OPS->tos); vpush_reg(OPS->tos); return; }
    while (nvs > 1) vg_spill_bottom(g);
    vg_to_reg(g, 0, OPS->tos);
}

/* ---------------------------------------------------------------- stack layouts at labels
 * Every label has one layout, fixed by whichever path reaches it first (falling into it or a
 * branch to it): k = 0 (the whole stack in memory), k = 1 (the TOS in vops->tos) or k = 2 (and
 * the next item in vops->second), the rest in memory. A first path with nothing in registers
 * keeps k = 0. Loop starts in ll.zero (the body never uses the items that were on the stack
 * when the loop began, and makes no call) use k = 0, so that the loop has all registers: the
 * TOS is pushed once before the loop instead of being moved around on every iteration. Every
 * other path is made to match before it reaches the label; the processor's moves must leave
 * the flags of a conditional branch alone. Labels in ll.force1 always use k = 1: the loop
 * labels of +LOOP, and loop starts whose body calls a word (k = 2 would cost a push and pop of
 * the second register on every iteration). */

/* the register of the item at depth d in a layout */
static int lay_reg(Gen *g, int d) { return d == 0 ? OPS->tos : d == 1 ? OPS->second : OPS->more[d - 2]; }

static void conform(Gen *g, const Layout *y)
{
    Loc l = { NULL, 0, 0 };
    int d;
    vg_materialize(g);
    while (nvs > y->k) vg_spill_bottom(g);
    if (!vg_fill(g, y->k)) diag_fatal(l, "internal: layout fill");
    placing_k = y->k;
    placing_r = y->r;
    for (d = y->k - 1; d >= 0; d--)
        if (!vg_to_reg(g, d, y->r[d])) diag_fatal(l, "internal: layout, item %d", d);
    placing_k = 0;
    for (d = 0; d < y->k; d++)
        if (top(d)->kind != IT_REG || top(d)->r != y->r[d]) diag_fatal(l, "internal: layout mismatch");
}

/* the registers of a layout of k items: at a label that is no loop start, those where the first
 * path has them, when they are registers that layouts use and hold one item each */
static void layout_regs(Gen *g, Layout *y, int as_they_are)
{
    int n = 2 + (OPS->nmore && !(g->reserved & (1 << OPS->more[0])) ? OPS->nmore : 0), d, e, used = 0;
    for (d = 0; d < y->k; d++) y->r[d] = -1;
    for (d = 0; as_they_are && d < y->k && d < nvs; d++) {
        if (top(d)->kind != IT_REG || is_reserved(g, top(d)->r) || used >> top(d)->r & 1) continue;
        for (e = 0; e < n && lay_reg(g, e) != top(d)->r; e++) ;
        if (e < n) { y->r[d] = top(d)->r; used |= 1 << top(d)->r; }
    }
    for (d = 0; d < y->k; d++) {
        if (y->r[d] >= 0) continue;
        e = d;
        if (used >> lay_reg(g, e) & 1) for (e = 0; used >> lay_reg(g, e) & 1; e++) ;
        y->r[d] = lay_reg(g, e);
        used |= 1 << y->r[d];
    }
}

/* the layout of label L, from what the loops do (loop_labels) and, at another label, from the items
 * the first path has. More of them stay in registers when the processor has registers for them
 * (VOps.more): at a loop start whose body uses them (filled once before the loop), and at another
 * label those that the first path has in registers (the labels of an IF in such a loop). */
static void choose_layout(Gen *g, int L)
{
    int k = g->ll.force1[L] || g->ll.one[L] ? 1 : g->ll.zero[L] ? 0 : (g->ll.loop[L] || nvs >= 2) ? 2 : nvs;
    if (k == 2 && OPS->nmore && !(g->reserved & (1 << OPS->more[0]))) {
        int want = 2 + OPS->nmore, d;
        if (g->ll.loop[L]) {
            if (g->ll.deep[L] < want) want = g->ll.deep[L];
        } else {
            for (d = 2; d < want && d < nvs && vs[nvs - 1 - d].kind == IT_REG; d++) ;
            want = d;
        }
        if (want > 2) k = want;
    }
    if (g->lay_want && g->lay_want[L]) k = g->lay_want[L] == LAY_NONE ? 0 : g->lay_want[L] == LAY_SWAPPED ? 2 : 1;
    if (g->ll.late[L] && g->late_k && g->late_k[L] && k > g->late_k[L] - 1) k = g->late_k[L] - 1;
    g->lay[L].set = 1;
    g->lay[L].k = k;
    layout_regs(g, &g->lay[L], OPS->free_layouts == 1 && !g->dead && !g->ll.loop[L] && !g->ll.one[L] && !g->ll.zero[L] && !g->ll.force1[L]);
    if (g->lay_want && g->lay_want[L] >= LAY_TOS2 && k) {
        g->lay[L].r[0] = OPS->second;
        if (k > 1) g->lay[L].r[1] = OPS->tos;
    }
}

void vg_to_label(Gen *g, int L)
{
    Layout *y = &g->lay[L];
    if (!y->set) {
        vg_materialize(g);
        if (g->ll.single[L] && (OPS->free_layouts == 1 || (OPS->free_layouts && !g->p->opt_size) || !nvs || top(0)->kind != IT_REG || top(0)->r == OPS->tos)) {
            y->set = y->exact = 1;
            y->n = nvs;
            memcpy(y->items, vs, sizeof vs);
            return;
        }
        choose_layout(g, L);
    }
    if (!y->exact) conform(g, y);
}

/* Falling into label L after an unconditional jump: take its layout as it is. */
static void adopt_label(Gen *g, int L)
{
    Layout *y = &g->lay[L];
    int d;
    if (y->exact) { nvs = y->n; memcpy(vs, y->items, sizeof vs); return; }
    if (!y->set) {
        if (g->ll.late[L] || (g->lay_want && g->lay_want[L])) choose_layout(g, L);
        else { y->set = y->k = 1; y->r[0] = OPS->tos; }
    }
    nvs = 0;
    for (d = y->k - 1; d >= 0; d--) vpush_reg(y->r[d]);
}

/* ---------------------------------------------------------------- operations on items */

int vg_fold(Prim p)
{
    Value r;
    if (nvs < 1 || top(0)->kind != IT_CONST) return 0;
    if (nvs >= 2 && top(1)->kind == IT_CONST && fold2(p, top(1)->v, top(0)->v, &r)) {
        vdrop(); vdrop(); vpush_const(r); return 1;
    }
    if (fold1(p, top(0)->v, &r)) { vdrop(); vpush_const(r); return 1; }
    return 0;
}

int vg_stackop(Gen *g, Prim p)
{
    Item a, b, c;
    int need = p == P_DUP || p == P_DROP ? 1 : p == P_ROT || p == P_MROT ? 3 : p == P_TWODUP || p == P_TWODROP || p == P_SWAP || p == P_OVER || p == P_TUCK || p == P_NIP ? 2 : 0;
    if (!need) return 0;
    vg_materialize(g);
    if (p == P_DROP || p == P_TWODROP || p == P_NIP) {
        int n = p == P_TWODROP ? 2 : 1, i;
        for (i = 0; i < n; i++) {
            if (p == P_NIP) {
                if (nvs >= 2) { vs[nvs - 2] = vs[nvs - 1]; vdrop(); continue; }
                if (nvs == 1) { OPS->drop_mem(g); continue; }
                if (!vg_fill(g, 2)) return 0;
                vs[nvs - 2] = vs[nvs - 1]; vdrop();
                continue;
            }
            if (nvs) { vdrop(); continue; }
            OPS->drop_mem(g);
        }
        return 1;
    }
    if (!vg_fill(g, need)) return 0;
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

int vg_dtest(Gen *g, Prim *p)
{
    int c0, c1;
    if (!vg_fill(g, 2)) return 0;
    c0 = top(0)->kind == IT_CONST; c1 = top(1)->kind == IT_CONST;
    if ((c0 && top(0)->v.sym) || (c1 && top(1)->v.sym)) return 0;
    if (*p == P_DZLT) { vs[nvs - 2] = vs[nvs - 1]; vdrop(); *p = P_ZLT; }
    else {
        if (!c0 && !c1) return 2;
        if (!c0) { Item t = vs[nvs - 1]; vs[nvs - 1] = vs[nvs - 2]; vs[nvs - 2] = t; }
        if (cell_of(top(0)->v.n)) { vdrop(); vdrop(); vpush_const(val_num(0)); return 3; }
        vdrop();
        *p = P_ZEQ;
    }
    return vg_fold(*p) ? 3 : 1;
}

/* ---------------------------------------------------------------- IR ops */

/* I_0BRANCH: on a condition item, on a constant (a jump or nothing), else a test of the TOS */
static void ir_0branch(Gen *g, Ir *x)
{
    const char *cc = OPS->zero_cc;
    if (!vg_fill(g, 1)) vg_flush(g);
    if (top(0)->kind == IT_COND) { cc = OPS->inv_cc(top(0)->cc); vdrop(); }
    else if (top(0)->kind == IT_CONST) {
        int zero = !top(0)->v.sym && !top(0)->v.n;
        vdrop();
        if (zero) { vg_to_label(g, x->a); OPS->jump(g, NULL, x->a); g->dead = 1; }
        return;
    } else if (!OPS->test_zero(g)) { vg_flush(g); OPS->test_zero(g); }
    if (g->ll.late[x->a] && g->late_k && !g->late_k[x->a]) {
        g->late_k[x->a] = (signed char)(nvs + 1);
        if (g->lay[x->a].k > nvs) g->late_again = 1;
    }
    g->flags_live++;
    vg_to_label(g, x->a);
    g->flags_live--;
    OPS->jump(g, cc, x->a);
}

/* CALL ; EXIT at i can be a jump: never for a CODE block, which is no word */
static int tail(Gen *g, Def *d, int i)
{
    if (d->code.a[i].op == I_CALL && d->code.a[i].w->kind == W_CODE) return 0;
    return OPS->tail_ok(g, d, i);
}

/* An operation right before a call, a return, or a 2@ that is like a call: the items under its operands go to memory now, as
 * they must anyway. The operation then finds its operands alone in their registers and works in
 * them, where it would copy one and exchange it with the TOS afterwards. */
static void spill_early(Gen *g, Def *d, int i)
{
    int p = d->code.a[i].a, n, j;
    switch (p) {
    case P_INC: case P_DEC: case P_INC2: case P_DEC2: case P_CELLPLUS: case P_CHARPLUS: case P_TWOSTAR: case P_CELLS:
    case P_TWOSLASH: case P_NEGATE: case P_INVERT: case P_ABS: case P_FETCH: case P_CFETCH: n = 1; break;
    case P_PLUS: case P_MINUS: case P_AND: case P_OR: case P_XOR: case P_LSHIFT: case P_RSHIFT: n = 2; break;
    default: return;
    }
    if (OPS->keep_below && (p == P_FETCH || p == P_CFETCH)) return;
    for (j = i + 1; j < d->code.n && d->code.a[j].op == I_NOP; j++) ;
    if (j == d->code.n) return;
    if (d->code.a[j].op != I_CALL && d->code.a[j].op != I_EXIT && !(d->code.a[j].op == I_PRIM && d->code.a[j].a == P_TWOFETCH && !OPS->own_2fetch)) return;
    if (nvs && top(0)->kind == IT_COND) return;
    if (OPS->mem_operands ? nvs < n : !vg_fill(g, n)) return;
    while (nvs > n) vg_spill_bottom(g);
}

/* The code of the IR op at i; ops after it that it also took are counted in g->skip_ops. */
static void vg_ir(Gen *g, Def *d, int i)
{
    Ir *x = &d->code.a[i];
    g->skip_ops = 0;
    if (OPS->op_start) OPS->op_start(g, d, i);
    if (x->op == I_PRIM) spill_early(g, d, i);
    switch (x->op) {
    case I_LIT:
        vg_materialize(g);
        if (nvs >= VS_MAX - 1) vg_spill_bottom(g);
        vpush_const(x->v);
        break;
    case I_SLIT:
        vg_materialize(g);
        while (nvs >= VS_MAX - 2) vg_spill_bottom(g);
        vpush_const(x->v);
        vpush_const(val_num(x->b));
        break;
    case I_CALL:
        vg_flush(g);
        if (x->w->kind == W_CODE) {
            /* the stack as between words; the block's lines go in place of this line once the
               peephole passes are done (gen_code_blocks), so that none of them is changed */
            buf_printf(g->out, "        %s%d\n", MARK_CODE, x->w->code_id);
        } else if (tail(g, d, i)) {
            buf_printf(g->out, MARK_TAIL "%s\n", gen_word_label(g, x->w));
            g->dead = 1;
        } else OPS->call(g, x->w);
        nvs = 0;
        vpush_reg(OPS->tos);
        break;
    case I_LABEL:
        if (g->dead) adopt_label(g, x->a); else vg_to_label(g, x->a);
        g->dead = 0;
        gen_lab(g, "%s__%d", g->wl, x->a);
        break;
    case I_BRANCH:
        vg_to_label(g, x->a);
        OPS->jump(g, NULL, x->a);
        g->dead = 1;
        break;
    case I_0BRANCH: ir_0branch(g, x); break;
    case I_LEAVE: vg_to_label(g, x->c); OPS->jump(g, NULL, x->c); g->dead = 1; break;
    case I_UNLOOP: case I_NOP: break;
    case I_EXIT:
        vg_flush(g);
        buf_puts(g->out, MARK_EXIT "\n");
        g->dead = 1;
        break;
    case I_BREAK:
        vg_materialize(g);
        {   /* the machine's BREAK test (platform.c) */
            const char *const *l;
            for (l = g->p->plat->brk; l && *l; l++) { buf_puts(g->out, *l); buf_putc(g->out, '\n'); }
        }
        break;
    default:
        OPS->ir(g, d, i);
        break;
    }
}

void vg_body(Gen *g, Def *d, Buf *body)
{
    int i;
    g->late_again = 0;
    g->lay = xcalloc((size_t)d->nlabels + 1, sizeof(Layout));
    g->dead = 0;
    loop_labels(d, &g->ll);
    nvs = 0;
    vpush_reg(OPS->tos);
    g->out = body;
    gen_notes_reset();
    gen_source_start(g);
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        Buf snip = { 0 };
        int k;
        if (x->op != I_LABEL && x->op != I_EXIT && x->op != I_NOP) gen_source_comment(g, x);
        gen_code_note(g, x);
        if (tail(g, d, i)) gen_code_note(g, &d->code.a[i + 1]);
        g->out = &snip;
        vg_ir(g, d, i);
        g->out = body;
        for (k = 1; k <= g->skip_ops; k++) gen_code_note(g, &d->code.a[i + k]);
        if (snip.n) {                               /* code was emitted: the words behind it first */
            gen_source_flush(g, body, x->in);
            gen_code_note_flush(body);
            buf_puts(body, snip.s);
        }
        buf_free(&snip);
        i += g->skip_ops;
        if (tail(g, d, i)) i++;
    }
    if (gen_notes_pending()) gen_code_note_flush(body);     /* words that produced no code at all */
    gen_source_end(body);
    free(g->lay);
    g->lay = NULL;
    loop_labels_free(&g->ll);
}
