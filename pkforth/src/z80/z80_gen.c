/* z80_gen.c - Z80 code generation: the runtime model, the cells of a word, its prologue and
 * epilogue, the choice of its class, word assembly and the program. The rest of the back end:
 *   z80_prim.c    the generic code of each primitive, for the canonical stack
 *   z80_vstack.c  the virtual stack in HL, DE and BC: the Z80's operations for the engine
 *   z80_arith.c   arithmetic, logic and comparisons, specialised for constants and registers
 *   z80_mem.c     memory, the stack and output, specialised the same way
 *   z80_ir.c      the IR ops the engine leaves to the back end (z80_ir), the choice of the
 *                 specialised code (v_prim), DO loops, tail calls
 *   z80_peep.c    the assembly peephole passes
 *   z80.h         what they share (G, the generator's state)
 * What every back end shares (labels, comments, data, the runtime linker, loop analyses) is in
 * src/gen/, and so is the engine of the optimising generator (vgen.c: the virtual stack, the
 * layouts at labels, folding, the IR walk), which calls the Z80's operations (z80_vops).
 *
 * Runtime model: the data stack is SP with the top item in HL. A word is entered with
 * "call"; its return address therefore sits on top of the data stack. Depending on what
 * the word does, the return address is handled in one of four ways:
 *
 *   LEAF    only HL is used and no word is called: plain "ret".
 *   IX      the stack is used but no word is called: "pop ix" ... "jp (ix)".
 *   STATIC  words are called, not recursive: "pop ix / ld (w_x__ret),ix" ... "ld ix,(..) / jp (ix)".
 *   RSTACK  recursive (or re-entered through EXECUTE/DEFER): a frame on the memory return
 *           stack rt_rp holds the return address, the >R cells and the loop parameters.
 *
 * >R cells and DO-loop parameters of non-recursive words live in static cells next to
 * the word. Runtime routines take their arguments in registers and keep IX.
 */
#include "../version.h"
#include "z80.h"

static const char *cls_name[] = { "leaf", "ix", "static", "rstack", "keep" };

/* ---------------------------------------------------------------- return-stack cells */

int cell_off(G *g, int kind, int k)
{
    int base = 2;
    if (kind == CELL_SLOT) return base + 2 * k;
    base += 2 * g->b.w->def->nslots;
    return base + 4 * k + (kind == CELL_LIM ? 2 : 0);
}

const char *cell_name(G *g, int kind, int k)
{
    static Buf t[2];                        /* the last two stay valid */
    static int n;
    Buf *o = &t[n++ & 1];
    o->n = 0;
    buf_printf(o, "%s__%s%d", g->b.wl, kind == CELL_SLOT ? "r" : kind == CELL_IDX ? "i" : "l", k);
    return o->s;
}

/* load cell into rr ("hl", "de", "bc") */
void cell_ld(G *g, const char *rr, int kind, int k)
{
    if (g->cls == C_RSTACK) {
        int o = cell_off(g, kind, k);
        ins(g, "ld      ix, (rt_rp)");
        ins(g, "ld      %c, (ix+%d)", rr[1], o);
        ins(g, "ld      %c, (ix+%d)", rr[0], o + 1);
    } else ins(g, "ld      %s, (%s)", rr, cell_name(g, kind, k));
}

void cell_st(G *g, const char *rr, int kind, int k)
{
    if (g->cls == C_RSTACK) {
        int o = cell_off(g, kind, k);
        ins(g, "ld      ix, (rt_rp)");
        ins(g, "ld      (ix+%d), %c", o, rr[1]);
        ins(g, "ld      (ix+%d), %c", o + 1, rr[0]);
    } else ins(g, "ld      (%s), %s", cell_name(g, kind, k), rr);
}

/* ---------------------------------------------------------------- prologue / epilogue */

