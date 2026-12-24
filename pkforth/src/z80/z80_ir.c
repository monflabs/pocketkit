/* z80_ir.c - Z80 code generation: the IR ops (gen_ir), the choice of a primitive's
 * specialised code (v_prim), DO loops with the index in BC or counting down, tail calls, and
 * the stack layouts at labels. */
#include "z80.h"



/* Move the top item into BC (loop index, >R value); other items in BC move away first. */
static void to_bc(G *g)
{
    Item *t;
    int i, others = 0;
    materialize(g);
    if (!fill(g, 1)) { flush(g); }
    for (i = 0; i < nvs - 1; i++) if (vs[i].kind == IT_REG && vs[i].r == R_BC) others = 1;
    if (others) {
        int f = get_free(g, 1 << R_BC, 2);
        if (f < 0) { flush(g); }            /* everything in HL and memory now */
        else {
            ins(g, "ld      %s, b", rh[f]); ins(g, "ld      %s, c", rl[f]);
            for (i = 0; i < nvs - 1; i++) if (vs[i].kind == IT_REG && vs[i].r == R_BC) vs[i].r = f;
        }
    }
    t = top(0);
    if (t->kind == IT_CONST) ins(g, "ld      bc, %s", val_expr(g, t->v));
    else if (t->r != R_BC) { ins(g, "ld      b, %s", rh[t->r]); ins(g, "ld      c, %s", rl[t->r]); }
    vdrop();
}

/* Push a copy of BC (I, R@, R>) on the virtual stack. */
static void copy_from_bc(G *g)
{
    int f;
    materialize(g);
    f = get_free(g, 0, 0);
    if (f < 0 || nvs >= VS_MAX - 1) { flush(g); ins(g, "push    hl"); ins(g, "ld      h, b"); ins(g, "ld      l, c"); return; }
    ins(g, "ld      %s, b", rh[f]); ins(g, "ld      %s, c", rl[f]);
    vpush_reg(f);
}

/* DO / ?DO of a loop that does not read I: BC = limit - index, counted down to 0.
 * Returns 0 (nothing emitted) when the operands do not allow it. */
static int gen_countdown_do(G *g, Ir *x, LoopInfo *li)
{
    Item *lim = top(1), *idx = top(0);
    int i, others = 0;
    if (lim->kind == IT_CONST && idx->kind == IT_CONST && x->b && !((lim->v.n - idx->v.n) & 0xFFFF))
        return 0;                                   /* ?DO that never runs: the general code */
    /* move items below the two operands out of BC */
    for (i = 0; i < nvs - 2; i++) if (vs[i].kind == IT_REG && vs[i].r == R_BC) others = 1;
    if (others) {
        int f = get_free(g, (1 << R_BC) | (lim->kind == IT_REG ? 1 << lim->r : 0) | (idx->kind == IT_REG ? 1 << idx->r : 0), 3);
        lim = top(1); idx = top(0);                 /* spilling shifts the items */
        for (others = 0, i = 0; i < nvs - 2; i++) if (vs[i].kind == IT_REG && vs[i].r == R_BC) others = 1;
        if (others) {
            if (f < 0) return 0;
            ins(g, "ld      %s, b", rh[f]); ins(g, "ld      %s, c", rl[f]);
            for (i = 0; i < nvs - 2; i++) if (vs[i].kind == IT_REG && vs[i].r == R_BC) vs[i].r = f;
        }
    }
    if (lim->kind == IT_CONST && idx->kind == IT_CONST) {
        int n = (lim->v.n - idx->v.n) & 0xFFFF;
        vdrop(); vdrop();
        if (n >= 1 && n <= 256) { li->b_only = 1; ins(g, "ld      b, %d", n & 255); }
        else ins(g, "ld      bc, %d", n);
        g->reserved |= 1 << R_BC;
        return 1;
    }
    /* BC = lim - idx, byte by byte (each source byte is read before it is overwritten) */
    if (idx->kind == IT_CONST && !(idx->v.n & 0xFFFF)) {          /* from 0: the count is the limit */
        if (lim->r != R_BC) { ins(g, "ld      b, %s", rh[lim->r]); ins(g, "ld      c, %s", rl[lim->r]); }
    } else {
    if (lim->kind == IT_CONST) ins(g, "ld      a, %d", lim->v.n & 255); else ins(g, "ld      a, %s", rl[lim->r]);
    if (idx->kind == IT_CONST) ins(g, "sub     %d", idx->v.n & 255); else ins(g, "sub     %s", rl[idx->r]);
    ins(g, "ld      c, a");
    if (lim->kind == IT_CONST) ins(g, "ld      a, %d", (lim->v.n >> 8) & 255);
    else ins(g, "ld      a, %s", lim->r == R_BC ? "b" : rh[lim->r]);
    if (idx->kind == IT_CONST) ins(g, "sbc     a, %d", (idx->v.n >> 8) & 255);
    else ins(g, "sbc     a, %s", rh[idx->r]);
    ins(g, "ld      b, a");
    }
    vdrop(); vdrop();
    g->reserved |= 1 << R_BC;
    if (x->b) { to_label(g, x->c); ins(g, "ld      a, b"); ins(g, "or      c"); ins(g, "jp      z, %s__%d", g->b.wl, x->c); }
    return 1;
}

