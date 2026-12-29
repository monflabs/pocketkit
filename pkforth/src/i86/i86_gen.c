/* i86_gen.c - 8086 code generation, for its family: the 8086 and 8088, and with --cpu 80186 the
 * 80186, 80188 and later. 16-bit cells, low byte first. The assembly is NASM's syntax, which
 * pkforth's own assembler (src/asm/i86asm.c) takes too. The rest of the back end:
 *   i86_prim.c   the generic code of each primitive, for the canonical stack
 *   i86_opt.c    the specialised code of the primitives, on the virtual stack
 *   i86_peep.c   the peephole passes
 *   i86.h        what they share (I, the generator's state)
 *
 * Runtime model (the conventions of rt/8086/):
 *   BX     the top of the data stack (TOS)
 *   SI     the rest of the data stack: [si] is the second item, [si+2] the third...; the stack
 *          grows down. rt_sp0 holds SI of the empty stack; DEPTH = (rt_sp0 - SI) / 2.
 *   SP     the return stack: return addresses, and a frame for each word that has >R cells or
 *          DO loops, at fixed offsets from SP inside the word, read through BP.
 *   AX, CX, DX, DI, BP, ES   scratch: the code keeps nothing in them across a call, and runtime
 *          routines may change them (rt_emit keeps every register but AX and ES). In an innermost
 *          loop whose body calls no word, DI holds its index, its count or its address in a table.
 *   DS = SS   the data and both stacks. CS is the same segment (--model tiny) or another one
 *          (--model small): the code never takes them for the same. The program runs in any
 *          segment: no segment's value is in it. The direction flag is clear.
 *
 * An execution token is an offset in CS, an address one in DS. A DEFER is a cell of the data
 * space, d_NAME: a word calls its action with "call [d_NAME]"; its execution token, w_NAME, is
 * code that jumps through the cell ("jmp [d_NAME]").
 *
 * The code is made by the optimising generator's engine (src/gen/vgen.c): between calls, the
 * top items of the stack stay in BX, CX, DX and DI, as constants, or as a condition in the
 * flags, and the operations work on them there (i86_opt.c). This file gives the engine the
 * processor's instructions (i86_vops) and the IR ops that are the back end's own (i86_ir):
 * primitives, DO loops, I, >R, R@ and R>. What every back end shares is in src/gen/.
 */
#include "../version.h"
#include "i86.h"

/* ---------------------------------------------------------------- the engine's operations */

/* the moves of a cell to or from the data stack are lines that i86_peep.c expands; "f": the
 * flags hold a condition */
static const char *live(Gen *g) { return g->flags_live ? "f" : ""; }

static void op_push(Gen *g, int r) { gen_ins(g, "%%push%s %s", live(g), i86_r16[r]); }
static void op_pop(Gen *g, int r) { gen_ins(g, "%%pop%s %s", live(g), i86_r16[r]); }
static void op_drop_mem(Gen *g) { gen_ins(g, "%%drop%s", live(g)); }

static void op_push_const(Gen *g, Value v, int f)
{
    if (f >= 0) {
        gen_ins(g, "mov     %s,%s", i86_r16[f], gen_val_expr(g, v));
        op_push(g, f);
        return;
    }
    if (g->flags_live) gen_ins(g, "lea     si,[si-2]");
    else { gen_ins(g, "dec     si"); gen_ins(g, "dec     si"); }
    gen_ins(g, "mov     word [si],%s", gen_val_expr(g, v));
}

static void op_mov(Gen *g, int d, int s) { gen_ins(g, "mov     %s,%s", i86_r16[d], i86_r16[s]); }
static int op_xchg(Gen *g, int a, int b) { gen_ins(g, "xchg    %s,%s", i86_r16[a], i86_r16[b]); return 1; }

static void op_ld_const(Gen *g, int r, Value v)
{
    if (!v.sym && !cell_of(v.n) && !g->flags_live) gen_ins(g, "xor     %s,%s", i86_r16[r], i86_r16[r]);
    else gen_ins(g, "mov     %s,%s", i86_r16[r], gen_val_expr(g, v));
}

static void op_jump(Gen *g, const char *cc, int L)
{
    if (cc) gen_ins(g, "j%-6s %s__%d", cc, g->wl, L); else gen_ins(g, "jmp     %s__%d", g->wl, L);
}