static void prologue(G *g)
{
    switch (g->cls) {
    case C_LEAF: break;
    case C_IX: ins(g, "pop     ix"); break;
    case C_STATIC:
        ins(g, "pop     ix");
        ins(g, "ld      (%s__ret), ix", g->b.wl);
        break;
    case C_KEEP: break;
    case C_RSTACK:
        ins(g, "pop     de");
        ins(g, "ld      ix, (rt_rp)");
        ins(g, "ld      bc, %d", -g->frame);
        ins(g, "add     ix, bc");
        ins(g, "ld      (rt_rp), ix");
        ins(g, "ld      (ix+0), e");
        ins(g, "ld      (ix+1), d");
        break;
    }
}

static void epilogue(G *g)
{
    switch (g->cls) {
    case C_LEAF: case C_KEEP: ins(g, "ret"); break;
    case C_IX: ins(g, "jp      (ix)"); break;
    case C_STATIC:
        ins(g, "ld      ix, (%s__ret)", g->b.wl);
        ins(g, "jp      (ix)");
        break;
    case C_RSTACK:
        ins(g, "ld      ix, (rt_rp)");
        ins(g, "ld      e, (ix+0)");
        ins(g, "ld      d, (ix+1)");
        ins(g, "ld      bc, %d", g->frame);
        ins(g, "add     ix, bc");
        ins(g, "ld      (rt_rp), ix");
        ins(g, "push    de");
        ins(g, "ret");
        break;
    }
}

/* ---------------------------------------------------------------- word assembly */

static int has_sp(const char *t)
{
    const char *p = t;
    while ((p = strstr(p, "sp")) != NULL) {
        int before = p > t && (isalnum((unsigned char)p[-1]) || p[-1] == '_');
        int after = isalnum((unsigned char)p[2]) || p[2] == '_';
        if (!before && !after) return 1;
        p += 2;
    }
    return 0;
}

/* The routines that take their operands off the data stack themselves (the --size floating-
 * point stubs, fop2.asm and fop_*.asm; F.SCALE; f64's limbs, f64limb.asm): a word that calls one
 * uses SP, so it cannot be a leaf, whose return address would be taken as an operand. */
static int rt_pops(const char *t)
{
    static const char *r[] = { "rt_fplus", "rt_fminus", "rt_fstar", "rt_fslash", "rt_ftrunc", "rt_floor",
                               "rt_fround", "rt_dtof", "rt_ftod", "rt_fscale", "rt_nadd", "rt_nsub",
                               "rt_nmuls", "rt_nmuladd", "rt_nmulsub", "rt_nshl", "rt_nshr", "rt_ncmp",
                               "rt_ndivs" };
    size_t i;
    if (strncmp(t, "call", 4)) return 0;
    t += 4;
    while (*t == ' ' || *t == '\t') t++;
    for (i = 0; i < sizeof r / sizeof *r; i++) {
        size_t n = strlen(r[i]);
        if (!strncmp(t, r[i], n) && !(isalnum((unsigned char)t[n]) || t[n] == '_')) return 1;
    }
    return 0;
}

/* Does the body use the data stack (SP) or call Forth words? */
static void scan_body(const char *body, int *uses_sp, int *calls)
{
    const char *p = body;
    *uses_sp = *calls = 0;
    while (*p) {
        const char *e = strchr(p, '\n');
        static Buf lb;
        const char *line;
        size_t n = e ? (size_t)(e - p) : strlen(p), i;
        lb.n = 0;
        buf_putc(&lb, 0);
        lb.n = 0;
        for (i = 0; i < n; i++) buf_putc(&lb, p[i]);
        line = lb.s;
        if (line[0] == ' ') {
            const char *t = line;
            while (*t == ' ') t++;
            if (!strncmp(t, "push", 4) || !strncmp(t, "pop", 3) || has_sp(t) || rt_pops(t)) *uses_sp = 1;
            if (!strncmp(t, MARK_CODE, strlen(MARK_CODE))) *uses_sp = 1;       /* a CODE block may */
            if (!strncmp(t, "call    w_", 10) || strstr(t, "rt_exec_de") || strstr(t, "rt_catch")) *calls = 1;
            if (!strncmp(t, "call", 4) && strstr(t, "w_")) *calls = 1;
        }
        p = e ? e + 1 : p + n;
    }
}

