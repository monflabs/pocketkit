/* lh5801_gen.c - code generation for Sharp's LH5801 (the PC-1500's processor): 16-bit cells,
 * high byte first (the LH5801's own order for addresses on its stack and in its
 * instructions). The assembly uses the mnemonics of Sharp's manuals, in the syntax of TASM
 * with Jeff Birt's LH5801 table, which pkforth's own assembler (src/asm/lh5801asm.c) takes.
 *
 * Runtime model (the conventions of rt/lh5801/):
 *   Y      the top of the data stack (TOS)
 *   U      the rest of the data stack, growing UP: U points past the second item, whose high
 *          byte is at U-2 and low byte at U-1. A push is LDA YH / SIN U / LDA YL / SIN U, a
 *          pop DEC U / LDE U / STA YL / LDA (U) / STA YH. rt_sp0 holds U of the empty stack.
 *   S      the return stack: return addresses, and a frame for each word that has >R cells
 *          or DO loops, reserved below the return address. The LH5801 has no indexed
 *          addressing: a frame cell at offset d is reached through X = S + 1 + d.
 *   A, X   scratch: runtime routines may change them (rt_emit keeps X, Y and U).
 *
 * The code is made by the optimising generator's engine (src/gen/vgen.c): between calls, the
 * top items of the stack stay in Y and X, as constants, or as a condition in the flags, and
 * the operations work on them there (lh5801_opt.c). X is also the only pointer the code has
 * (a frame cell, a DO loop's index): an operation that needs it first moves the stack's items
 * out of it (need_x), and the labels that LOOP branches back to keep only the TOS in a
 * register (op_start). This file gives the
 * engine the LH5801's instructions (lh_vops) and the IR ops that are the back end's own
 * (lh_ir): primitives, DO loops, I, >R, R@ and R>. A peephole pass removes a push followed by
 * a pop. Branches have no direction or size: the assembler picks the forward or backward
 * opcode, and a JMP when the target is far.
 */
#include "../version.h"
#include "lh5801.h"

const char *rn[] = { "Y", "X" };

/* conditions: the suffix of a branch (BZS, BCR...) */
const char *inv_cc(const char *cc)
{
    if (!strcmp(cc, "ZS")) return "ZR";
    if (!strcmp(cc, "ZR")) return "ZS";
    if (!strcmp(cc, "CS")) return "CR";
    return "CS";
}

/* ---------------------------------------------------------------- the engine's operations
 * LDX, STX, LDI to a register's byte, SIN, STA, PSH, POP of a register and the 16-bit INC and
 * DEC leave the flags alone; LDA, LDE, LIN and POP A change Z only. A move that loads A keeps
 * the flags on S while a condition on Z is live (TTA, ATT: A to and from the flags). */

static int z_live(Gen *g) { return g->flags_live && ((L *)g)->zcc; }
static void sr_save(Gen *g) { if (z_live(g)) { gen_ins(g, "TTA"); gen_ins(g, "PSH     A"); } }
static void sr_restore(Gen *g) { if (z_live(g)) { gen_ins(g, "POP     A"); gen_ins(g, "ATT"); } }

static void op_push(Gen *g, int r)
{
    sr_save(g);
    if (r == R_Y) gen_ins(g, "%%push");
    else { gen_ins(g, "LDA     XH"); gen_ins(g, "SIN     U"); gen_ins(g, "LDA     XL"); gen_ins(g, "SIN     U"); }
    sr_restore(g);
}

static void op_pop(Gen *g, int r)
{
    sr_save(g);
    if (r == R_Y) gen_ins(g, "%%pop");
    else { gen_ins(g, "DEC     U"); gen_ins(g, "LDE     U"); gen_ins(g, "STA     XL"); gen_ins(g, "LDA     (U)"); gen_ins(g, "STA     XH"); }
    sr_restore(g);
}

static void ld_halves(Gen *g, const char *r, Value v)
{
    if (v.sym) addr_halves((L *)g, r, gen_val_expr(g, v));
    else {
        int n = (int)(cell_of(v.n) & 0xFFFF);
        gen_ins(g, "LDI     %sH,%d", r, n >> 8);
        gen_ins(g, "LDI     %sL,%d", r, n & 0xFF);
    }
}