/* a call goes to the word, or through the cell of a DEFER */
static void op_call(Gen *g, Word *w)
{
    if (w->kind == W_DEFER) gen_ins(g, "call    [%s]", gen_defer_label(g, w));
    else gen_ins(g, "call    %s", gen_word_label(g, w));
}

/* CALL ; EXIT is a jump when the word has no frame to free */
static int tail_ok(Gen *g, Def *d, int i)
{
    return !((I *)g)->frame && i + 1 < d->code.n && d->code.a[i].op == I_CALL && d->code.a[i + 1].op == I_EXIT;
}

static void i86_ir(Gen *gb, Def *d, int i);

/* BP is no longer known to be SP after a label (another path may join) or a call */
static void op_start(Gen *gb, Def *d, int i)
{
    IrOp op = d->code.a[i].op;
    if (op == I_LABEL || op == I_CALL || op == I_BREAK) ((I *)gb)->bp_ok = 0;
}

static const int i86_order[] = { BX, CX, DX, DI };
static const int i86_more[] = { DX };       /* a loop start's third item; DI may hold a loop's index */

static const VOps i86_vops = {
    TOS, CX, i86_order, 4,
    op_push, op_pop, op_push_const, op_drop_mem, op_mov, op_xchg, op_ld_const, set_flag, inv_cc,
    v_test_zero, "e", op_jump, op_call, tail_ok, i86_ir, op_start, i86_more, 1, 0, 1, 1,
};

/* ---------------------------------------------------------------- IR ops */

static void prologue(I *g)
{
    if (g->frame == 2) ins(g, "push    ax"); else if (g->frame) ins(g, "sub     sp,%d", g->frame);
}

static void epilogue(I *g)
{
    if (g->frame == 2) ins(g, "pop     ax"); else if (g->frame) ins(g, "add     sp,%d", g->frame);
    ins(g, "ret");
}

static void jump(I *g, const char *cc, int L) { op_jump(&g->b, cc, L); }

/* The generic code of a primitive, on the canonical stack. A runtime routine it calls may change
 * DI (rt_emit does not): a loop's index in it is saved around it. */
static void ir_prim(I *g, Def *d, int i)
{
    Ir *x = &d->code.a[i];
    Buf snip = { 0 };
    Buf *out = g->b.out;
    int save;
    if (v_prim(g, d, i)) return;
    flush(g);
    g->b.out = &snip;
    gen_prim(g, (Prim)x->a, x->loc);
    g->b.out = out;
    save = g->b.reserved && snip.s && strstr(snip.s, "call") && !strstr(snip.s, "call    rt_emit");
    if (save) ins(g, "push    di");
    if (snip.s) buf_puts(out, snip.s);
    if (save) ins(g, "pop     di");
    buf_free(&snip);
    nvs = 0;
    vpush_reg(TOS);
}

/* Empty DI for a loop's index: the items in it move to another register, except the index
 * itself (on top) when it is alone there. 0 if no register is free. */
static int index_to_di(I *g)
{
    int r, i;
    if (!refs(DI) || (top(0)->kind == IT_REG && top(0)->r == DI && refs(DI) == 1)) return 1;
    r = get_free(g, BIT(DI), 2);
    if (r < 0) return 0;
    if (refs(DI)) op_mov(&g->b, r, DI);
    for (i = 0; i < nvs; i++) if (vs[i].kind == IT_REG && vs[i].r == DI) vs[i].r = r;
    return 1;
}

/* DO / ?DO ( limit index -- ): the index into DI (loops[].reg) or its cell; a constant limit
 * stays in the code, where LOOP compares with it */