/* Expand the EXIT / TAIL markers for the chosen class. */
static void expand_body(G *g, const char *body, Buf *out)
{
    const char *p = body;
    Buf *saved = g->b.out;
    g->b.out = out;
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        if (!strncmp(p, MARK_EXIT, strlen(MARK_EXIT))) epilogue(g);
        else if (!strncmp(p, MARK_TAIL, strlen(MARK_TAIL))) {
            int k = (int)(n - strlen(MARK_TAIL));
            const char *t = p + strlen(MARK_TAIL);
            if (g->cls == C_LEAF || g->cls == C_KEEP) ins(g, "jp      %.*s", k, t);
            else if (g->cls == C_IX) { ins(g, "push    ix"); ins(g, "jp      %.*s", k, t); }
            else { ins(g, "call    %.*s", k, t); epilogue(g); }
        } else {
            size_t i;
            for (i = 0; i < n; i++) buf_putc(out, p[i]);
            buf_putc(out, '\n');
        }
        p = e ? e + 1 : p + n;
    }
    g->b.out = saved;
}


/* Can the index of the DO loop starting at i live in BC? Only for innermost loops
 * whose body calls nothing and uses only operations that leave BC alone. */
static int bc_safe_prim(int p)
{
            switch (p) {
            case P_DUP: case P_DROP: case P_SWAP: case P_OVER: case P_NIP: case P_TUCK: case P_TWODUP:
            case P_ROT: case P_MROT:
            case P_TWODROP: case P_PLUS: case P_MINUS: case P_AND: case P_OR: case P_XOR: case P_EQ:
            case P_NE: case P_LT: case P_GT: case P_ULT: case P_UGT: case P_ZEQ: case P_ZNE: case P_ZLT:
            case P_ZGT: case P_INC: case P_DEC: case P_INC2: case P_DEC2: case P_TWOSTAR: case P_TWOSLASH:
            case P_NEGATE: case P_INVERT: case P_ABS: case P_CELLS: case P_CELLPLUS: case P_CHARPLUS:
            case P_CHARS: case P_ALIGNED: case P_FETCH: case P_CFETCH: case P_STORE: case P_CSTORE:
            case P_PSTORE: case P_EMIT: case P_CR: case P_SPACE: case P_PAGE: case P_MAX: case P_MIN:
            case P_UMAX: case P_UMIN: case P_ON: case P_OFF: case P_COUNT: case P_STOD: case P_DZEQ:
            case P_DZLT: case P_XFETCH: case P_YFETCH: case P_XSTORE: case P_YSTORE: case P_ATXY:
            case P_PICK: case P_DEPTH: case P_PAD: case P_TIB: case P_BASE: case P_FABS: case P_FNEGATE:
            case P_QDUP: case P_TWOFETCH: case P_TWOSTORE: case P_TWOOVER: case P_WITHIN:
            case P_LSHIFT: case P_RSHIFT:   /* rt_lshift, rt_rshift: A, E and HL only */
            case P_STAR:                    /* rt_mul between push bc and pop bc */
                return 1;
            default:
                return 0;
            }
}


/* The op at j leaves BC alone: a BC-safe primitive, or a multiplication or division by a
 * literal that its fast path handles in HL and DE (v_star, v_div), without rt_mul or rt_sdiv. */