/* a constant goes onto the memory stack through A: no register needed */
static void op_push_const(Gen *g, Value v, int f)
{
    (void)f;
    sr_save(g);
    if (v.sym) {
        const char *e = gen_val_expr(g, v), *c;
        int simple = 1;
        for (c = e; *c; c++) if (!isalnum((unsigned char)*c) && *c != '_') simple = 0;
        gen_ins(g, simple ? "LDI     A,%s >> 8" : "LDI     A,(%s) >> 8", e);
        gen_ins(g, "SIN     U");
        gen_ins(g, simple ? "LDI     A,%s & $FF" : "LDI     A,(%s) & $FF", e);
        gen_ins(g, "SIN     U");
    } else {
        int n = (int)(cell_of(v.n) & 0xFFFF);
        gen_ins(g, "LDI     A,%d", n >> 8); gen_ins(g, "SIN     U");
        gen_ins(g, "LDI     A,%d", n & 0xFF); gen_ins(g, "SIN     U");
    }
    sr_restore(g);
}

static void op_drop_mem(Gen *g) { gen_ins(g, "DEC     U"); gen_ins(g, "DEC     U"); }
static void op_mov(Gen *g, int d, int s) { (void)s; gen_ins(g, d == R_X ? "LDX     Y" : "STX     Y"); }

static int op_xchg(Gen *g, int a, int b)
{
    (void)a; (void)b;
    sr_save(g);
    gen_ins(g, "PSH     X"); gen_ins(g, "LDX     Y"); gen_ins(g, "POP     Y");
    sr_restore(g);
    return 1;
}

static void op_ld_const(Gen *g, int r, Value v) { ld_halves(g, rn[r], v); }

static void op_cond_to_reg(Gen *g, const char *cc, int r)
{
    int k = gen_newlab(g);
    gen_ins(g, "LDI     %sH,0", rn[r]);
    gen_ins(g, "LDI     %sL,0", rn[r]);
    gen_ins(g, "B%s     %s__k%d", inv_cc(cc), g->wl, k);
    gen_ins(g, "DEC     %s", rn[r]);
    gen_klabel(g, k);
}

static void op_jump(Gen *g, const char *cc, int Lb)
{
    if (cc) gen_ins(g, "B%s     %s__%d", cc, g->wl, Lb);
    else gen_ins(g, "BCH     %s__%d", g->wl, Lb);
}

static void op_call(Gen *g, Word *w) { gen_ins(g, "SJP     %s", gen_word_label(g, w)); }

/* CALL ; EXIT is a jump when the word has no frame to free */
static int tail_ok(Gen *g, Def *d, int i)
{
    return !((L *)g)->frame && i + 1 < d->code.n && d->code.a[i].op == I_CALL && d->code.a[i + 1].op == I_EXIT;
}

static void lh_ir(Gen *gb, Def *d, int i);

/* Before the word's first IR op: the labels that LOOP and +LOOP branch back to keep at most
 * the TOS in a register, so that X is free for the loop's index (ir_loop) */
static void op_start(Gen *g, Def *d, int i)
{
    int j;
    if (i) return;
    for (j = 0; j < d->code.n; j++) {
        Ir *x = &d->code.a[j];
        if ((x->op == I_PLOOP || (x->op == I_LOOP && !((L *)g)->stat)) && !g->ll.zero[x->b]) g->ll.force1[x->b] = 1;
    }
}

static const int lh_order[] = { R_Y, R_X };

static const VOps lh_vops = {
    R_Y, R_X, lh_order, 2,
    op_push, op_pop, op_push_const, op_drop_mem, op_mov, op_xchg, op_ld_const, op_cond_to_reg, inv_cc,
    v_test_zero, "ZS", op_jump, op_call, tail_ok, lh_ir, op_start, NULL, 0, 0,
};

/* No item in X: to Y if Y is free, else the items below the top go to memory until it is. */
void need_x(L *m)
{
    int i;
    while (refs(R_X)) {
        if (!refs(R_Y)) {
            ins(m, "STX     Y");
            for (i = 0; i < nvs; i++) if (vs[i].kind == IT_REG && vs[i].r == R_X) vs[i].r = R_Y;
        } else vg_spill_bottom(&m->b);
    }
}

/* ---------------------------------------------------------------- IR ops */