static void ir_do(I *g, Ir *x)
{
    ILoop *li = &g->loops[x->a];
    Item *lim, *idx;
    materialize(g);
    if (!fill(g, 2)) flush(g);
    if (nvs < 2) {                              /* no register for both: from memory */
        const char *m;
        li->lim_const = li->reg = li->down = 0;
        m = frame_cell(g, idx_off(g, x->a));
        ins(g, "mov     %s,bx", m);
        ins(g, "%%pop ax");
        m = frame_cell(g, lim_off(g, x->a));
        ins(g, "mov     %s,ax", m);
        if (x->b) ins(g, "cmp     bx,ax");
        nvs = 0;
        if (x->b) {
            g->b.flags_live++; to_label(g, x->c); g->b.flags_live--;
            jump(g, "e", x->c);
        } else { pop_tos(g); vpush_reg(TOS); }
        return;
    }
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
    if (li->down) {                             /* the count, limit - index, instead of the index */
        int test = x->b && !(lim->kind == IT_CONST && idx->kind == IT_CONST);
        if (!v_minus(g)) { flush(g); gen_prim(g, P_MINUS, x->loc); nvs = 0; vpush_reg(TOS); }
        if (li->reg && !index_to_di(g)) li->reg = 0;
        if (li->reg) {
            if (top(0)->kind == IT_CONST) op_ld_const(&g->b, DI, top(0)->v);
            else if (top(0)->r != DI) op_mov(&g->b, DI, top(0)->r);
            if (test) ins(g, "test    di,di");
            g->b.reserved |= BIT(DI);
        } else {
            const char *m = frame_cell(g, idx_off(g, x->a));
            ins(g, "mov     %s%s,%s", top(0)->kind == IT_CONST ? "word " : "", m, opnd(g, top(0)));
            if (test) ins(g, "cmp     word %s,0", m);
        }
        vdrop();
        if (test) {
            g->b.flags_live++; to_label(g, x->c); g->b.flags_live--;
            jump(g, "e", x->c);
        }
        return;
    }
    if (li->reg && !index_to_di(g)) li->reg = 0;
    lim = top(1); idx = top(0);
    if (li->reg) {
        if (!(idx->kind == IT_REG && idx->r == DI)) {
            if (idx->kind == IT_REG) op_mov(&g->b, DI, idx->r); else op_ld_const(&g->b, DI, idx->v);
            idx->kind = IT_REG;
            idx->r = DI;
        }
        g->b.reserved |= BIT(DI);
    } else {
        const char *m = frame_cell(g, idx_off(g, x->a));
        ins(g, "mov     %s%s,%s", idx->kind == IT_CONST ? "word " : "", m, opnd(g, idx));
    }
    if (!li->lim_const) {
        const char *m = frame_cell(g, lim_off(g, x->a));
        ins(g, "mov     %s,%s", m, i86_r16[lim->r]);
    }
    if (x->b && !(lim->kind == IT_CONST && idx->kind == IT_CONST)) {
        if (idx->kind == IT_REG) ins(g, "cmp     %s,%s", i86_r16[idx->r], opnd(g, lim));
        else ins(g, "cmp     %s,%s", i86_r16[lim->r], opnd(g, idx));
        vdrop(); vdrop();
        g->b.flags_live++; to_label(g, x->c); g->b.flags_live--;
        jump(g, "e", x->c);
        return;
    }
    vdrop(); vdrop();
}

/* LOOP: the code after to_label() uses AX and BP only */
static void ir_loop(I *g, Ir *x)
{
    ILoop *li = &g->loops[x->a];
    to_label(g, x->b);
    if (li->down) {
        if (li->reg) { ins(g, "dec     di"); g->b.reserved &= ~BIT(DI); }
        else { const char *m = frame_cell(g, idx_off(g, x->a)); ins(g, "dec     word %s", m); }
        jump(g, "ne", x->b);
        return;
    }
    if (li->reg) {
        ins(g, "inc     di");
        if (li->step == 2) ins(g, "inc     di");
        if (li->lim_const) ins(g, "cmp     di,%s", val_expr(g, li->lim));
        else { const char *m = frame_cell(g, lim_off(g, x->a)); ins(g, "cmp     di,%s", m); }
        jump(g, "ne", x->b);
        g->b.reserved &= ~BIT(DI);
        return;
    }
    if (li->lim_const) {
        const char *m = frame_cell(g, idx_off(g, x->a));
        if (li->step == 2) ins(g, "add     word %s,2", m); else ins(g, "inc     word %s", m);
        ins(g, "cmp     word %s,%s", m, val_expr(g, li->lim));
    } else {
        const char *m = frame_cell(g, idx_off(g, x->a));
        ins(g, "mov     ax,%s", m);
        ins(g, "inc     ax");
        if (li->step == 2) ins(g, "inc     ax");
        ins(g, "mov     %s,ax", m);
        m = frame_cell(g, lim_off(g, x->a));
        ins(g, "cmp     ax,%s", m);
    }
    jump(g, "ne", x->b);
}

/* +LOOP: the loop ends when the index crosses the boundary between limit-1 and limit: with
   v = (index - limit) + 8000h, that is a signed overflow of v + step */