/* CALL w ; EXIT can become a jump: not with a return-stack frame to free, and in a C_KEEP
 * word only when the return address is on top then (w leaves the depth unchanged). */
int tail_ok(G *g, Def *d, int i)
{
    Word *w;
    if (i + 1 >= d->code.n || d->code.a[i].op != I_CALL || d->code.a[i + 1].op != I_EXIT) return 0;
    if (g->cls == C_RSTACK) return 0;
    w = d->code.a[i].w;
    if (g->cls == C_KEEP) return stack_effect_known(w) && w->fx_net == 0;
    return 1;
}

/* ---- stack layouts at labels ----
 * Every label has one layout, fixed by whichever reaches it first (falling into it or a
 * branch to it): k = 0 (the whole stack in memory, HL free), k = 1 (TOS in HL) or k = 2
 * (TOS in HL, the next item in DE), the rest in memory. A first path with nothing in
 * registers keeps k = 0. Loop starts in ll.zero (the body never uses the items that were
 * on the stack when the loop began, and makes no call) use k = 0, so that the loop has
 * all registers: the item in HL is pushed once before the loop instead of being moved
 * around on every iteration. Every other path is made to match before it reaches the label. The moves
 * use ld / ex / push / pop only, so the flags of a conditional branch survive.
 * Labels in ll.force1 always use k = 1: the loop labels of +LOOP, and loop starts
 * whose body calls a word (k = 2 would cost a push and pop of DE on every iteration). */

static void conform_k(G *g, int k)
{
    Loc l = { NULL, 0, 0 };
    materialize(g);
    while (nvs > k) spill_bottom(g);
    if (!fill(g, k)) diag_fatal(l, "internal: z80 layout fill");
    if (k >= 2 && !to_reg(g, 1, R_DE)) diag_fatal(l, "internal: z80 layout DE");
    if (k >= 1 && !to_reg(g, 0, R_HL)) diag_fatal(l, "internal: z80 layout HL");
    if ((k >= 1 && (top(0)->kind != IT_REG || top(0)->r != R_HL))
        || (k >= 2 && (top(1)->kind != IT_REG || top(1)->r != R_DE)))
        diag_fatal(l, "internal: z80 layout mismatch");
}

/* Make the virtual stack match label L (fixing its layout if this is the first path). */
void to_label(G *g, int L)
{
    if (!g->lay[L].set) {
        materialize(g);
        g->lay[L].set = 1;
        g->lay[L].k = g->ll.force1[L] || g->ll.one[L] ? 1 : g->ll.zero[L] ? 0 : (g->ll.loop[L] || nvs >= 2) ? 2 : nvs;
    }
    conform_k(g, g->lay[L].k);
}