static int bc_safe_op(G *g, Def *d, int j)
{
    Ir *x = &d->code.a[j], *l = j > 0 ? &d->code.a[j - 1] : NULL;
    if (bc_safe_prim(x->a)) return 1;
    if (!l || l->op != I_LIT || l->v.sym) return 0;
    if (x->a == P_STAR) return star_bytes(cell_of(l->v.n), g->b.p->opt_size) > 0;
    if (x->a == P_SLASH || x->a == P_MOD || x->a == P_SLMOD) return div_fast(cell_of(l->v.n), g->b.p->opt_size);
    return 0;
}

static int bc_loop_ok(Def *d, int i, void *ctx)
{
    G *g = ctx;
    int id = d->code.a[i].a, j;
    for (j = i + 1; j < d->code.n; j++) {
        Ir *x = &d->code.a[j];
        switch (x->op) {
        case I_LOOP: if (x->a == id) return 1; return 0;
        case I_PLOOP: case I_DO: case I_CALL: return 0;
        case I_PRIM: if (!bc_safe_op(g, d, j)) return 0; break;
        default: break;
        }
    }
    return 0;
}


/* >R values in BC: a >R whose value is used (R@, R>) only by BC-safe code with no calls
 * and no loops, outside any loop that keeps its index in BC. Marks rbc[]. */
static void choose_rslots(G *g, Def *d)
{
    int i, j, busy_until = -1;
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        int end = -1, ok = 1, s;
        if (x->op != I_RPUSH || i <= busy_until) continue;
        s = x->a;
        for (j = i + 1; j < d->code.n; j++) {        /* last use before the slot is pushed again */
            Ir *y = &d->code.a[j];
            if (y->op == I_RPUSH && y->a == s) break;
            if ((y->op == I_RPOP || y->op == I_RFETCH) && y->a == s) end = j;
        }
        if (end < 0 || held_to(d, i, end) != end || !held_alone(d, i, end)) continue;
        if (d->rsplit && j < d->code.n) continue;   /* pushed again later: with R> in several
                                                       branches, the uses cannot be told apart */
        for (j = i + 1; j < end && ok; j++) {
            Ir *y = &d->code.a[j];
            switch (y->op) {
            case I_DO: case I_LOOP: case I_PLOOP: case I_CALL: ok = 0; break;
            case I_PRIM: if (!bc_safe_op(g, d, j)) ok = 0; break;
            default: break;
            }
        }
        if (!ok) continue;
        /* not inside a loop whose index is in BC */
        for (j = i; j >= 0; j--) {
            Ir *y = &d->code.a[j];
            if (y->op == I_LOOP && j < i) break;
            if (y->op == I_DO) { if (g->loops[y->a].in_bc) ok = 0; break; }
        }
        if (!ok) continue;
        g->rbc[i] = 1;
        for (j = i + 1; j <= end; j++) {
            Ir *y = &d->code.a[j];
            if ((y->op == I_RPOP || y->op == I_RFETCH) && y->a == s) g->rbc[j] = 1;
        }
        g->rbc[end] = 2;
        busy_until = end;
    }
}


/* Generate the code of word w (its IR already guarded by guard_ptr_loops) into ls, and the
 * whole text into full. Can run several times for one word: gen_word tries loops both ways. */