static void prologue(L *m)
{
    if (!m->frame) return;
    ins(m, "LDX     S"); ins(m, "LDI     A,%d", 256 - m->frame); ins(m, "ADR     X"); ins(m, "DEC     XH"); ins(m, "STX     S");
}

static void epilogue(L *m)
{
    if (m->frame) { ins(m, "LDX     S"); ins(m, "LDI     A,%d", m->frame); ins(m, "ADR     X"); ins(m, "STX     S"); }
    ins(m, "RTN");
}

static void jump(L *m, const char *cc, int Lb) { op_jump(&m->b, cc, Lb); }

static void ir_prim(L *m, Def *d, int i)
{
    Ir *x = &d->code.a[i];
    int used;
    if (x->a == P_CFETCH && (used = v_cfetch_test(m, d, i)) >= 0) { m->b.skip_ops = used; return; }
    if (v_prim(m, (Prim)x->a)) return;
    flush(m);
    gen_prim(m, (Prim)x->a, x->loc);
    nvs = 0;
    vpush_reg(R_Y);
}

/* the item on top into the frame cell at off, and off the stack */
static void cell_store(L *m, int off)
{
    Item *t;
    materialize(m);
    if (!fill(m, 1)) flush(m);
    if (m->stat) {                              /* a static cell: STA at its address */
        t = top(0);
        if (t->kind == IT_REG) {
            ins(m, "LDA     %sH", rn[t->r]); ins(m, "STA     (%s)", cell_at(m, off));
            ins(m, "LDA     %sL", rn[t->r]); ins(m, "STA     (%s)", cell_at(m, off + 1));
        } else {
            int j;
            for (j = 0; j < 2; j++) {
                if (!t->v.sym) ins(m, "LDI     A,%d", (int)(j ? cell_of(t->v.n) & 0xFF : (cell_of(t->v.n) >> 8) & 0xFF));
                else ins(m, j ? "LDI     A,(%s) & $FF" : "LDI     A,(%s) >> 8", val_expr(m, t->v));
                ins(m, "STA     (%s)", cell_at(m, off + j));
            }
        }
        vdrop();
        return;
    }
    need_x(m);
    t = top(0);
    frame_x(m, off);
    if (t->kind == IT_REG) { ins(m, "LDA     YH"); ins(m, "SIN     X"); ins(m, "LDA     YL"); }
    else {
        Item c = *t;
        static Buf hi, lo;
        hi.n = 0; lo.n = 0;
        if (c.v.sym) {
            const char *e = val_expr(m, c.v), *ch;
            int simple = 1;
            for (ch = e; *ch; ch++) if (!isalnum((unsigned char)*ch) && *ch != '_') simple = 0;
            buf_printf(&hi, simple ? "%s >> 8" : "(%s) >> 8", e);
            buf_printf(&lo, simple ? "%s & $FF" : "(%s) & $FF", e);
        } else {
            buf_printf(&hi, "%d", (int)((cell_of(c.v.n) >> 8) & 0xFF));
            buf_printf(&lo, "%d", (int)(cell_of(c.v.n) & 0xFF));
        }
        ins(m, "LDI     A,%s", hi.s); ins(m, "SIN     X"); ins(m, "LDI     A,%s", lo.s);
    }
    ins(m, "STA     (X)");
    vdrop();
}

/* the frame cell at off onto the stack: into Y, or into X when Y holds an item */
static void cell_load(L *m, int off)
{
    materialize(m);
    if (nvs >= VS_MAX - 1) vg_spill_bottom(&m->b);
    if (m->stat) {                              /* a static cell: into a free register */
        int f = vg_get_free(&m->b, 0, 0);
        ins(m, "LDA     (%s)", cell_at(m, off)); ins(m, "STA     %sH", rn[f]);
        ins(m, "LDA     (%s)", cell_at(m, off + 1)); ins(m, "STA     %sL", rn[f]);
        vpush_reg(f);
        return;
    }
    need_x(m);
    frame_x(m, off);
    if (!refs(R_Y)) { y_from_x(m); vpush_reg(R_Y); }
    else {
        ins(m, "LIN     X"); ins(m, "PSH     A"); ins(m, "LDA     (X)"); ins(m, "STA     XL"); ins(m, "POP     A"); ins(m, "STA     XH");
        vpush_reg(R_X);
    }
}