void setup_layouts(G *g, Def *d)
{
    g->lay = xcalloc((size_t)d->nlabels + 1, sizeof(Layout));
    g->dead = 0;
    loop_labels(d, &g->ll);
}

/* Falling into label L after an unconditional jump: take its layout as it is. */
static void adopt_label(G *g, int L)
{
    if (!g->lay[L].set) { g->lay[L].set = 1; g->lay[L].k = 1; }
    nvs = 0;
    if (g->lay[L].k >= 2) vpush_reg(R_DE);
    if (g->lay[L].k >= 1) vpush_reg(R_HL);
}

/* C@ followed by a byte test: the byte goes to A and is compared there, the result stays
 * in the flags. Handles  C@ n = / <> / < / > / U< / U>  (0 <= n <= 255),  C@ 0= / 0<>,
 * and C@ IF. Returns 1 when done (skip_ops set). */
static int v_cfetch_test(G *g, Def *d, int i)
{
    Ir *n1 = i + 1 < d->code.n ? &d->code.a[i + 1] : NULL, *n2 = i + 2 < d->code.n ? &d->code.a[i + 2] : NULL;
    const char *cc = NULL, *ins_cmp = NULL;
    int k = 0, used = 0;
    Item *t;
    if (!n1) return 0;
    if (n1->op == I_LIT && !n1->v.sym && n2 && n2->op == I_PRIM) {
        k = cell_of(n1->v.n);
        if (k >= 0 && k <= 255) {
            used = 2;
            switch (n2->a) {
            case P_EQ: cc = "z"; ins_cmp = "cp"; break;
            case P_NE: cc = "nz"; ins_cmp = "cp"; break;
            case P_LT: case P_ULT: cc = "c"; ins_cmp = "cp"; break;            /* both 0..255 */
            case P_GT: case P_UGT: if (k < 255) { cc = "nc"; ins_cmp = "cp"; k++; } break;
            default: break;
            }
        }
    } else if (n1->op == I_PRIM && (n1->a == P_ZEQ || n1->a == P_ZNE)) {
        used = 1; cc = n1->a == P_ZEQ ? "z" : "nz"; ins_cmp = "or";
    } else if (n1->op == I_0BRANCH) {
        used = 0; cc = "nz"; ins_cmp = "or";
    }
    if (!cc) return 0;
    materialize(g);
    if (!fill(g, 1)) return 0;
    t = top(0);
    if (t->kind == IT_CONST) ins(g, "ld      a, (%s)", val_expr(g, t->v));
    else ins(g, "ld      a, (%s)", rn[t->r]);
    vdrop();
    if (!strcmp(ins_cmp, "or")) ins(g, "or      a"); else cp_byte(g, k);
    vpush_cond(cc);
    g->skip_ops = used;
    return 1;
}


/* A primitive on the virtual stack, or its generic code. */
static void v_or_gen(G *g, Prim p, Loc loc)
{
    if (!v_prim(g, p)) {
        bc_generic_check(g, p);
        flush(g);
        gen_prim(g, p, loc);
        nvs = 0;
        vpush_reg(R_HL);
    }
}

/* The code of primitive p specialised for the virtual stack: constants folded, else the
 * operation for its operands (z80_arith.c, z80_mem.c). 0 if there is none: gen_prim then. */