static void ir_ploop(I *g, Ir *x)
{
    ILoop *li = &g->loops[x->a];
    const char *idx = "di", *m;
    flush(g);                                   /* the step in BX; the label's layout is 1 (force1) */
    if (!li->reg) idx = frame_cell(g, idx_off(g, x->a));
    ins(g, "mov     ax,%s", idx);
    if (li->lim_const) {
        if (li->lim.sym) { ins(g, "sub     ax,%s", val_expr(g, li->lim)); ins(g, "add     ax,8000h"); }
        else ins(g, "add     ax,%d", (int)cell_of(0x8000L - li->lim.n));
    } else {
        m = frame_cell(g, lim_off(g, x->a));
        ins(g, "sub     ax,%s", m);
        ins(g, "add     ax,8000h");
    }
    ins(g, "add     %s,bx", idx);
    ins(g, "add     ax,bx");                    /* O: the boundary was crossed */
    ins(g, "%%popf bx");
    jump(g, "no", x->b);
    if (li->reg) g->b.reserved &= ~BIT(DI);
}

/* I, R@, R>: a frame cell into a free register */
static void cell_load(I *g, int off)
{
    int r;
    const char *m;
    materialize(g);
    r = get_free(g, 0, 0);
    if (r < 0 || nvs >= VS_MAX - 1) { flush(g); push_tos(g); m = frame_cell(g, off); ins(g, "mov     bx,%s", m); return; }
    m = frame_cell(g, off);
    ins(g, "mov     %s,%s", i86_r16[r], m);
    vpush_reg(r);
}

static void i86_ir(Gen *gb, Def *d, int i)
{
    I *g = (I *)gb;
    Ir *x = &d->code.a[i];
    switch (x->op) {
    case I_PRIM: ir_prim(g, d, i); break;
    case I_DO: ir_do(g, x); break;
    case I_LOOP: ir_loop(g, x); break;
    case I_PLOOP: ir_ploop(g, x); break;
    case I_LOOPI:
        if (!g->loops[x->a].reg) { cell_load(g, idx_off(g, x->a)); break; }
        materialize(g);
        if (!v_loop_index(g, d, i)) { flush(g); push_tos(g); ins(g, "mov     bx,di"); }
        break;
    case I_RPUSH: {
        const char *m;
        materialize(g);
        if (!fill(g, 1)) flush(g);
        m = frame_cell(g, slot_off(x->a));
        ins(g, "mov     %s%s,%s", top(0)->kind == IT_CONST ? "word " : "", m, opnd(g, top(0)));
        vdrop();
        break;
    }
    case I_RPOP: case I_RFETCH: cell_load(g, slot_off(x->a)); break;
    default:
        diag_error(x->loc, "internal: IR op %s in compiled code", ir_opname(x->op));
        break;
    }
}

/* ---------------------------------------------------------------- words */

/* the DEFER whose code label is name (n characters), or NULL */
static Word *deferred(Program *p, const char *name, size_t n)
{
    int i;
    for (i = 0; i < p->words.n; i++) {
        Word *w = p->words.a[i];
        if (w->kind == W_DEFER && w->label && strlen(w->label) == n && !strncmp(w->label, name, n)) return w;
    }
    return NULL;
}

/* The body with its EXIT and tail-call markers expanded */
static void expand_body(I *g, const char *body, Buf *out)
{
    const char *p = body;
    Buf *saved = g->b.out;
    g->b.out = out;
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p), k = strlen(MARK_TAIL);
        if (!strncmp(p, MARK_EXIT, strlen(MARK_EXIT))) epilogue(g);
        else if (!strncmp(p, MARK_TAIL, k)) {
            Word *w = deferred(g->b.p, p + k, n - k);
            if (w) ins(g, "jmp     [%s]", gen_defer_label(&g->b, w));
            else ins(g, "jmp     %.*s", (int)(n - k), p + k);
        } else { buf_printf(out, "%.*s\n", (int)n, p); }
        p = e ? e + 1 : p + n;
    }
    g->b.out = saved;
}

/* A DO loop whose body calls no word, runs none through EXECUTE or CATCH, and has no such loop in
 * it keeps its index in DI. */