/* DO / ?DO ( limit index -- ): the limit and the index into their cells. When both are in Y
 * or constants, here, and the limit, when it is a constant, stays in the code, where LOOP
 * compares with it; otherwise rt_do, which also tests ?DO. */
static void ir_do(L *m, Ir *x)
{
    LLoop *li = &m->loops[x->a];
    Item *lim, *idx;
    materialize(m);
    if (!fill(m, 2)) flush(m);
    li->lim_const = 0;
    if (nvs >= 2) {
        lim = top(1); idx = top(0);
        if (x->b && lim->kind == IT_CONST && idx->kind == IT_CONST && lim->v.sym == idx->v.sym && lim->v.n == idx->v.n) {
            vdrop(); vdrop();                   /* ?DO that never runs */
            to_label(m, x->c);
            jump(m, NULL, x->c);
            m->b.dead = 1;
            return;
        }
        while (!m->stat && refs(R_X) && nvs > 2 && !(top(0)->kind == IT_REG && top(0)->r == R_X) && !(top(1)->kind == IT_REG && top(1)->r == R_X))
            vg_spill_bottom(&m->b);
        lim = top(1); idx = top(0);
        if ((m->stat || !refs(R_X)) && lim->kind != IT_COND && idx->kind != IT_COND && (!x->b || (lim->kind == IT_CONST && idx->kind == IT_CONST))) {
            Item c[2];
            int j;
            c[0] = *idx; c[1] = *lim;
            li->lim_const = lim->kind == IT_CONST;
            li->lim = lim->v;
            if (!m->stat) frame_x(m, idx_off(m, x->a));
            for (j = 0; j < 4; j++) {           /* index high, low, limit high, low */
                Item *it = &c[j / 2];
                int hi = !(j & 1);
                if (it->kind == IT_REG) ins(m, "LDA     %s%c", rn[it->r], hi ? 'H' : 'L');
                else if (!it->v.sym) ins(m, "LDI     A,%d", (int)(hi ? (cell_of(it->v.n) >> 8) & 0xFF : cell_of(it->v.n) & 0xFF));
                else {
                    const char *e = val_expr(m, it->v), *ch;
                    int simple = 1;
                    for (ch = e; *ch; ch++) if (!isalnum((unsigned char)*ch) && *ch != '_') simple = 0;
                    if (simple) ins(m, hi ? "LDI     A,%s >> 8" : "LDI     A,%s & $FF", e);
                    else ins(m, hi ? "LDI     A,(%s) >> 8" : "LDI     A,(%s) & $FF", e);
                }
                if (m->stat) ins(m, "STA     (%s)", cell_at(m, idx_off(m, x->a) + j));
                else ins(m, j < 3 ? "SIN     X" : "STA     (X)");
            }
            vdrop(); vdrop();
            return;
        }
    }
    flush(m);
    frame_x(m, idx_off(m, x->a));
    call(m, "rt_do");
    nvs = 0;
    vpush_reg(R_Y);
    if (x->b) {
        m->zcc = 1;
        m->b.flags_live++; to_label(m, x->c); m->b.flags_live--;
        jump(m, "ZS", x->c);
    }
}

/* LOOP: the index + 1 in its cell, compared with the limit byte by byte. A label keeps only
 * the TOS in a register: X is free here. */