int v_prim(G *g, Prim p)
{
    /* a pending flag can only be consumed by these; everything else needs a value */
    if (p != P_ZEQ && p != P_ZNE && p != P_INVERT && p != P_DROP) materialize(g);
    /* constant operands (after inlining): fold */
    if (nvs >= 1 && top(0)->kind == IT_CONST) {
        Value r;
        if (nvs >= 2 && top(1)->kind == IT_CONST && fold2(p, top(1)->v, top(0)->v, &r)) {
            vdrop(); vdrop(); vpush_const(r); return 1;
        }
        if (fold1(p, top(0)->v, &r)) { vdrop(); vpush_const(r); return 1; }
    }
    switch (p) {
    case P_DUP: case P_DROP: case P_SWAP: case P_OVER: case P_NIP: case P_TUCK: case P_ROT:
    case P_MROT: case P_TWODUP: case P_TWODROP:
        return v_stackop(g, p);
    case P_PLUS: return v_add(g, 0);
    case P_MINUS: return v_add(g, 1);
    case P_AND: return v_logic(g, "and", p);
    case P_OR: return v_logic(g, "or", p);
    case P_XOR: return v_logic(g, "xor", p);
    case P_STAR: return v_star(g);
    case P_SLASH: case P_MOD: case P_SLMOD: return v_div(g, p);
    case P_EQ: case P_NE: case P_LT: case P_GT: case P_ULT: case P_UGT: case P_ZEQ: case P_ZNE: case P_ZLT:
        return v_compare(g, p);
    case P_DZEQ:
        materialize(g);
        if (!fill(g, 2) || top(0)->kind != IT_REG || top(1)->kind != IT_REG) return 0;
        ins(g, "ld      a, %s", rh[top(0)->r]); ins(g, "or      %s", rl[top(0)->r]);
        ins(g, "or      %s", rh[top(1)->r]); ins(g, "or      %s", rl[top(1)->r]);
        vdrop(); vdrop();
        vpush_cond("z");
        return 1;
    case P_INC: case P_DEC: case P_INC2: case P_DEC2: case P_CELLPLUS: case P_CHARPLUS: case P_CHARS:
    case P_ALIGNED: case P_TWOSTAR: case P_CELLS: case P_TWOSLASH: case P_NEGATE: case P_INVERT: case P_ABS:
        return v_unary(g, p);
    case P_FETCH: return v_fetch(g, 0);
    case P_CFETCH: return v_fetch(g, 1);
    case P_STORE: return v_store(g, 0);
    case P_CSTORE: return v_store(g, 1);
    case P_PSTORE: return v_plus_store(g);
    case P_EMIT: return v_emit(g);
    case P_TYPE: return v_type(g);
    case P_CR: case P_SPACE: case P_PAGE:
        materialize(g);
        ins(g, "ld      a, %s", p == P_CR ? "0Ah" : p == P_SPACE ? "' '" : "0Ch");
        ins(g, "call    rt_emit");
        return 1;
    case P_PAD: case P_TIB:
        materialize(g);
        if (nvs >= VS_MAX - 1) return 0;
        vpush_const(val_num(p == P_PAD ? g->b.p->plat->pad : g->b.p->plat->tib));
        return 1;
    case P_BASE:
        materialize(g);
        if (nvs >= VS_MAX - 1) return 0;
        vpush_const(val_addr(sym_rt(g->b.p, "rt_base"), 0));
        return 1;
    default:
        return 0;
    }
}

/* I_PRIM: a byte test after C@, a flag straight into a branch, else v_prim or the generic code */
static void ir_prim(G *g, Def *d, int i)
{
    Ir *x = &d->code.a[i];
    if (x->a == P_CFETCH && v_cfetch_test(g, d, i)) return;
    if ((x->a == P_OR || x->a == P_AND) && i + 1 < d->code.n && d->code.a[i + 1].op == I_0BRANCH
        && (v_flag_branch(g, d, i, (Prim)x->a) || v_logic_test(g, (Prim)x->a))) return;
    if (x->a == P_ZEQ && i + 1 < d->code.n && d->code.a[i + 1].op == I_0BRANCH && nvs && top(0)->kind == IT_COND) {
        top(0)->cc = inv_cc(top(0)->cc);
        return;
    }
    if (!v_prim(g, (Prim)x->a)) {
        bc_generic_check(g, (Prim)x->a);
        flush(g);
        gen_prim(g, (Prim)x->a, x->loc);
        nvs = 0;
        vpush_reg(R_HL);
    }
}