static int loop_reg_ok(Def *d, int i, void *ctx)
{
    int id = d->code.a[i].a, j;
    (void)ctx;
    for (j = i + 1; j < d->code.n; j++) {
        Ir *x = &d->code.a[j];
        if ((x->op == I_LOOP || x->op == I_PLOOP) && x->a == id) return 1;
        if (x->op == I_CALL || x->op == I_DO) return 0;
        if (x->op == I_PRIM && (x->a == P_EXECUTE || x->a == P_CATCH)) return 0;
    }
    return 0;
}

static void gen_word(I *g, Word *w)
{
    Def *d = w->def;
    Buf body = { 0 }, full = { 0 };
    Lines ls = { 0 };
    int i, *step;
    g->b.w = w;
    g->d = d;
    g->b.wl = gen_word_label(&g->b, w);
    /* on addresses: only the loops that need no copy of their body (the 8086 addresses a table by
       its index almost as well) */
    step = ptr_loops(d, 1, loop_reg_ok, NULL);
    g->frame = 2 * (d->nslots + 2 * d->nloops);
    g->loops = xcalloc((size_t)d->nloops + 1, sizeof(ILoop));
    for (i = 0; i < d->code.n; i++) {
        ILoop *li = &g->loops[d->code.a[i].a];
        if (d->code.a[i].op != I_DO) continue;
        li->reg = loop_reg_ok(d, i, NULL);
        li->step = step[d->code.a[i].a];
        li->down = loop_end(d, i) >= 0 && !loop_uses_i(d, i);
    }
    free(step);
    for (;;) {
        g->b.klab = 0;
        g->b.last_file = NULL;
        g->b.reserved = 0;
        g->bp_ok = 0;
        vg_body(&g->b, d, &body);
        if (!g->frame || !body.s || strstr(body.s, "mov     bp,sp")) break;
        g->frame = 0;                           /* the index in DI, a constant limit: no frame, and the last call a jump */
        buf_free(&body);
        memset(&body, 0, sizeof body);
    }
    free(g->loops);
    g->loops = NULL;
    g->b.out = &full;
    buf_printf(&full, "\n; ---- %s", w->name);
    if (w->loc.file) buf_printf(&full, "   (%s:%d)", gen_base_name(w->loc.file), w->loc.line);
    buf_puts(&full, "\n");
    gen_lab(&g->b, "%s", g->b.wl);
    prologue(g);
    expand_body(g, body.s ? body.s : "", &full);
    lines_split(full.s, &ls);
    peephole(&ls);
    for (i = 0; i < ls.n; i++)
        if (ls.a[i][0]) { buf_puts(&g->b.o, ls.a[i]); buf_putc(&g->b.o, '\n'); }
    lines_free(&ls);
    buf_free(&body);
    buf_free(&full);
    g->b.out = &g->b.o;
}

/* the execution tokens of the DEFERs that are used as such: code that jumps through the cell */
static void gen_defer_stubs(I *g)
{
    int i;
    for (i = 0; i < g->b.p->words.n; i++) {
        Word *w = g->b.p->words.a[i];
        if (w->kind != W_DEFER || !w->reachable || !w->xt_taken) continue;
        buf_printf(&g->b.o, "\n; ---- %s, a DEFER\n%s:\n", w->name, gen_word_label(&g->b, w));
        ins(g, "jmp     [%s]", gen_defer_label(&g->b, w));
    }
}

/* ---------------------------------------------------------------- program */

static const char *line_end(const char *p) { const char *q = strchr(p, '\n'); return q ? q + 1 : p + strlen(p); }

/* the last instruction of [s, e) is not ret, retf, iret or jmp; data has no code after it */
static int falls_through(const char *s, const char *e)
{
    static const char *const ends[] = { "ret", "retf", "iret", "jmp", "db", "dw", "resb", "resw", NULL };
    char last[16] = "";
    const char *p = s;
    int k;
    while (p < e) {
        const char *le = line_end(p), *q = p;
        size_t n = 0;
        if (le > e) le = e;
        if (*q != ' ' && *q != '\t' && *q != ';') {     /* past a label */
            const char *c = q;
            while (c < le && *c != ':' && *c != ';') c++;
            if (c < le && *c == ':') q = c + 1;
        }
        while (q < le && (*q == ' ' || *q == '\t')) q++;
        while (q + n < le && isalpha((unsigned char)q[n]) && n < sizeof last - 1) n++;
        if (n) { memcpy(last, q, n); last[n] = 0; }
        p = le;
    }
    for (k = 0; ends[k]; k++) if (!strcmp(last, ends[k])) return 0;
    return 1;
}