static void ir_loop(L *m, Ir *x)
{
    LLoop *li = &m->loops[x->a];
    int k = newk(m);
    to_label(m, x->b);
    if (m->stat) {                              /* static cells: at their addresses, X untouched */
        int o = idx_off(m, x->a);
        ins(m, "ADI     (%s),1", cell_at(m, o + 1));
        ins(m, "BCR     %s__k%d", m->b.wl, k);
        ins(m, "ADI     (%s),1", cell_at(m, o));
        klabel(m, k);
        ins(m, "LDA     (%s)", cell_at(m, o + 1));
        if (li->lim_const && li->lim.sym) ins(m, "CPI     A,(%s) & $FF", val_expr(m, li->lim));
        else if (li->lim_const) ins(m, "CPI     A,%d", (int)(cell_of(li->lim.n) & 0xFF));
        else ins(m, "CPA     (%s)", cell_at(m, o + 3));
        jump(m, "ZR", x->b);
        ins(m, "LDA     (%s)", cell_at(m, o));
        if (li->lim_const && li->lim.sym) ins(m, "CPI     A,(%s) >> 8", val_expr(m, li->lim));
        else if (li->lim_const) ins(m, "CPI     A,%d", (int)((cell_of(li->lim.n) >> 8) & 0xFF));
        else ins(m, "CPA     (%s)", cell_at(m, o + 2));
        jump(m, "ZR", x->b);
        return;
    }
    frame_x(m, idx_off(m, x->a) + 1);           /* the index's low byte */
    ins(m, "ADI     (X),1");
    ins(m, "BCR     %s__k%d", m->b.wl, k);
    ins(m, "DEC     X");
    ins(m, "ADI     (X),1");
    ins(m, "INC     X");
    klabel(m, k);
    ins(m, "LDA     (X)");
    if (li->lim_const) {
        Item c;
        c.kind = IT_CONST;
        c.v = li->lim;
        if (c.v.sym) {
            const char *e = val_expr(m, c.v);
            ins(m, "CPI     A,(%s) & $FF", e);
            jump(m, "ZR", x->b);
            ins(m, "DEC     X"); ins(m, "LDA     (X)");
            ins(m, "CPI     A,(%s) >> 8", val_expr(m, c.v));
        } else {
            ins(m, "CPI     A,%d", (int)(cell_of(c.v.n) & 0xFF));
            jump(m, "ZR", x->b);
            ins(m, "DEC     X"); ins(m, "LDA     (X)");
            ins(m, "CPI     A,%d", (int)((cell_of(c.v.n) >> 8) & 0xFF));
        }
    } else {
        ins(m, "INC     X"); ins(m, "INC     X"); ins(m, "CPA     (X)");      /* the limit's low byte */
        jump(m, "ZR", x->b);
        ins(m, "DEC     X"); ins(m, "LDA     (X)"); ins(m, "DEC     X"); ins(m, "DEC     X"); ins(m, "CPA     (X)");
    }
    jump(m, "ZR", x->b);
}

/* +LOOP ( n -- ): rt_ploop, with the step in Y */
static void ir_ploop(L *m, Ir *x)
{
    flush(m);
    frame_x(m, idx_off(m, x->a));
    call(m, "rt_ploop");
    jump(m, "ZR", x->b);
    nvs = 0;
    vpush_reg(R_Y);
}

/* I + with the loop's index in static cells and the item under I in a register: the index
 * added from its cells, a byte at a time, without loading it (1 if done) */
static int v_iplus(L *m, int off)
{
    int r;
    materialize(m);
    if (!fill(m, 1) || top(0)->kind != IT_REG) return 0;
    r = vg_own_any(&m->b, 0);
    if (r < 0) return 0;
    ins(m, "LDA     %sL", rn[r]); ins(m, "REC");
    ins(m, "ADC     (%s)", cell_at(m, off + 1)); ins(m, "STA     %sL", rn[r]);
    ins(m, "LDA     %sH", rn[r]);
    ins(m, "ADC     (%s)", cell_at(m, off)); ins(m, "STA     %sH", rn[r]);
    return 1;
}

static void lh_ir(Gen *gb, Def *d, int i)
{
    L *m = (L *)gb;
    Ir *x = &d->code.a[i];
    switch (x->op) {
    case I_PRIM: ir_prim(m, d, i); break;
    case I_DO: ir_do(m, x); break;
    case I_LOOP: ir_loop(m, x); break;
    case I_PLOOP: ir_ploop(m, x); break;
    case I_LOOPI:
        if (m->stat && i + 1 < d->code.n && d->code.a[i + 1].op == I_PRIM && d->code.a[i + 1].a == P_PLUS
            && v_iplus(m, idx_off(m, x->a))) { m->b.skip_ops = 1; break; }
        cell_load(m, idx_off(m, x->a));
        break;
    case I_RPUSH: cell_store(m, slot_off(x->a)); break;
    case I_RPOP: case I_RFETCH: cell_load(m, slot_off(x->a)); break;
    default:
        diag_error(x->loc, "internal: IR op %s in compiled code", ir_opname(x->op));
        break;
    }
}