/* I_0BRANCH: on a condition item, on a constant (a jump or nothing), else a test of the TOS */
static void ir_0branch(G *g, Ir *x)
{
    const char *cc = "z";
    if (!fill(g, 1)) { flush(g); }
    if (top(0)->kind == IT_COND) { cc = inv_cc(top(0)->cc); vdrop(); }
    else if (top(0)->kind == IT_CONST) {
        int zero = !top(0)->v.sym && !top(0)->v.n;
        vdrop();
        if (zero) { to_label(g, x->a); ins(g, "jp      %s__%d", g->b.wl, x->a); g->dead = 1; }
        return;
    } else if (!v_test_zero(g)) { flush(g); v_test_zero(g); }
    to_label(g, x->a);
    ins(g, "jp      %s, %s__%d", cc, g->b.wl, x->a);
}

/* DO with the stack in its canonical state and both parameters in memory cells: when the
 * index and the limit are not in a form the faster code takes */
static void do_in_memory(G *g, Ir *x, LoopInfo *li)
{
    li->in_bc = li->countdown = 0;
    flush(g);
    ins(g, "pop     de");
    if (x->b) { ins(g, "or      a"); ins(g, "sbc     hl, de"); ins(g, "add     hl, de"); }
    cell_st(g, "hl", CELL_IDX, x->a);
    cell_st(g, "de", CELL_LIM, x->a);
    ins(g, "pop     hl");
    if (x->b) { to_label(g, x->c); ins(g, "jp      z, %s__%d", g->b.wl, x->c); }
}

/* ?DO's test, before the parameters are stored: Z = (index == limit). Returns 1 when the code
 * that follows must jump past the loop on Z, 0 when there is no test to make, -1 when the
 * loop never runs (equal constants: a jump past it, and both items are dropped). */
static int qdo_test(G *g, Ir *x, Item *lim, Item *idx)
{
    if (lim->kind == IT_CONST && idx->kind == IT_CONST) {   /* numbers, or addresses in one area */
        if (((lim->v.n - idx->v.n) & 0xFFFF) == 0) {
            vdrop(); vdrop();
            to_label(g, x->c);
            ins(g, "jp      %s__%d", g->b.wl, x->c);
            g->dead = 1;
            return -1;
        }
        return 0;
    } else {
        Item *rg = lim->kind == IT_REG ? lim : idx, *o = rg == lim ? idx : lim;
        int k = newlab(g);
        if (o->kind == IT_CONST && !o->v.sym && (o->v.n & 0xFFFF) == 0) {
            ins(g, "ld      a, %s", rh[rg->r]);
            ins(g, "or      %s", rl[rg->r]);
        } else {
            ins(g, "ld      a, %s", rl[rg->r]);
            if (o->kind == IT_REG) ins(g, "cp      %s", rl[o->r]);
            else if (o->v.sym) ins(g, "cp      (%s) & 255", val_expr(g, o->v));
            else cp_byte(g, o->v.n);
            ins(g, "jr      nz, %s__k%d", g->b.wl, k);
            ins(g, "ld      a, %s", rh[rg->r]);
            if (o->kind == IT_REG) ins(g, "cp      %s", rh[o->r]);
            else if (o->v.sym) ins(g, "cp      (%s) >> 8", val_expr(g, o->v));
            else cp_byte(g, o->v.n >> 8);
            klabel(g, k);
        }
        return 1;
    }
}