static const char *const i86_builtin[] = { "rt_exit", "rt_bsp", "rt_bss", "rt_sp0", NULL };
static const AsmSyntax i86_syntax = { "db", "dw", "db", i86_builtin, falls_through, NULL, 0,
                                      "section .data", "section .text" };

static int i86_generate(Program *p, Analysis *an, Buf *out)
{
    I g;
    int i, small = p->model == MODEL_SMALL;
    const char *const *l;
    Buf head = { 0 };
    memset(&g, 0, sizeof g);
    g.b.p = p;
    g.b.an = an;
    g.b.syn = &i86_syntax;
    g.b.vops = &i86_vops;
    g.b.out = &g.b.o;
    for (i = 0; i < an->code.n; i++) gen_word(&g, an->code.a[i]);
    gen_defer_stubs(&g);
    buf_puts(&g.b.o, "\n; ======== data ========\n");
    gen_data(&g.b);
    gen_strings(&g.b);
    gen_runtime(&g.b);

    buf_puts(&head, "; Generated by pkforth " PKFORTH_VERSION ". NASM's syntax: pkforth -o file.bin assembles it, or nasm -f bin.\n");
    buf_printf(&head, "; %s: 16-bit cells. Data stack: TOS in BX, the rest at SI. Return stack: SP. Entry word: %s\n",
               is186() ? "80186" : "8086", p->entry->name);
    buf_printf(&head, "; Target: %s\n", p->plat->desc);
    buf_printf(&head, "; %s\n\n", small ? "Code and data in a segment each: DS = SS, the data's, follows the code." : "Code, data and stacks in one segment.");
    if (p->plat->include) buf_printf(&head, "%%include \"%s\"\n", p->plat->include);
    buf_printf(&head, "        cpu     %s\n", is186() ? "186" : "8086");
    buf_puts(&head, "        bits    16\n");
    buf_printf(&head, "        org     0%Xh\n", p->org);
    /* the data's offsets start at 16, not 0, which programs take for no address */
    buf_puts(&head, small ? "section .data align=16 vstart=16\n" : "section .data align=2\n");
    buf_puts(&head, "forth_data_start:\n");
    buf_puts(&head, "section .text\nforth_org:\n");
    if (p->plat->head) for (l = p->plat->head; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "\n");
    buf_puts(&head, "; ======== start: set up the segments and the stacks, run the entry word, return ========\n");
    buf_puts(&head, "forth_start:\n");
    buf_puts(&head, "        push    ds\n        push    es\n        mov     ax,cs\n");
    if (small)
        buf_printf(&head, "        add     ax,(forth_code_end - forth_org + %d)/16 - 1     ; the segment of the data, whose offsets start at 16\n", p->org + 15);
    buf_puts(&head, "        mov     ds,ax\n");
    buf_puts(&head, "        mov     [rt_bsp],sp             ; the caller's stack\n");
    buf_puts(&head, "        mov     [rt_bss],ss\n");
    buf_puts(&head, "        mov     ss,ax                   ; (no interrupt before the next instruction is done)\n");
    for (l = p->plat->start; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        cld\n");
    if (gen_names(&g.b, "rt_sp0")) buf_puts(&head, "        mov     [rt_sp0],si             ; the empty data stack\n");
    buf_puts(&head, "        xor     bx,bx                   ; the cell under it, in BX\n");
    buf_printf(&head, "        call    %s\n", gen_word_label(&g.b, p->entry));
    buf_puts(&head, "rt_exit:\n");
    for (l = p->plat->exit; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        mov     ss,[rt_bss]\n        mov     sp,[rt_bsp]\n");
    buf_printf(&head, "        pop     es\n        pop     ds\n        %s\n", p->plat->ret ? p->plat->ret : "ret");
    buf_puts(&head, "        section .data\n");
    buf_puts(&head, "rt_bsp: dw      0\n");
    buf_puts(&head, "rt_bss: dw      0\n");
    if (gen_names(&g.b, "rt_sp0")) buf_puts(&head, "rt_sp0: dw      0\n");
    buf_puts(&head, "        section .text\n");

    buf_puts(out, head.s);
    buf_puts(out, g.b.o.s ? g.b.o.s : "");
    buf_puts(out, "\nforth_code_end:\n        section .data\nforth_end:\n");
    buf_free(&head);
    return g_errors ? 1 : 0;
}

const Target target_8086 = { "8086", i86_generate };