/* ---------------------------------------------------------------- peephole */

static int is(const char *l, const char *t) { return line_is_code(l) && !strcmp(line_op(l), t); }

/* INC r then DEC r, or DEC r then INC r, of a 16-bit register: they change no flag */
static int inc_dec_pair(const char *a, const char *b)
{
    static const char *const R[] = { "X", "Y", "U" };
    int k;
    char i1[16], d1[16];
    for (k = 0; k < 3; k++) {
        snprintf(i1, sizeof i1, "INC     %s", R[k]);
        snprintf(d1, sizeof d1, "DEC     %s", R[k]);
        if ((is(a, i1) && is(b, d1)) || (is(a, d1) && is(b, i1))) return 1;
    }
    return 0;
}

/* %push then %pop on consecutive code lines: nothing; so is an INC undone by a DEC. Then the
   push and pop are expanded. */
static void peephole(Lines *ls)
{
    int changed = 1, i, j;
    while (changed) {
        changed = 0;
        for (i = 0; i < ls->n; i++) {
            j = lines_next_code(ls, i);
            if (j < 0) break;
            if (is(ls->a[i], "%push") && is(ls->a[j], "%pop")) { line_kill(ls, i); line_kill(ls, j); changed = 1; }
            else if (inc_dec_pair(ls->a[i], ls->a[j])) { line_kill(ls, i); line_kill(ls, j); changed = 1; }
        }
    }
}

static void put_line(Buf *o, const char *l)
{
    const char *op = line_is_code(l) ? line_op(l) : "";
    if (!strcmp(op, "%push")) buf_puts(o, "        LDA     YH\n        SIN     U\n        LDA     YL\n        SIN     U\n");
    else if (!strcmp(op, "%pop")) buf_puts(o, "        DEC     U\n        LDE     U\n        STA     YL\n        LDA     (U)\n        STA     YH\n");
    else { buf_puts(o, l); buf_putc(o, '\n'); }
}

/* ---------------------------------------------------------------- words */

/* The body with its EXIT and tail-call markers expanded */
static void expand_body(L *m, const char *body, Buf *out)
{
    const char *p = body;
    Buf *saved = m->b.out;
    m->b.out = out;
    while (*p) {
        const char *q = strchr(p, '\n');
        size_t n = q ? (size_t)(q - p) : strlen(p);
        if (!strncmp(p, MARK_EXIT, strlen(MARK_EXIT))) epilogue(m);
        else if (!strncmp(p, MARK_TAIL, strlen(MARK_TAIL)))
            ins(m, "JMP     %.*s", (int)(n - strlen(MARK_TAIL)), p + strlen(MARK_TAIL));
        else buf_printf(out, "%.*s\n", (int)n, p);
        p = q ? q + 1 : p + n;
    }
    m->b.out = saved;
}

static void gen_word(L *m, Word *w)
{
    Def *d = w->def;
    Buf body = { 0 }, full = { 0 };
    Lines ls = { 0 };
    int i;
    m->b.w = w;
    m->d = d;
    m->b.wl = gen_word_label(&m->b, w);
    m->b.klab = 0;
    m->b.last_file = NULL;
    m->frame = 2 * (d->nslots + 2 * d->nloops);
    /* A word that cannot be re-entered (not recursive, directly or through an xt) keeps its >R
       cells and loop parameters at a static address, which the LH5801 reaches without X */
    m->stat = m->frame > 0 && !w->recursive;
    if (m->stat) {
        buf_printf(&m->b.vars, "%s__f: .fill %d,0\n", m->b.wl, m->frame);
        m->frame = 0;
    }
    if (m->frame > 254) diag_error(w->loc, "%s: too many >R cells and DO loops for the LH5801 (a frame of %d bytes, at most 254)", w->name, m->frame);
    m->loops = xcalloc((size_t)d->nloops + 1, sizeof(LLoop));
    vg_body(&m->b, d, &body);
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
        if (ls.a[i][0]) put_line(&m->b.o, ls.a[i]);
    lines_free(&ls);
    buf_free(&body);
    buf_free(&full);
    m->b.out = &m->b.o;
}

/* ---------------------------------------------------------------- program */

static const char *line_end(const char *p) { const char *q = strchr(p, '\n'); return q ? q + 1 : p + strlen(p); }