static void gen_code(G *g, Word *w, Lines *ls, Buf *full)
{
    Def *d = w->def;
    Buf body = { 0 };
    int i, uses_sp, calls;
    g->b.klab = 0;
    g->frame = 2 + 2 * d->nslots + 4 * d->nloops;
    g->b.last_file = NULL;
    g->cls = w->recursive ? C_RSTACK : C_STATIC;
    if (stack_effect_known(w) && w->fx_net == 0 && w->fx_min >= -1 && !w->fx_peek && !w->fx_throw
        && !(w->recursive && g->frame > 2))
        g->cls = C_KEEP;
    g->loops = xcalloc((size_t)d->nloops + 1, sizeof(LoopInfo));
    g->b.reserved = 0;
    for (i = 0; i < d->code.n; i++)
        if (d->code.a[i].op == I_DO) {
            LoopInfo *li = &g->loops[d->code.a[i].a];
            li->in_bc = bc_loop_ok(d, i, g) && !g->force_mem[d->code.a[i].a];
            li->countdown = li->in_bc && !loop_uses_i(d, i);
            if (li->in_bc && !li->countdown && !g->noptr[d->code.a[i].a]) li->ptr = ptr_loop(d, i, &li->base, &li->scale);
        }
    g->rbc = xcalloc((size_t)d->code.n + 1, 1);
    choose_rslots(g, d);
    g->b.late_k = xcalloc((size_t)d->nlabels + 1, 1);
    do {                                        /* until no loop's test loads items for its jump back */
        buf_free(&body);
        g->b.klab = 0;
        g->b.last_file = NULL;
        g->b.reserved = 0;
        vg_body(&g->b, d, &body);
    } while (g->b.late_again);
    free(g->b.late_k);
    g->b.late_k = NULL;
    free(g->loops);
    g->loops = NULL;
    free(g->rbc);
    g->rbc = NULL;
    if (!w->recursive && g->cls != C_KEEP) {
        scan_body(body.s ? body.s : "", &uses_sp, &calls);
        g->cls = calls ? C_STATIC : uses_sp ? C_IX : C_LEAF;
        /* a tail call needs no saved return address when it is the only call */
    }
    g->b.out = full;
    buf_printf(full, "\n; ---- %s", w->name);
    if (w->loc.file) buf_printf(full, "   (%s:%d)", gen_base_name(w->loc.file), w->loc.line);
    buf_printf(full, "   [%s]\n", cls_name[g->cls]);
    lab(g, "%s", g->b.wl);
    prologue(g);
    expand_body(g, body.s ? body.s : "", full);
    lines_split(full->s, ls);
    peephole_asm(ls);
    push_in_body(ls);
    redundant_loads(&g->b, ls);
    use_djnz(ls);
    if (g->b.p->opt_size) use_jr(ls);
    buf_free(&body);
}


/* One turn of the loop whose index may go to BC, generated with the current choices. */
static long trial_cost(G *g, Word *w, int top)
{
    Lines ls = { 0 };
    Buf full = { 0 };
    long c;
    Buf *keep = g->b.out;
    gen_code(g, w, &ls, &full);
    g->b.out = keep;
    c = lines_loop_cost(&ls, g->b.wl, top, tstates);
    lines_free(&ls);
    buf_free(&full);
    return c;
}

static void gen_word(G *g, Word *w)
{
    Def *d = w->def;
    Buf full = { 0 };
    Lines ls = { 0 };
    int i, j;
    g->b.w = w;
    g->noptr = guard_ptr_loops(d, g->b.p->opt_size, bc_loop_ok, g);
    g->b.wl = word_label(g, w);
    /* A loop index in BC saves the memory accesses of LOOP and I, but leaves only HL and DE for
     * the stack: a body that needs a third register then pushes and pops on every turn. Each
     * loop that could keep its index in BC is generated both ways, and keeps the cheaper. */
    g->force_mem = xcalloc((size_t)d->nloops + 1, 1);
    for (i = 0; i < d->code.n; i++) {
        int id, top = -1;
        long in_bc, in_mem;
        if (d->code.a[i].op != I_DO || !bc_loop_ok(d, i, g)) continue;
        id = d->code.a[i].a;
        for (j = i + 1; j < d->code.n; j++)
            if (d->code.a[j].op == I_LOOP && d->code.a[j].a == id) { top = d->code.a[j].b; break; }
        if (top < 0) continue;
        in_bc = trial_cost(g, w, top);
        g->force_mem[id] = 1;
        in_mem = trial_cost(g, w, top);
        /* the estimate takes both sides of an IF to run as often: memory only when it is
           cheaper by more than 2 %, otherwise BC, which saves the cells */
        if (in_mem * 100 > in_bc * 98) g->force_mem[id] = 0;
    }
    gen_code(g, w, &ls, &full);
    free(g->force_mem);
    g->force_mem = NULL;
    free(g->noptr);
    g->noptr = NULL;
    for (i = 0; i < ls.n; i++) {
        if (ls.a[i][0]) { buf_puts(&g->b.o, ls.a[i]); buf_putc(&g->b.o, '\n'); }
        free(ls.a[i]);
    }
    free(ls.a);
    g->b.out = &g->b.o;
    /* static cells that the code uses */
    if (g->cls != C_RSTACK) {
        const char *t = full.s ? full.s : "";
        if (g->cls == C_STATIC) buf_printf(&g->b.vars, "%s__ret: defw 0\n", g->b.wl);
        for (i = 0; i < d->nslots; i++)
            if (gen_names_label(t, cell_name(g, CELL_SLOT, i))) buf_printf(&g->b.vars, "%s: defw 0\n", cell_name(g, CELL_SLOT, i));
        for (i = 0; i < d->nloops; i++) {
            if (gen_names_label(t, cell_name(g, CELL_IDX, i))) buf_printf(&g->b.vars, "%s: defw 0\n", cell_name(g, CELL_IDX, i));
            if (gen_names_label(t, cell_name(g, CELL_LIM, i))) buf_printf(&g->b.vars, "%s: defw 0\n", cell_name(g, CELL_LIM, i));
        }
    }
    buf_free(&full);
}