/* I_DO: the index and the limit, from the virtual stack, into BC, a countdown, or cells */
static void ir_do(G *g, Ir *x)
{
    LoopInfo *li = &g->loops[x->a];
    Item *lim, *idx;
    int jump = 0;
    li->lim_const = 0;
    materialize(g);
    if (li->ptr) {                          /* limit index -> base+limit*s base+index*s */
        int k;
        for (k = 0; k < 2; k++) {
            if (li->scale == 2) v_or_gen(g, P_TWOSTAR, x->loc);
            if (nvs >= VS_MAX - 1) spill_bottom(g);
            vpush_const(li->base);
            v_or_gen(g, P_PLUS, x->loc);
            v_or_gen(g, P_SWAP, x->loc);
        }
    }
    if (!fill(g, 2) || (x->b && !(li->ptr && li->in_bc) && top(0)->kind == IT_CONST && top(0)->v.sym)
        || (x->b && !(li->ptr && li->in_bc) && top(1)->kind == IT_CONST && top(1)->v.sym)
        || (x->b && top(0)->kind == IT_CONST && top(1)->kind == IT_CONST && top(0)->v.sym != top(1)->v.sym)) {
        do_in_memory(g, x, li);
        return;
    }
    lim = top(1); idx = top(0);
    if (li->countdown && !(lim->kind == IT_CONST && lim->v.sym) && !(idx->kind == IT_CONST && idx->v.sym)
        && (lim->kind != IT_CONST || idx->kind != IT_CONST || is_numc(lim))) {
        if (gen_countdown_do(g, x, li)) return;
    }
    li->countdown = 0;
    lim = top(1); idx = top(0);                 /* the attempt may have spilled items */
    if (x->b) {                                     /* ?DO: Z = (index == limit) */
        jump = qdo_test(g, x, lim, idx);
        if (jump < 0) return;
    }
    if (is_numc(lim) || (li->ptr && li->in_bc && lim->kind == IT_CONST)) { li->lim_const = 1; li->lim = lim->v; }
    if (li->in_bc) {
        /* the index goes to BC; other items using BC move away first */
        Item *t = top(0);
        int i2, others = 0;
        for (i2 = 0; i2 < nvs - 1; i2++) if (vs[i2].kind == IT_REG && vs[i2].r == R_BC) others = 1;
        if (others) {
            int f = get_free(g, 1 << R_BC, 2);
            if (f < 0) { li->in_bc = 0; goto memory_index; }
            ins(g, "ld      %s, b", rh[f]); ins(g, "ld      %s, c", rl[f]);
            for (i2 = 0; i2 < nvs - 1; i2++) if (vs[i2].kind == IT_REG && vs[i2].r == R_BC) vs[i2].r = f;
            t = top(0);
        }
        if (t->kind == IT_CONST) ins(g, "ld      bc, %s", val_expr(g, t->v));
        else if (t->r != R_BC) { ins(g, "ld      b, %s", rh[t->r]); ins(g, "ld      c, %s", rl[t->r]); }
        vdrop();
    } else {
memory_index:
        if (!v_cell_store(g, CELL_IDX, x->a)) { flush(g); ins(g, "; internal: DO"); return; }
    }
    if (li->lim_const) vdrop();
    else if (!v_cell_store(g, CELL_LIM, x->a)) { flush(g); return; }
    if (li->in_bc) g->reserved |= 1 << R_BC;
    if (jump) { to_label(g, x->c); ins(g, "jp      z, %s__%d", g->b.wl, x->c); }
}

/* LOOP's test, with the new index in BC: back to the loop's start while it differs from the
 * limit, a number, or the limit's cell in the frame (C_RSTACK) or next to the word. A constant
 * limit that is an address comes only with the index in BC, which ir_loop tests itself: ir_do
 * gives up BC only when HL and DE hold the top two items and BC an item below them, and an
 * address limit is a constant, in no register. */
static void loop_test_limit(G *g, Ir *x, LoopInfo *li)
{
    if (li->lim_const) {
        int n = li->lim.n & 0xFFFF;
        ins(g, "ld      a, c"); cp_byte(g, n); ins(g, "jp      nz, %s__%d", g->b.wl, x->b);
        ins(g, "ld      a, b"); cp_byte(g, n >> 8); ins(g, "jp      nz, %s__%d", g->b.wl, x->b);
    } else if (g->cls == C_RSTACK) {
        int o = cell_off(g, CELL_LIM, x->a);
        ins(g, "ld      ix, (rt_rp)");
        ins(g, "ld      a, (ix+%d)", o); ins(g, "cp      c"); ins(g, "jp      nz, %s__%d", g->b.wl, x->b);
        ins(g, "ld      a, (ix+%d)", o + 1); ins(g, "cp      b"); ins(g, "jp      nz, %s__%d", g->b.wl, x->b);
    } else {
        const char *ln = cell_name(g, CELL_LIM, x->a);
        ins(g, "ld      a, (%s)", ln); ins(g, "cp      c"); ins(g, "jp      nz, %s__%d", g->b.wl, x->b);
        ins(g, "ld      a, (%s+1)", ln); ins(g, "cp      b"); ins(g, "jp      nz, %s__%d", g->b.wl, x->b);
    }
}