/* the last instruction of [s, e) is not RTN, RTI, JMP, BCH or STX P */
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
            int ch = toupper((unsigned char)*q);
            if (ch == '\t' || ch == '\r' || ch == '\n') ch = ' ';
            if (ch == ' ' && (n == 0 || t[n - 1] == ' ')) continue;
            if (n < sizeof t - 1) t[n++] = (char)ch;
        }
        while (n && t[n - 1] == ' ') n--;
        t[n] = 0;
        if (n) strcpy(last, t);
        p = le;
    }
    if (!strncmp(last, "RTN", 3) || !strncmp(last, "RTI", 3) || !strncmp(last, "JMP", 3) || !strncmp(last, "BCH", 3)) return 0;
    if (!strcmp(last, "STX P")) return 0;
    return 1;
}

static const char *const lh_builtin[] = { "rt_exit", "rt_bsp", "rt_sp0", NULL };
static const AsmSyntax lh_syntax = { ".byte", ".word", ".byte", lh_builtin, falls_through, NULL, 32, NULL, NULL };

static int lh5801_generate(Program *p, Analysis *an, Buf *out)
{
    L m;
    int i;
    const char *const *l;
    Buf head = { 0 };
    memset(&m, 0, sizeof m);
    m.b.p = p;
    m.b.an = an;
    m.b.syn = &lh_syntax;
    m.b.vops = &lh_vops;
    m.b.out = &m.b.o;
    for (i = 0; i < an->code.n; i++) gen_word(&m, an->code.a[i]);
    buf_puts(&m.b.o, "\n; ======== data ========\n");
    gen_data(&m.b);
    gen_strings(&m.b);
    if (m.b.vars.n) {
        buf_puts(&m.b.o, "\n; ---- >R cells and loop parameters of the words that are not recursive\n");
        buf_puts(&m.b.o, m.b.vars.s);
    }
    gen_runtime(&m.b);

    buf_printf(&head, "; Generated by pkforth " PKFORTH_VERSION ". TASM syntax, with Jeff Birt's LH5801 table (TASM5801.TAB).\n");
    buf_printf(&head, "; LH5801: 16-bit cells. Data stack: TOS in Y, the rest at U (growing up). Return stack: S. Entry word: %s\n",
               p->entry->name);
    buf_printf(&head, "; Target: %s\n\n", p->plat->desc);
    if (p->plat->include) buf_printf(&head, "        include \"%s\"\n", p->plat->include);
    buf_printf(&head, "        .msfirst                        ; .word: the high byte first, as the LH5801 stores it\n");
    buf_printf(&head, "        .org    $%04X\n", p->org);
    if (p->plat->head) for (l = p->plat->head; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "\n");
    buf_puts(&head, "; ======== start: set up the stacks, run the entry word, return ========\n");
    buf_puts(&head, "forth_start:\n");
    buf_puts(&head, "        LDX     S                       ; the caller's stack\n");
    buf_puts(&head, "        LDA     XH\n        STA     (rt_bsp)\n        LDA     XL\n        STA     (rt_bsp+1)\n");
    for (l = p->plat->start; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        LDA     UH                      ; the empty data stack\n");
    buf_puts(&head, "        STA     (rt_sp0)\n        LDA     UL\n        STA     (rt_sp0+1)\n");
    buf_puts(&head, "        LDI     YH,0                    ; the cell under it, in Y\n        LDI     YL,0\n");
    buf_printf(&head, "        SJP     %s\n", gen_word_label(&m.b, p->entry));
    buf_puts(&head, "rt_exit:\n");
    buf_puts(&head, "        LDA     (rt_bsp)\n        STA     XH\n        LDA     (rt_bsp+1)\n        STA     XL\n        STX     S\n");
    for (l = p->plat->exit; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        RTN\n");
    buf_puts(&head, "rt_bsp: .word   0\n");
    buf_puts(&head, "rt_sp0: .word   0\n");

    buf_puts(out, head.s);
    buf_puts(out, m.b.o.s ? m.b.o.s : "");
    buf_puts(out, "\nforth_end:\n");
    buf_free(&head);
    return g_errors ? 1 : 0;
}

const Target target_lh5801 = { "lh5801", lh5801_generate };