/* Whether the code of [s, e) can run off its end: its last instruction is not ret, reti, retn,
 * or a jp or jr without a condition. */
static const char *line_end(const char *p) { const char *e = strchr(p, '\n'); return e ? e + 1 : p + strlen(p); }

static int falls_through(const char *s, const char *e)
{
    char last[64] = "";
    const char *p = s;
    while (p < e) {
        const char *le = line_end(p), *q = p;
        char ins[64];
        size_t n = 0;
        if (le > e) le = e;
        if (strncmp(q, "rt_", 3) == 0) {            /* skip the label */
            while (q < le && *q != ':') q++;
            if (q < le) q++;
        }
        for (; q < le && *q != ';'; q++) {          /* the code: lower case, blanks collapsed */
            int ch = tolower((unsigned char)*q);
            if (ch == '\t' || ch == '\r' || ch == '\n') ch = ' ';
            if (ch == ' ' && (n == 0 || ins[n - 1] == ' ')) continue;
            if (n < sizeof ins - 1) ins[n++] = (char)ch;
        }
        while (n && ins[n - 1] == ' ') n--;
        ins[n] = 0;
        if (n) strcpy(last, ins);
        p = le;
    }
    if (!strcmp(last, "ret") || !strcmp(last, "reti") || !strcmp(last, "retn")) return 0;
    if ((!strncmp(last, "jp ", 3) || !strncmp(last, "jr ", 3)) && !strchr(last, ',')) return 0;
    return 1;
}

/* ---------------------------------------------------------------- program */

static const char *const z80_builtin[] = { "rt_exit", "rt_bsp", "rt_sp0", "rt_rp", "rt_bp", "rt_b0", NULL };
static const AsmSyntax z80_syntax = { "defb", "defw", "defm", z80_builtin, falls_through, NULL, 0, NULL, NULL };