/* I_LOOP: count down, or step the index (in BC or its cell) and test it */
static void ir_loop(G *g, Ir *x)
{
    LoopInfo *li = &g->loops[x->a];
    to_label(g, x->b);                  /* the loop code below uses only A and BC */
    if (li->countdown) {
        if (li->b_only) ins(g, "dec     b");
        else { ins(g, "dec     bc"); ins(g, "ld      a, b"); ins(g, "or      c"); }
        ins(g, "jp      nz, %s__%d", g->b.wl, x->b);
        g->reserved &= ~(1 << R_BC);
        return;
    }
    if (li->in_bc) {
        ins(g, "inc     bc");
        if (li->ptr && li->scale == 2) ins(g, "inc     bc");
        if (li->lim_const && li->lim.sym) {     /* an address: its bytes as assembler expressions */
            const char *e = val_expr(g, li->lim);
            ins(g, "ld      a, c"); ins(g, "cp      (%s) & 255", e); ins(g, "jp      nz, %s__%d", g->b.wl, x->b);
            e = val_expr(g, li->lim);
            ins(g, "ld      a, b"); ins(g, "cp      (%s) >> 8", e); ins(g, "jp      nz, %s__%d", g->b.wl, x->b);
        } else loop_test_limit(g, x, li);
        g->reserved &= ~(1 << R_BC);
        return;
    }
    cell_ld(g, "bc", CELL_IDX, x->a);
    ins(g, "inc     bc");
    if (li->ptr && li->scale == 2) ins(g, "inc     bc");
    cell_st(g, "bc", CELL_IDX, x->a);
    loop_test_limit(g, x, li);
}

/* I_PLOOP: +LOOP, with the index biased so that V tells the boundary was crossed */
static void ir_ploop(G *g, Ir *x)
{
    LoopInfo *li = &g->loops[x->a];
    flush(g);
    ins(g, "ex      de, hl");                                       /* DE = step, TOS at (SP) */
    cell_ld(g, "hl", CELL_IDX, x->a);
    if (li->lim_const) ins(g, "ld      bc, %s", val_expr(g, li->lim)); else cell_ld(g, "bc", CELL_LIM, x->a);
    ins(g, "or      a"); ins(g, "sbc     hl, bc");                  /* index - limit */
    ins(g, "ld      a, h"); ins(g, "xor     80h"); ins(g, "ld      h, a");   /* biased; CF = 0 */
    ins(g, "adc     hl, de");                                       /* V: the boundary was crossed */
    ins(g, "push    af");
    ins(g, "add     hl, bc");
    ins(g, "ld      a, h"); ins(g, "xor     80h"); ins(g, "ld      h, a");   /* new index */
    cell_st(g, "hl", CELL_IDX, x->a);
    ins(g, "pop     af"); ins(g, "pop     hl");
    ins(g, "jp      po, %s__%d", g->b.wl, x->b);
}

/* I_LOOPI: I, from BC, from its cell, or the pointer of a loop that runs on an address */
static void ir_loopi(G *g, Def *d, int i)
{
    Ir *x = &d->code.a[i];
    int used = 0;
    if (g->loops[x->a].ptr) {                  /* base I CELLS +  or  I CELLS base +: the pointer itself */
        int pre = ptr_use(d, i, NULL, NULL, &used);
        if (pre == 2) vdrop();              /* "base I ...": the base, pushed by the LIT just before */
    }
    if (g->loops[x->a].in_bc) copy_from_bc(g);
    else if (!v_cell_load(g, CELL_IDX, x->a)) { flush(g); ins(g, "push    hl"); cell_ld(g, "hl", CELL_IDX, x->a); }
    g->skip_ops = used;
}