static int z80_generate(Program *p, Analysis *an, Buf *out)
{
    G g;
    int i;
    const char *const *l;
    Buf head = { 0 };
    memset(&g, 0, sizeof g);
    g.b.p = p;
    g.b.an = an;
    g.b.syn = &z80_syntax;
    g.b.vops = &z80_vops;
    g.b.out = &g.b.o;

    for (i = 0; i < an->code.n; i++) {
        Def *d = an->code.a[i]->def;
        int j;
        for (j = 0; d && j < d->code.n; j++)
            if (d->code.a[j].op == I_PRIM && d->code.a[j].a == P_CATCH) g.catching = 1;
    }
    stack_effects(p, an);
    for (i = 0; i < an->code.n; i++) gen_word(&g, an->code.a[i]);
    buf_puts(&g.b.o, "\n; ======== data ========\n");
    gen_data(&g.b);
    gen_strings(&g.b);
    if (g.b.vars.n) {
        buf_puts(&g.b.o, "\n; ---- return addresses, >R cells and loop parameters\n");
        buf_puts(&g.b.o, g.b.vars.s);
    }
    gen_runtime(&g.b);

    buf_printf(&head, "; Generated by pkforth " PKFORTH_VERSION ". Zilog's syntax: pkforth -o file.bin assembles it, and z88dk-z80asm -b file.asm.\n");
    buf_printf(&head, "; Data stack: SP, top of stack in HL. Entry word: %s\n", p->entry->name);
    buf_printf(&head, "; Target: %s\n\n", p->plat->desc);
    if (p->plat->include) buf_printf(&head, "        include \"%s\"\n", p->plat->include);
    buf_printf(&head, "        org     %04Xh\n", p->org);
    if (p->plat->head) {
        const char *const *hl;
        for (hl = p->plat->head; *hl; hl++) buf_printf(&head, "%s\n", *hl);
    }
    buf_puts(&head, "\n");
    buf_puts(&head, "; ======== start: set up the stacks, run the entry word, return ========\n");
    buf_puts(&head, "forth_start:\n");
    buf_puts(&head, "        ld      (rt_bsp), sp            ; BASIC / monitor stack\n");
    for (l = p->plat->start; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        ld      hl, 0\n");
    buf_puts(&head, "        push    hl                      ; a spare cell under the empty stack\n");
    if (gen_names(&g.b, "rt_sp0")) buf_puts(&head, "        ld      (rt_sp0), sp            ; the empty data stack\n");
    if (an->uses_rstack) {
        buf_printf(&head, "        ld      hl, %d\n", -p->dstack);
        buf_puts(&head, "        add     hl, sp\n");
        buf_puts(&head, "        ld      (rt_rp), hl             ; return stack below the data stack\n");
    }
    if (strstr(g.b.o.s, "rt_bp")) {       /* BASIC's numbers (--float bcd): their stack below the others */
        buf_printf(&head, "        ld      hl, %d\n", -(p->dstack + (an->uses_rstack ? p->rstack : 0) + 8 * p->fstack + 8));
        buf_puts(&head, "        add     hl, sp\n");
        buf_printf(&head, "        ld      (rt_bp), hl             ; float stack: %d numbers, rt_bp = the top one\n", p->fstack);
        if (strstr(g.b.o.s, "rt_b0")) buf_puts(&head, "        ld      (rt_b0), hl             ; the empty float stack, for FDEPTH\n");
    }
    buf_printf(&head, "        call    %s\n", word_label(&g, p->entry));
    buf_puts(&head, "rt_exit:\n");
    buf_puts(&head, "        ld      sp, (rt_bsp)\n");
    for (l = p->plat->exit; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        ret\n");
    buf_puts(&head, "rt_bsp: defw    0\n");
    if (gen_names(&g.b, "rt_sp0")) buf_puts(&head, "rt_sp0: defw    0\n");
    if (an->uses_rstack || strstr(g.b.o.s, "rt_rp")) buf_puts(&head, "rt_rp:  defw    0\n");
    if (strstr(g.b.o.s, "rt_bp")) buf_puts(&head, "rt_bp:  defw    0\n");
    if (strstr(g.b.o.s, "rt_b0")) buf_puts(&head, "rt_b0:  defw    0\n");

    buf_puts(out, head.s);
    buf_puts(out, g.b.o.s ? g.b.o.s : "");
    buf_puts(out, "\nforth_end:\n");
    buf_free(&head);
    return g_errors ? 1 : 0;
}

const Target target_z80 = { "z80", z80_generate };