/* I_RPUSH: >R, into BC (choose_rslots) or its cell */
static void ir_rpush(G *g, Def *d, int i)
{
    Ir *x = &d->code.a[i];
    if (g->rbc && g->rbc[i]) { to_bc(g); g->reserved |= 1 << R_BC; return; }
    if (!v_cell_store(g, CELL_SLOT, x->a)) { flush(g); cell_st(g, "hl", CELL_SLOT, x->a); ins(g, "pop     hl"); }
}

/* I_RPOP, I_RFETCH: R> and R@, from BC or the cell */
static void ir_rfetch(G *g, Def *d, int i)
{
    Ir *x = &d->code.a[i];
    if (g->rbc && g->rbc[i]) {
        copy_from_bc(g);
        if (g->rbc[i] == 2) g->reserved &= ~(1 << R_BC);
        return;
    }
    if (!v_cell_load(g, CELL_SLOT, x->a)) { flush(g); ins(g, "push    hl"); cell_ld(g, "hl", CELL_SLOT, x->a); }
}

/* The code of the IR op at i; ops after it that it also took are counted in g->skip_ops. */
void gen_ir(G *g, Def *d, int i)
{
    Ir *x = &d->code.a[i];
    g->skip_ops = 0;
    switch (x->op) {
    case I_LIT:
        materialize(g);
        if (nvs >= VS_MAX - 1) spill_bottom(g);
        vpush_const(x->v);
        break;
    case I_SLIT:
        materialize(g);
        while (nvs >= VS_MAX - 2) spill_bottom(g);
        vpush_const(x->v);
        vpush_const(val_num(x->b));
        break;
    case I_PRIM: ir_prim(g, d, i); break;
    case I_CALL:
        flush(g);
        if (tail_ok(g, d, i)) {
            buf_printf(g->b.out, MARK_TAIL "%s\n", word_label(g, x->w));
            g->dead = 1;
        } else ins(g, "call    %s", word_label(g, x->w));
        nvs = 0;
        vpush_reg(R_HL);
        break;
    case I_LABEL:
        if (g->dead) adopt_label(g, x->a); else to_label(g, x->a);
        g->dead = 0;
        lab(g, "%s__%d", g->b.wl, x->a);
        break;
    case I_BRANCH:
        to_label(g, x->a);
        ins(g, "jp      %s__%d", g->b.wl, x->a);
        g->dead = 1;
        break;
    case I_0BRANCH: ir_0branch(g, x); break;
    case I_DO: ir_do(g, x); break;
    case I_LOOP: ir_loop(g, x); break;
    case I_PLOOP: ir_ploop(g, x); break;
    case I_LEAVE: to_label(g, x->c); ins(g, "jp      %s__%d", g->b.wl, x->c); g->dead = 1; break;
    case I_UNLOOP: case I_NOP: break;
    case I_LOOPI: ir_loopi(g, d, i); break;
    case I_RPUSH: ir_rpush(g, d, i); break;
    case I_RPOP: case I_RFETCH: ir_rfetch(g, d, i); break;
    case I_EXIT:
        flush(g);
        buf_puts(g->b.out, MARK_EXIT "\n");
        g->dead = 1;
        break;
    case I_BREAK:
        materialize(g);
        {   /* the machine's BREAK test (platform.c) */
            const char *const *l;
            for (l = g->b.p->plat->brk; *l; l++) { buf_puts(g->b.out, *l); buf_putc(g->b.out, '\n'); }
        }
        break;
    default:
        diag_error(x->loc, "internal: IR op %s in compiled code", ir_opname(x->op));
        break;
    }
}
