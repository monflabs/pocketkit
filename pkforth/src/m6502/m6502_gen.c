/* m6502_gen.c - code generation for MOS Technology's 6502 (NMOS): 16-bit cells, low byte first
 * (the 6502's own order for addresses). The assembly is MOS's mnemonics and operands in the
 * syntax of TASM with its 6502 table, which pkforth's own assembler (src/asm/m6502asm.c) takes.
 *
 * Runtime model (the conventions of rt/6502/):
 *   zr0-zr5  the virtual stack's registers, pairs of zero-page bytes, low byte first; zr0 is
 *          the top of the data stack (TOS)
 *   X      the rest of the data stack: its low bytes at rt_dlo,X, its high bytes at rt_dhi,X
 *          (two page-aligned arrays of 256 bytes), the second item at X, the third at X+1...;
 *          the stack grows down. A push is DEX, STA rt_dlo,X, STA rt_dhi,X; a pop LDA rt_dlo,X,
 *          LDA rt_dhi,X, INX. rt_sp0 holds X of the empty stack.
 *   S      the return stack, the processor's (page 1): return addresses only.
 *   >R cells and DO loop parameters: static cells (w_NAME__f) for a word that is not
 *          recursive, reached at their address; a frame at zfp, a zero-page pointer to memory
 *          that grows down, for a recursive word, reached through (zfp),Y.
 *   zi0-zi2, zk0-zk2  the index and the limit of DO loops whose body calls no word: three
 *          nested ones keep their index in the zero page (or a count of their turns, or an
 *          address in a table)
 *   zs0, zs1  two >R values used by code that runs no other word
 *   A, Y, zw, zt  scratch: runtime routines may change them, and zr1-zr5 (rt_emit keeps every
 *          register and every zero-page byte).
 *
 * The code is made by the optimising generator's engine (src/gen/vgen.c): between calls, the
 * top items of the stack stay in zr0-zr5, as constants, or as a condition in the flags, and
 * the operations work on them there (m6502_opt.c). This file gives the engine the 6502's
 * instructions (s_vops) and the IR ops that are the back end's own (s_ir): primitives, DO
 * loops, I, >R, R@ and R>. A peephole pass removes a push followed by a pop, a load of what A
 * already holds, and a jump to the next line. Branches have no size: the assembler makes a
 * branch that does not reach the opposite branch over a JMP.
 */
#include "../version.h"
#include "m6502.h"

const char *rn[] = { "zr0", "zr1", "zr2", "zr3", "zr4", "zr5", "zi0", "zi1", "zi2", "zs0", "zs1" };

/* conditions: the suffix of a branch (BEQ, BCC...) */
const char *inv_cc(const char *cc)
{
    static const char *const pairs[][2] = { { "eq", "ne" }, { "cs", "cc" }, { "mi", "pl" }, { "vs", "vc" } };
    size_t i;
    for (i = 0; i < sizeof pairs / sizeof pairs[0]; i++) {
        if (!strcmp(cc, pairs[i][0])) return pairs[i][1];
        if (!strcmp(cc, pairs[i][1])) return pairs[i][0];
    }
    return "eq";
}

/* ---------------------------------------------------------------- the engine's operations
 * A load (LDA, LDY, DEX, INX) changes N and Z, never C or V: while a condition on N or Z is
 * live, a move keeps the flags on the processor's stack (PHP ... PLP). */

static int nz_live(Gen *g) { return g->flags_live && ((S *)g)->nzcc; }
static void sr_save(Gen *g) { if (nz_live(g)) gen_ins(g, "php"); }
static void sr_restore(Gen *g) { if (nz_live(g)) gen_ins(g, "plp"); }

/* push and pop are written %push N and %pop N, for the peephole pass, then expanded */
static void op_push(Gen *g, int r) { sr_save(g); gen_ins(g, "%%push %d", r); sr_restore(g); }
static void op_pop(Gen *g, int r) { sr_save(g); gen_ins(g, "%%pop %d", r); sr_restore(g); }

/* the low and high bytes of v, as immediate operands */
static const char *imm(Gen *g, Value v, int hi)
{
    static Buf t[4];
    static int n;
    Buf *o = &t[n++ & 3];
    o->n = 0;
    if (v.sym) buf_printf(o, hi ? "#(%s) >> 8" : "#(%s) & $FF", gen_val_expr(g, v));
    else buf_printf(o, "#%d", (int)(hi ? (cell_of(v.n) >> 8) & 0xFF : cell_of(v.n) & 0xFF));
    return o->s;
}

/* the two bytes of v into the bytes at dst and dst+1, through A (one load when they are equal) */
static void put_value(Gen *g, Value v, const char *dst_lo, const char *dst_hi)
{
    const char *lo = imm(g, v, 0), *hi = imm(g, v, 1);
    gen_ins(g, "lda     %s", lo);
    gen_ins(g, "sta     %s", dst_lo);
    if (strcmp(lo, hi)) gen_ins(g, "lda     %s", hi);
    gen_ins(g, "sta     %s", dst_hi);
}

static void op_push_const(Gen *g, Value v, int f)
{
    (void)f;
    sr_save(g);
    gen_ins(g, "dex");
    put_value(g, v, "rt_dlo,x", "rt_dhi,x");
    sr_restore(g);
}

static void op_drop_mem(Gen *g) { sr_save(g); gen_ins(g, "inx"); sr_restore(g); }

static void op_mov(Gen *g, int d, int s)
{
    sr_save(g);
    gen_ins(g, "%%mov %d,%d", d, s);
    sr_restore(g);
}

static int op_xchg(Gen *g, int a, int b)
{
    sr_save(g);
    gen_ins(g, "lda     %s", rn[a]); gen_ins(g, "ldy     %s", rn[b]); gen_ins(g, "sta     %s", rn[b]); gen_ins(g, "sty     %s", rn[a]);
    gen_ins(g, "lda     %s+1", rn[a]); gen_ins(g, "ldy     %s+1", rn[b]); gen_ins(g, "sta     %s+1", rn[b]); gen_ins(g, "sty     %s+1", rn[a]);
    sr_restore(g);
    return 1;
}

static void op_ld_const(Gen *g, int r, Value v)
{
    char lo[16], hi[16];
    snprintf(lo, sizeof lo, "%s", rn[r]);
    snprintf(hi, sizeof hi, "%s+1", rn[r]);
    sr_save(g);
    put_value(g, v, lo, hi);
    sr_restore(g);
}

/* r = cc ? -1 : 0. On C, without a branch: LDA #0 then SBC #0 gives FFh when C is clear */
static void op_cond_to_reg(Gen *g, const char *cc, int r)
{
    if (!strcmp(cc, "cc") || !strcmp(cc, "cs")) {
        gen_ins(g, "lda     #0");
        gen_ins(g, "sbc     #0");
        if (!strcmp(cc, "cs")) gen_ins(g, "eor     #$FF");
    } else {
        int k1 = gen_newlab(g), k2 = gen_newlab(g);
        gen_ins(g, "b%s     %s__k%d", inv_cc(cc), g->wl, k1);
        gen_ins(g, "lda     #$FF");
        gen_ins(g, "bne     %s__k%d", g->wl, k2);
        gen_klabel(g, k1);
        gen_ins(g, "lda     #0");
        gen_klabel(g, k2);
    }
    gen_ins(g, "sta     %s", rn[r]);
    gen_ins(g, "sta     %s+1", rn[r]);
}

static void op_jump(Gen *g, const char *cc, int Lb)
{
    if (cc) gen_ins(g, "b%s     %s__%d", cc, g->wl, Lb);
    else gen_ins(g, "jmp     %s__%d", g->wl, Lb);
}

static void op_call(Gen *g, Word *w) { gen_ins(g, "jsr     %s", gen_word_label(g, w)); }

/* CALL ; EXIT is a jump when the word has no frame to free */
static int tail_ok(Gen *g, Def *d, int i)
{
    return !((S *)g)->frame && i + 1 < d->code.n && d->code.a[i].op == I_CALL && d->code.a[i + 1].op == I_EXIT;
}

static void s_ir(Gen *gb, Def *d, int i);

static const int s_order[] = { 0, 1, 2, 3, 4, 5 };
static const int s_more[] = { 2, 3 };       /* a loop start's third and fourth items */

static const VOps s_vops = {
    TOS, 1, s_order, NREGS,
    op_push, op_pop, op_push_const, op_drop_mem, op_mov, op_xchg, op_ld_const, op_cond_to_reg, inv_cc,
    v_test_zero, "eq", op_jump, op_call, tail_ok, s_ir, NULL, s_more, 2, 0, 1, 0,
};

/* ---------------------------------------------------------------- IR ops */

static void prologue(S *m)
{
    int k;
    if (!m->frame) return;
    k = newk(m);
    ins(m, "lda     zfp"); ins(m, "sec"); ins(m, "sbc     #%d", m->frame); ins(m, "sta     zfp");
    ins(m, "bcs     %s__k%d", m->b.wl, k); ins(m, "dec     zfp+1");
    klabel(m, k);
}

static void epilogue(S *m)
{
    if (m->frame) {
        int k = newk(m);
        ins(m, "lda     zfp"); ins(m, "clc"); ins(m, "adc     #%d", m->frame); ins(m, "sta     zfp");
        ins(m, "bcc     %s__k%d", m->b.wl, k); ins(m, "inc     zfp+1");
        klabel(m, k);
    }
    ins(m, "rts");
}

static void jump(S *m, const char *cc, int Lb) { op_jump(&m->b, cc, Lb); }

/* the generic code of a primitive, on the canonical stack */
static void ir_prim(S *m, Def *d, int i)
{
    Ir *x = &d->code.a[i];
    int used;
    /* flag c OR / AND, with c a condition in the flags and the flag (-1 or 0) in a register:
       the result's low byte in A, its truth in Z. A load keeps C and V, so on them it can come
       before the branch; on N or Z the branch comes first. */
    if ((x->a == P_OR || x->a == P_AND) && nvs >= 2 && top(0)->kind == IT_COND && top(1)->kind == IT_REG
        && below_is_flag(d, i)) {
        const char *cc = top(0)->cc, *take = x->a == P_OR ? cc : inv_cc(cc);   /* the branch to the constant */
        const char *k_val = x->a == P_OR ? "#$FF" : "#0";
        int r = top(1)->r, kd = newk(m);
        vdrop(); vdrop();
        if (cc[0] == 'c' || cc[0] == 'v') {
            ins(m, "lda     %s", k_val);
            bk(m, take, kd);
            ins(m, "lda     %s", rn[r]);
        } else {
            int kc = newk(m);
            bk(m, take, kc);
            ins(m, "lda     %s", rn[r]);
            bk(m, NULL, kd);
            klabel(m, kc);
            ins(m, "lda     %s", k_val);
        }
        klabel(m, kd);
        cond(m, "ne");
        return;
    }
    if (x->a == P_FETCH && (used = v_fetch_op(m, d, i)) > 0) { m->b.skip_ops = used; return; }
    if (x->a == P_CFETCH && (used = v_cfetch_test(m, d, i)) >= 0) { m->b.skip_ops = used; return; }
    if (v_prim(m, (Prim)x->a)) return;
    flush(m);
    gen_prim(m, (Prim)x->a, x->loc);
    nvs = 0;
    vpush_reg(TOS);
}

/* ---- the cells of >R and of DO loops: static (an address), or in the frame (through
   (zfp),Y); zero-page registers for the loops that have one */

/* A = the byte at off of the word's cells (Y changed with a frame) */
static void cell_lda(S *m, int off)
{
    if (m->stat) ins(m, "lda     %s", cell_at(m, off));
    else { ins(m, "ldy     #%d", off); ins(m, "lda     (zfp),y"); }
}

static void cell_sta(S *m, int off)
{
    if (m->stat) ins(m, "sta     %s", cell_at(m, off));
    else { ins(m, "ldy     #%d", off); ins(m, "sta     (zfp),y"); }
}

/* the item on top into the cell at off, and off the stack */
static void cell_store(S *m, int off)
{
    Item *t;
    int hi;
    materialize(m);
    if (!fill(m, 1)) flush(m);
    t = top(0);
    for (hi = 0; hi < 2; hi++) {
        lda_item(m, t, hi);
        if (m->stat || hi == 0) cell_sta(m, off + hi);
        else { ins(m, "iny"); ins(m, "sta     (zfp),y"); }
    }
    vdrop();
}

/* a free register for a new item: one, spilling the bottom item if needed */
static int new_reg(S *m)
{
    materialize(m);
    if (nvs >= VS_MAX - 1) vg_spill_bottom(&m->b);
    return get_free(m, 0, 0);
}

/* the cell at off onto the stack */
static void cell_load(S *m, int off)
{
    int r = new_reg(m);
    cell_lda(m, off);
    ins(m, "sta     %s", rn[r]);
    if (m->stat) ins(m, "lda     %s", cell_at(m, off + 1));
    else { ins(m, "iny"); ins(m, "lda     (zfp),y"); }
    ins(m, "sta     %s+1", rn[r]);
    vpush_reg(r);
}

/* >R into the zero-page pair zs<z> (choose_rzs): the item on top, and off the stack */
static void zs_store(S *m, int z)
{
    Item *t;
    int hi;
    materialize(m);
    if (!fill(m, 1)) flush(m);
    if (top(0)->kind == IT_REG && top(0)->r == ZS + z) { vdrop(); return; }
    if (refs(ZS + z)) {                         /* items that are still its former value: copied */
        int f = get_free(m, 0, 1), i;
        if (refs(ZS + z)) op_mov(&m->b, f, ZS + z);
        for (i = 0; i < nvs; i++) if (vs[i].kind == IT_REG && vs[i].r == ZS + z) vs[i].r = f;
    }
    t = top(0);
    for (hi = 0; hi < 2; hi++) {
        lda_item(m, t, hi);
        ins(m, "sta     zs%d%s", z, hi ? "+1" : "");
    }
    vdrop();
}

/* R@ or R> from zs<z>: the item is zs<z> itself */
static void zs_load(S *m, int z)
{
    materialize(m);
    if (nvs >= VS_MAX - 1) vg_spill_bottom(&m->b);
    vpush_reg(ZS + z);
}

/* loop k's index in its zero-page register: "zi0" */
static const char *zi(SLoop *li) { static char b[16]; snprintf(b, sizeof b, "zi%d", li->reg - 1); return b; }
static const char *zk(SLoop *li) { static char b[16]; snprintf(b, sizeof b, "zk%d", li->reg - 1); return b; }

/* the two bytes of loop k's index, as operands: its zero-page register or its static cells */
static void idx_bytes(S *m, SLoop *li, int k, char *lo, char *hi, size_t n)
{
    if (li->reg) { snprintf(lo, n, "%s", zi(li)); snprintf(hi, n, "%s+1", zi(li)); }
    else { snprintf(lo, n, "%s", cell_at(m, idx_off(m, k))); snprintf(hi, n, "%s", cell_at(m, idx_off(m, k) + 1)); }
}

/* primitive p on the virtual stack, or its generic code (the DO of a loop over a table) */
static void v_or_gen(S *m, Prim p, Loc loc)
{
    if (v_prim(m, p)) return;
    flush(m);
    gen_prim(m, p, loc);
    nvs = 0;
    vpush_reg(TOS);
}

/* DO / ?DO of a loop that never reads its index: the register or the cells hold index - limit,
 * minus the number of turns, and LOOP counts up to 0 (INC, BNE). A constant count of 1 to 256
 * takes one byte; DO with index = limit makes 65536 turns, as Forth's index does. ?DO skips the
 * loop when the count is 0. */
static void countdown_do(S *m, Ir *x, SLoop *li, Item *lim, Item *idx)
{
    char lo[GEN_MAX_LABEL + 40], hi[GEN_MAX_LABEL + 40];
    idx_bytes(m, li, x->a, lo, hi, sizeof lo);
    if (is_num(lim) && is_num(idx)) {
        int32_t c = (int32_t)((uint32_t)(num(lim) - num(idx)) & 0xFFFF);  /* 0: 65536 turns */
        if (c >= 1 && c <= 256) {
            li->cdn = 2;
            ins(m, "lda     #%d", (int)((256 - c) & 0xFF));
            ins(m, "sta     %s", lo);
        } else {
            Value v = val_num((int32_t)((0x10000 - c) & 0xFFFF));
            put_value(&m->b, v, lo, hi);
        }
        vdrop(); vdrop();
        return;
    }
    ins(m, "sec");
    lda_item(m, idx, 0); aop(m, "sbc", lim, 0); ins(m, "sta     %s", lo);
    lda_item(m, idx, 1); aop(m, "sbc", lim, 1); ins(m, "sta     %s", hi);
    vdrop(); vdrop();
    if (x->b) {                                 /* ?DO: a count of 0 skips the loop */
        ins(m, "ora     %s", lo);
        m->nzcc = 1;
        m->b.flags_live++; to_label(m, x->c); m->b.flags_live--;
        jump(m, "eq", x->c);
    }
}

/* DO / ?DO ( limit index -- ): the index into its register or its cells, the limit too unless it
 * is a constant, which then stays in the code, where LOOP compares with it. ?DO compares them.
 * A loop over a table first turns both into addresses, base + n*scale; a loop that never reads
 * its index counts its turns instead (countdown_do). */
static void ir_do(S *m, Ir *x)
{
    SLoop *li = &m->loops[x->a];
    Item *lim, *idx;
    int hi, plain;
    materialize(m);
    if (li->ptr) {                              /* limit index -> base+limit*s base+index*s */
        int k;
        for (k = 0; k < 2; k++) {
            if (li->scale == 2) v_or_gen(m, P_TWOSTAR, x->loc);
            materialize(m);
            if (nvs >= VS_MAX - 1) vg_spill_bottom(&m->b);
            vpush_const(li->base);
            v_or_gen(m, P_PLUS, x->loc);
            v_or_gen(m, P_SWAP, x->loc);
        }
        materialize(m);
    }
    if (!fill(m, 2)) { flush(m); fill(m, 2); }
    lim = top(1); idx = top(0);
    if (x->b && lim->kind == IT_CONST && idx->kind == IT_CONST && lim->v.sym == idx->v.sym && lim->v.n == idx->v.n) {
        vdrop(); vdrop();                       /* ?DO that never runs */
        to_label(m, x->c);
        jump(m, NULL, x->c);
        m->b.dead = 1;
        return;
    }
    if (li->cdn) { countdown_do(m, x, li, lim, idx); return; }
    li->lim_const = lim->kind == IT_CONST && li->lim_const >= 0;    /* -1: +LOOP needs its cells */
    li->lim = lim->v;
    for (hi = 0; hi < 2; hi++) {                /* the index */
        lda_item(m, idx, hi);
        if (li->reg) ins(m, "sta     %s%s", zi(li), hi ? "+1" : "");
        else if (m->stat || !hi) cell_sta(m, idx_off(m, x->a) + hi);
        else { ins(m, "iny"); ins(m, "sta     (zfp),y"); }
    }
    if (!li->lim_const)
        for (hi = 0; hi < 2; hi++) {            /* the limit */
            lda_item(m, lim, hi);
            if (li->reg) ins(m, "sta     %s%s", zk(li), hi ? "+1" : "");
            else if (m->stat || !hi) cell_sta(m, idx_off(m, x->a) + 2 + hi);
            else { ins(m, "iny"); ins(m, "sta     (zfp),y"); }
        }
    /* ?DO of a loop over cells runs on its addresses only with a count of 1 to 32768
       (guard_ptr_loops), or a constant one: never 0, and its addresses are equal for 32768 */
    plain = !x->b || (lim->kind == IT_CONST && idx->kind == IT_CONST) || (li->ptr && li->scale == 2);
    if (!plain) {                               /* ?DO: index = limit skips the loop */
        int k = newk(m);
        lda_item(m, idx, 0); aop(m, "cmp", lim, 0);
        bk(m, "ne", k);
        lda_item(m, idx, 1); aop(m, "cmp", lim, 1);
        klabel(m, k);
        vdrop(); vdrop();
        m->nzcc = 1;
        m->b.flags_live++; to_label(m, x->c); m->b.flags_live--;
        jump(m, "eq", x->c);
        return;
    }
    vdrop(); vdrop();
}

/* A compared with byte hi of the loop's limit (Y changed with a frame) */
static void cmp_limit(S *m, SLoop *li, int id, int hi)
{
    if (li->lim_const) ins(m, "cmp     %s", imm(&m->b, li->lim, hi));
    else if (li->reg) ins(m, "cmp     %s%s", zk(li), hi ? "+1" : "");
    else if (m->stat) ins(m, "cmp     %s", cell_at(m, idx_off(m, id) + 2 + hi));
    else { ins(m, "ldy     #%d", idx_off(m, id) + 2 + hi); ins(m, "cmp     (zfp),y"); }
}

/* LOOP: the index + 1, compared with the limit byte by byte, the low bytes first: on most turns
 * they differ, and one comparison decides */
static void ir_loop(S *m, Ir *x)
{
    SLoop *li = &m->loops[x->a];
    int k = newk(m), o = idx_off(m, x->a);
    char lo[GEN_MAX_LABEL + 40], hi[GEN_MAX_LABEL + 40];
    to_label(m, x->b);
    if (li->cdn) {                              /* a count up to 0 */
        idx_bytes(m, li, x->a, lo, hi, sizeof lo);
        ins(m, "inc     %s", lo);
        jump(m, "ne", x->b);
        if (li->cdn == 1) { ins(m, "inc     %s", hi); jump(m, "ne", x->b); }
        return;
    }
    if (li->ptr && li->scale == 2) {           /* an address over cells: + 2, A keeps its low byte */
        idx_bytes(m, li, x->a, lo, hi, sizeof lo);
        ins(m, "lda     %s", lo);
        ins(m, "clc");
        ins(m, "adc     #2");
        ins(m, "sta     %s", lo);
        ins(m, "bcc     %s__k%d", m->b.wl, k);
        ins(m, "inc     %s", hi);
        klabel(m, k);
        cmp_limit(m, li, x->a, 0);
        jump(m, "ne", x->b);
        ins(m, "lda     %s", hi);
        cmp_limit(m, li, x->a, 1);
        jump(m, "ne", x->b);
        return;
    }
    if (li->reg || m->stat) {                   /* at an address: INC, LDA, CMP there */
        idx_bytes(m, li, x->a, lo, hi, sizeof lo);
        ins(m, "inc     %s", lo);
        ins(m, "bne     %s__k%d", m->b.wl, k);
        ins(m, "inc     %s", hi);
        klabel(m, k);
        ins(m, "lda     %s", lo);
        cmp_limit(m, li, x->a, 0);
        jump(m, "ne", x->b);
        ins(m, "lda     %s", hi);
        cmp_limit(m, li, x->a, 1);
        jump(m, "ne", x->b);
        return;
    }
    ins(m, "ldy     #%d", o);                   /* in the frame */
    ins(m, "lda     (zfp),y");
    ins(m, "clc");
    ins(m, "adc     #1");
    ins(m, "sta     (zfp),y");
    ins(m, "bne     %s__k%d", m->b.wl, k);
    ins(m, "iny");
    ins(m, "lda     (zfp),y");
    ins(m, "adc     #0");
    ins(m, "sta     (zfp),y");
    ins(m, "dey");
    ins(m, "lda     (zfp),y");
    klabel(m, k);
    cmp_limit(m, li, x->a, 0);
    jump(m, "ne", x->b);
    ins(m, "ldy     #%d", o + 1);
    ins(m, "lda     (zfp),y");
    cmp_limit(m, li, x->a, 1);
    jump(m, "ne", x->b);
}

/* +LOOP ( n -- ): rt_ploop, with zw the address of the loop's cells */
static void ir_ploop(S *m, Ir *x)
{
    int o = idx_off(m, x->a);
    flush(m);
    if (m->stat) {
        const char *a = cell_at(m, o);
        ins(m, "lda     #(%s) & $FF", a); ins(m, "sta     zw");
        ins(m, "lda     #(%s) >> 8", a); ins(m, "sta     zw+1");
    } else {
        ins(m, "lda     zfp"); ins(m, "clc"); ins(m, "adc     #%d", o); ins(m, "sta     zw");
        ins(m, "lda     zfp+1"); ins(m, "adc     #0"); ins(m, "sta     zw+1");
    }
    call(m, "rt_ploop");
    jump(m, "ne", x->b);
    nvs = 0;
    vpush_reg(TOS);
}

/* I: the loop's index onto the stack; in its register, the item is that register */
static void ir_index(S *m, Ir *x)
{
    SLoop *li = &m->loops[x->a];
    if (!li->reg) { cell_load(m, idx_off(m, x->a)); return; }
    materialize(m);
    if (nvs >= VS_MAX - 1) vg_spill_bottom(&m->b);
    vpush_reg(ZI + li->reg - 1);
}

/* I + : the index added to the item under it where the index is, without loading it (1 if done) */
static int v_iplus(S *m, Ir *x)
{
    SLoop *li = &m->loops[x->a];
    int r, o = idx_off(m, x->a);
    materialize(m);
    if (li->reg || !fill(m, 1) || top(0)->kind != IT_REG) return 0;
    r = own_any(m, 0);
    if (r < 0) return 0;
    ins(m, "clc");
    ins(m, "lda     %s", rn[r]);
    if (m->stat) ins(m, "adc     %s", cell_at(m, o));
    else { ins(m, "ldy     #%d", o); ins(m, "adc     (zfp),y"); }
    ins(m, "sta     %s", rn[r]);
    ins(m, "lda     %s+1", rn[r]);
    if (m->stat) ins(m, "adc     %s", cell_at(m, o + 1));
    else { ins(m, "iny"); ins(m, "adc     (zfp),y"); }
    ins(m, "sta     %s+1", rn[r]);
    return 1;
}

static void s_ir(Gen *gb, Def *d, int i)
{
    S *m = (S *)gb;
    Ir *x = &d->code.a[i];
    switch (x->op) {
    case I_PRIM: ir_prim(m, d, i); break;
    case I_DO: ir_do(m, x); break;
    case I_LOOP: ir_loop(m, x); break;
    case I_PLOOP: ir_ploop(m, x); break;
    case I_LOOPI:
        if (m->loops[x->a].ptr) {               /* base I CELLS +  or  I CELLS base +: the address */
            int used = 0;
            if (ptr_use(d, i, NULL, NULL, &used) == 2) vdrop();     /* the base, pushed just before */
            ir_index(m, x);
            m->b.skip_ops = used;
            break;
        }
        if (i + 1 < d->code.n && d->code.a[i + 1].op == I_PRIM && d->code.a[i + 1].a == P_PLUS && v_iplus(m, x)) {
            m->b.skip_ops = 1;
            break;
        }
        ir_index(m, x);
        break;
    case I_RPUSH:
        if (m->rzs[i]) { zs_store(m, m->rzs[i] - 1); break; }
        cell_store(m, slot_off(x->a));
        break;
    case I_RPOP: case I_RFETCH:
        if (m->rzs[i]) { zs_load(m, m->rzs[i] - 1); break; }
        cell_load(m, slot_off(x->a));
        break;
    default:
        diag_error(x->loc, "internal: IR op %s in compiled code", ir_opname(x->op));
        break;
    }
}

/* ---------------------------------------------------------------- peephole */

static int is(const char *l, const char *t) { return line_is_code(l) && !strcmp(line_op(l), t); }
static int is_label(const char *l) { return l[0] && l[0] != ' ' && l[0] != ';'; }

/* the mnemonic of a code line, and its operand (without the comment) */
static void parts(const char *l, char *mn, size_t mnn, char *op, size_t opn)
{
    const char *s = line_op(l), *e;
    size_t k = 0;
    while (*s && *s != ' ' && k + 1 < mnn) mn[k++] = *s++;
    mn[k] = 0;
    while (*s == ' ') s++;
    e = s + strcspn(s, ";");
    while (e > s && e[-1] == ' ') e--;
    k = 0;
    while (s < e && k + 1 < opn) op[k++] = *s++;
    op[k] = 0;
}

static int in(const char *mn, const char *const *set) { int k; for (k = 0; set[k]; k++) if (!strcmp(mn, set[k])) return 1; return 0; }

/* After line i, are N and Z overwritten before anything reads them? A word's caller and a
 * runtime routine's caller never read the flags it leaves (rt_ploop's are read by the branch
 * right after its call, which is no peephole case). */
static int nz_dead_after(Lines *ls, int i)
{
    static const char *const sets[] = { "lda", "ldx", "ldy", "adc", "sbc", "and", "ora", "eor", "cmp", "cpx", "cpy",
        "inx", "dex", "iny", "dey", "inc", "dec", "asl", "lsr", "rol", "ror", "tax", "tay", "txa", "tya", "tsx",
        "pla", "plp", "bit", "jsr", "jmp", "rts", NULL };
    static const char *const reads[] = { "beq", "bne", "bmi", "bpl", "php", NULL };
    int j;
    char mn[16], op[128];
    for (j = i + 1; j < ls->n; j++) {
        if (!ls->a[j][0]) continue;
        if (is_label(ls->a[j])) return 0;
        if (!line_is_code(ls->a[j]) || *line_op(ls->a[j]) == ';') continue;
        parts(ls->a[j], mn, sizeof mn, op, sizeof op);
        if (mn[0] == '%') return 0;
        if (in(mn, reads)) return 0;
        if (in(mn, sets)) return 1;
        /* sta stx sty pha clc sec cld nop txs, and the branches on C and V: on to the next */
    }
    return 1;
}

/* the pseudo-instructions %push %pop %mov, and what they become */
static void expand(Buf *o, const char *l)
{
    const char *op = line_is_code(l) ? line_op(l) : "";
    int a, b;
    if (sscanf(op, "%%push %d", &a) == 1)
        buf_printf(o, "        dex\n        lda     %s\n        sta     rt_dlo,x\n        lda     %s+1\n        sta     rt_dhi,x\n", rn[a], rn[a]);
    else if (sscanf(op, "%%pop %d", &a) == 1)
        buf_printf(o, "        lda     rt_dlo,x\n        sta     %s\n        lda     rt_dhi,x\n        sta     %s+1\n        inx\n", rn[a], rn[a]);
    else if (sscanf(op, "%%peek %d", &a) == 1)
        buf_printf(o, "        lda     rt_dlo,x\n        sta     %s\n        lda     rt_dhi,x\n        sta     %s+1\n", rn[a], rn[a]);
    else if (sscanf(op, "%%mov %d,%d", &a, &b) == 2)
        buf_printf(o, "        lda     %s\n        sta     %s\n        lda     %s+1\n        sta     %s+1\n", rn[b], rn[a], rn[b], rn[a]);
    else { buf_puts(o, l); buf_putc(o, '\n'); }
}

/* On the pseudo-instructions, consecutive code lines:
 *   %push N, %pop N          -> nothing
 *   %push N, %pop M          -> %mov M,N
 *   %pop N, %push N          -> %peek N (the second item copied, X unchanged)
 *   INX, DEX / DEX, INX      -> nothing, when N and Z are not read after them
 *   PHP, PLP                 -> nothing */
static void peephole1(Lines *ls)
{
    int changed = 1, i, j, a, b;
    char t[64];
    while (changed) {
        changed = 0;
        for (i = 0; i < ls->n; i++) {
            if (!ls->a[i][0] || !line_is_code(ls->a[i])) continue;
            j = lines_next_code(ls, i);
            if (j < 0) break;
            if (sscanf(line_op(ls->a[i]), "%%push %d", &a) == 1 && sscanf(line_op(ls->a[j]), "%%pop %d", &b) == 1) {
                if (a == b) { line_kill(ls, i); line_kill(ls, j); }
                else { snprintf(t, sizeof t, "        %%mov %d,%d", b, a); lines_set(ls, i, t); line_kill(ls, j); }
                changed = 1;
            } else if (sscanf(line_op(ls->a[i]), "%%pop %d", &a) == 1 && sscanf(line_op(ls->a[j]), "%%push %d", &b) == 1 && a == b) {
                snprintf(t, sizeof t, "        %%peek %d", a);
                lines_set(ls, i, t);
                line_kill(ls, j);
                changed = 1;
            } else if (((is(ls->a[i], "inx") && is(ls->a[j], "dex")) || (is(ls->a[i], "dex") && is(ls->a[j], "inx")))
                       && nz_dead_after(ls, j)) {
                line_kill(ls, i); line_kill(ls, j);
                changed = 1;
            } else if (is(ls->a[i], "php") && is(ls->a[j], "plp")) {
                line_kill(ls, i); line_kill(ls, j);
                changed = 1;
            }
        }
    }
}

/* The line of the label NAME in the word, or -1 */
static int find_label(Lines *ls, const char *name)
{
    size_t n = strlen(name);
    int i;
    if (!n) return -1;
    for (i = 0; i < ls->n; i++)
        if (is_label(ls->a[i]) && !strncmp(ls->a[i], name, n) && ls->a[i][n] == ':') return i;
    return -1;
}

/* From line i on, is C set before anything reads it, on every path? Branches and jumps are
 * followed to their labels in the word (at most `depth` of them); a branch to anything else, a
 * pseudo-instruction or PHP counts as a read. A JSR is passed over: the generated code never
 * hands a routine or a word an argument in C, so none reads the C it is called with, but one
 * may keep it (the C64's rt_emit gives back the flags), and the scan goes on after it. RTS: C
 * is dead, since no caller of a word reads the flags it leaves (nz_dead_after). */
static int c_dead_from(Lines *ls, int i, int depth)
{
    static const char *const sets[] = { "clc", "sec", "cmp", "cpx", "cpy", "asl", "lsr", "plp", NULL };
    static const char *const reads[] = { "adc", "sbc", "rol", "ror", "bcc", "bcs", "php", "rti", NULL };
    char mn[16], op[128];
    for (; i < ls->n; i++) {
        if (!ls->a[i][0] || is_label(ls->a[i])) continue;           /* a label is fallen through */
        if (!line_is_code(ls->a[i]) || *line_op(ls->a[i]) == ';') continue;
        parts(ls->a[i], mn, sizeof mn, op, sizeof op);
        if (mn[0] == '%' || in(mn, reads)) return 0;
        if (in(mn, sets)) return 1;
        if (!strcmp(mn, "rts")) return 1;
        if (!strcmp(mn, "jmp") || (mn[0] == 'b' && strcmp(mn, "bit"))) {
            int t = depth > 0 ? find_label(ls, op) : -1;
            if (t < 0 || !c_dead_from(ls, t + 1, depth - 1)) return 0;
            if (!strcmp(mn, "jmp")) return 1;
        }
    }
    return 1;
}

/* After the expansion:
 *   a %pop's INX, then a DEX (a constant pushed, a routine's argument), or DEX, INX
 *       -> nothing, when N and Z are not read after them, as in peephole1;
 *   PLP, PHP (the flags given back, then kept again, around two moves)
 *       -> nothing, when the lines up to the next PLP read no flag: no label, branch, JSR,
 *          ADC SBC ROL ROR, PHP or pseudo-instruction between;
 *   an instruction that sets N and Z from A, then CMP #0 (a byte of a constant 0 compared)
 *       -> the instruction alone, when C, which CMP sets, is not read after it;
 *   CMP #0, then LDA LDX or LDY (the low byte of a signed comparison with 0 in it)
 *       -> SEC, the C it gives, one byte shorter: the load sets N and Z again. */
static void xpairs(Lines *ls)
{
    static const char *const nz_of_a[] = { "lda", "and", "ora", "eor", "adc", "sbc", "pla", "txa", "tya", NULL };
    static const char *const flag_reads[] = { "adc", "sbc", "rol", "ror", "php", "jsr", "jmp", "rts", "rti", NULL };
    char mn[16], op[128];
    int i, j, k;
    for (i = 0; i < ls->n; i++) {
        if (!ls->a[i][0] || !line_is_code(ls->a[i])) continue;
        j = lines_next_code(ls, i);
        if (j < 0) break;
        if (((is(ls->a[i], "inx") && is(ls->a[j], "dex")) || (is(ls->a[i], "dex") && is(ls->a[j], "inx")))
            && nz_dead_after(ls, j)) {
            line_kill(ls, i);
            line_kill(ls, j);
        } else if (is(ls->a[i], "plp") && is(ls->a[j], "php")) {
            for (k = j + 1; k < ls->n; k++) {
                if (!ls->a[k][0] || (!line_is_code(ls->a[k]) && !is_label(ls->a[k]))) continue;
                if (is_label(ls->a[k]) || *line_op(ls->a[k]) == ';') { if (is_label(ls->a[k])) break; continue; }
                parts(ls->a[k], mn, sizeof mn, op, sizeof op);
                if (mn[0] == '%' || in(mn, flag_reads) || (mn[0] == 'b' && strcmp(mn, "bit"))) break;
                if (!strcmp(mn, "plp")) { line_kill(ls, i); line_kill(ls, j); break; }
            }
        } else if (parts(ls->a[j], mn, sizeof mn, op, sizeof op), !strcmp(mn, "cmp") && !strcmp(op, "#0")) {
            parts(ls->a[i], mn, sizeof mn, op, sizeof op);
            /* the instruction right before, with no label between: lines_next_code skips labels */
            for (k = i + 1; k < j && (!ls->a[k][0] || !is_label(ls->a[k])); k++) ;
            if (k == j && in(mn, nz_of_a) && c_dead_from(ls, j + 1, 8)) { line_kill(ls, j); continue; }
            k = lines_next_code(ls, j);
            if (k >= 0 && !is_label(ls->a[k]) && (parts(ls->a[k], mn, sizeof mn, op, sizeof op),
                                                   !strcmp(mn, "lda") || !strcmp(mn, "ldx") || !strcmp(mn, "ldy")))
                lines_set(ls, j, "        sec");
        }
    }
}

/* What A holds, as operands: "#12" (an immediate), "zr0+1" (a byte of memory equal to A). Not a
 * byte at a numeric address, or read through a pointer: it may be a register of the machine,
 * where each read counts. */
#define NHELD 8
typedef struct { char s[NHELD][GEN_MAX_LABEL + 32]; int n; } Held;

static int holds(Held *h, const char *op)
{
    int k;
    for (k = 0; k < h->n; k++) if (!strcmp(h->s[k], op)) return 1;
    return 0;
}

static void hold(Held *h, const char *op)
{
    if (op[0] != '#' && !isalpha((unsigned char)op[0]) && op[0] != '_') return;
    if (holds(h, op) || h->n == NHELD || strlen(op) >= sizeof h->s[0]) return;
    strcpy(h->s[h->n++], op);
}

static int in_zp(const char *op) { return op[0] == 'z' && !strchr(op, ','); }

/* Forget the entries indexed by `index` ('x' or 'y'); or, with index 0, those that a write to op
 * may change: itself in the zero page, all of the memory outside it (two names can be one
 * byte), or everything in memory when op is indexed or a pointer */
static void forget(Held *h, char index, const char *op)
{
    int k, n = 0;
    for (k = 0; k < h->n; k++) {
        const char *s = h->s[k], *c = s[0] == '#' ? NULL : strchr(s, ',');
        int gone = index ? c && c[1] == index
                 : s[0] != '#' && (!strcmp(s, op) || strchr(op, ',') || strchr(op, '(') || (!in_zp(op) && !in_zp(s)));
        if (gone) continue;
        if (n != k) strcpy(h->s[n], s);
        n++;
    }
    h->n = n;
}

/* A load of what A holds is removed when N and Z already come from A (`nz`: stores, branches
 * and the instructions on C leave them), or are not read before they are set again. A jump to
 * the line after it is removed too. */
static void peephole2(Lines *ls)
{
    static const char *const nz_from_a[] = { "lda", "adc", "sbc", "and", "ora", "eor", "pla", "txa", "tya", NULL };
    static const char *const nz_kept[] = { "sta", "stx", "sty", "pha", "php", "clc", "sec", "cld", "clv", NULL };
    static const char *const a_writes[] = { "adc", "sbc", "and", "ora", "eor", "pla", "txa", "tya", "jsr", "rts", "rti", NULL };
    static const char *const shifts[] = { "asl", "lsr", "rol", "ror", NULL };
    static const char *const mem_writes[] = { "stx", "sty", "inc", "dec", "asl", "lsr", "rol", "ror", NULL };
    static const char *const x_writes[] = { "inx", "dex", "ldx", "tax", "tsx", NULL };
    static const char *const y_writes[] = { "iny", "dey", "ldy", "tay", NULL };
    Held h;
    char mn[16], op[128];
    int i, j, nz = 0, was;
    h.n = 0;
    for (i = 0; i < ls->n; i++) {
        const char *l = ls->a[i];
        if (!l[0]) continue;
        if (is_label(l)) { h.n = 0; nz = 0; continue; }
        if (!line_is_code(l) || *line_op(l) == ';') continue;
        parts(l, mn, sizeof mn, op, sizeof op);
        if ((!strcmp(mn, "jmp") || mn[0] == 'b') && strcmp(mn, "bit")) {      /* a jump to the next line */
            size_t n = strlen(op);
            for (j = i + 1; j < ls->n && (!ls->a[j][0] || (!line_is_code(ls->a[j]) && !is_label(ls->a[j]))); j++) ;
            if (j < ls->n && n && is_label(ls->a[j]) && !strncmp(ls->a[j], op, n) && ls->a[j][n] == ':') {
                line_kill(ls, i);
                continue;
            }
            if (!strcmp(mn, "jmp")) h.n = 0;
            continue;
        }
        was = nz;
        nz = in(mn, nz_from_a) || (nz && in(mn, nz_kept));
        if (!strcmp(mn, "lda")) {
            if (holds(&h, op)) {
                if (was || nz_dead_after(ls, i)) { line_kill(ls, i); nz = was; }
                continue;
            }
            h.n = 0;
            hold(&h, op);
        } else if (!strcmp(mn, "sta")) hold(&h, op);                /* what equals A still does */
        else if (in(mn, a_writes) || (in(mn, shifts) && (!op[0] || !strcmp(op, "a"))) || mn[0] == '%') h.n = 0;
        else if (in(mn, mem_writes)) forget(&h, 0, op);
        else if (in(mn, x_writes)) forget(&h, 'x', "");
        else if (in(mn, y_writes)) forget(&h, 'y', "");
    }
}

/* ---------------------------------------------------------------- words */

/* The body with its EXIT and tail-call markers expanded */
static void expand_body(S *m, const char *body, Buf *out)
{
    const char *p = body;
    Buf *saved = m->b.out;
    m->b.out = out;
    while (*p) {
        const char *q = strchr(p, '\n');
        size_t n = q ? (size_t)(q - p) : strlen(p);
        if (!strncmp(p, MARK_EXIT, strlen(MARK_EXIT))) epilogue(m);
        else if (!strncmp(p, MARK_TAIL, strlen(MARK_TAIL)))
            ins(m, "jmp     %.*s", (int)(n - strlen(MARK_TAIL)), p + strlen(MARK_TAIL));
        else buf_printf(out, "%.*s\n", (int)n, p);
        p = q ? q + 1 : p + n;
    }
    m->b.out = saved;
}

/* A DO loop whose body calls no word and runs no word through EXECUTE or CATCH keeps its index
 * in the zero page: zi0, zi1 and zi2 for three nested ones. A loop that ends in +LOOP keeps its
 * limit in its cells, where rt_ploop reads it (lim_const -1). */
static int loop_reg_ok(Def *d, int i);
static int loop_reg_ok_cb(Def *d, int i, void *ctx) { (void)ctx; return loop_reg_ok(d, i); }

/* An op that may run another word, which may use the same zero-page bytes */
static int runs_word(Ir *x)
{
    return x->op == I_CALL || (x->op == I_PRIM && (x->a == P_EXECUTE || x->a == P_CATCH));
}

/* >R values in the zero page: a >R whose value is used (R@, R>) only by code that runs no other
 * word keeps it in zs0 or zs1 instead of a cell (static, or in a recursive word's frame). Two
 * values can be held at once (>R >R ... R> R>). Marks rzs[] at the >R and its uses. */
static void choose_rzs(S *m, Def *d)
{
    int i, j, z, busy[2] = { -1, -1 };
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        int end = -1, ok = 1, s;
        if (x->op != I_RPUSH) continue;
        s = x->a;
        for (j = i + 1; j < d->code.n; j++) {        /* the last use before the slot is pushed again */
            Ir *y = &d->code.a[j];
            if (y->op == I_RPUSH && y->a == s) break;
            if ((y->op == I_RPOP || y->op == I_RFETCH) && y->a == s) end = j;
        }
        if (end < 0) continue;
        if (d->rsplit && j < d->code.n) continue;   /* pushed again later: with R> in several
                                                       branches, the uses cannot be told apart */
        if (!held_alone(d, i, end)) continue;
        end = held_to(d, i, end);
        for (j = i + 1; j < end && ok; j++) if (runs_word(&d->code.a[j])) ok = 0;
        if (!ok) continue;
        for (z = 0; z < 2 && busy[z] >= i; z++) ;
        if (z == 2) continue;
        m->rzs[i] = (signed char)(z + 1);
        for (j = i + 1; j <= end; j++) {
            Ir *y = &d->code.a[j];
            if ((y->op == I_RPOP || y->op == I_RFETCH) && y->a == s) m->rzs[j] = (signed char)(z + 1);
        }
        busy[z] = end;
    }
}

static int loop_reg_ok(Def *d, int i)
{
    int id = d->code.a[i].a, j;
    for (j = i + 1; j < d->code.n; j++) {
        Ir *x = &d->code.a[j];
        if (x->op == I_LOOP && x->a == id) return 1;
        if ((x->op == I_PLOOP && x->a == id) || x->op == I_CALL) return 0;
        if (x->op == I_PRIM && (x->a == P_EXECUTE || x->a == P_CATCH)) return 0;
    }
    return 0;
}

/* Loops whose body calls no word keep their index in the zero page, three nested ones at most:
 * the innermost three, which run most often. A loop's register is 1 + the most loops in
 * registers nested inside it (its height), so that nested loops have different ones, and a loop
 * with three of them inside keeps its index in its cells. Every instruction that reaches a
 * zero-page byte is as fast as, or faster than, the same at an absolute address, and these
 * registers are not the stack's: a loop gains nothing by keeping its index in memory, so the
 * height alone decides. */
static void choose_loop_regs(S *m, Def *d)
{
    int i, j, *end = xcalloc((size_t)d->code.n + 1, sizeof(int)), *h = xcalloc((size_t)d->code.n + 1, sizeof(int));
    char *ok = xcalloc((size_t)d->code.n + 1, 1);
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        if (x->op == I_PLOOP) m->loops[x->a].lim_const = -1;
        if (x->op == I_DO) { end[i] = loop_end(d, i); ok[i] = loop_reg_ok(d, i); }
    }
    for (i = d->code.n - 1; i >= 0; i--) {          /* inner loops start later: theirs are known */
        if (!ok[i]) continue;
        h[i] = 0;
        for (j = i + 1; j < end[i]; j++)
            if (ok[j] && h[j] + 1 > h[i]) h[i] = h[j] + 1;
        if (h[i] < 3) m->loops[d->code.a[i].a].reg = h[i] + 1;
    }
    free(end);
    free(h);
    free(ok);
    /* the faster forms: a loop that never reads its index counts its turns (in its register or
       its static cells); one in a register that reads it only as an address in a table runs on
       that address (strength reduction) */
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        SLoop *li;
        if (x->op != I_DO) continue;
        li = &m->loops[x->a];
        if (li->lim_const < 0 || loop_end(d, i) < 0) continue;              /* +LOOP */
        if ((li->reg || m->stat) && !loop_uses_i(d, i)) li->cdn = 1;
        else if (li->reg && !m->noptr[x->a]) li->ptr = ptr_loop(d, i, &li->base, &li->scale);
    }
}

static void gen_word(S *m, Word *w)
{
    Def *d = w->def;
    Buf body = { 0 }, full = { 0 }, mid = { 0 };
    Lines ls = { 0 };
    int i;
    m->b.w = w;
    m->d = d;
    m->b.wl = gen_word_label(&m->b, w);
    m->b.klab = 0;
    m->b.last_file = NULL;
    /* loops over cells whose count is not known are doubled, with a test of the count before
       them: on the address for 1 to 32768 turns, on the index otherwise (src/gen/loops.c) */
    m->noptr = guard_ptr_loops(d, m->b.p->opt_size, loop_reg_ok_cb, m);
    m->frame = 2 * (d->nslots + 2 * d->nloops);
    /* A word that cannot be re-entered (not recursive, directly or through an xt) keeps its >R
       cells and loop parameters at a static address, which the 6502 reaches directly */
    m->stat = m->frame > 0 && !w->recursive;
    if (m->frame > 255 && !m->stat) diag_error(w->loc, "%s: too many >R cells and DO loops for the 6502 (a frame of %d bytes, at most 255)", w->name, m->frame);
    m->rzs = xcalloc((size_t)d->code.n + 1, 1);
    choose_rzs(m, d);
    m->b.late_k = xcalloc((size_t)d->nlabels + 1, 1);
    do {
        buf_free(&body);
        m->b.klab = 0;
        m->b.reserved = KEPT;
        m->loops = xcalloc((size_t)d->nloops + 1, sizeof(SLoop));
        choose_loop_regs(m, d);
        vg_body(&m->b, d, &body);
        free(m->loops);
        m->loops = NULL;
    } while (m->b.late_again);
    free(m->b.late_k);
    m->b.late_k = NULL;
    free(m->rzs);
    m->rzs = NULL;
    free(m->noptr);
    m->noptr = NULL;
    /* the cells only if the code uses them: loops and >R values in the zero page need none */
    if (m->stat) {
        char f[GEN_MAX_LABEL + 8];
        snprintf(f, sizeof f, "%s__f", m->b.wl);
        if (body.s && gen_names_label(body.s, f)) buf_printf(&m->b.vars, "%s: .block %d\n", f, m->frame);
        m->frame = 0;
    } else if (m->frame && !(body.s && strstr(body.s, "zfp"))) m->frame = 0;
    m->b.out = &full;
    buf_printf(&full, "\n; ---- %s", w->name);
    if (w->loc.file) buf_printf(&full, "   (%s:%d)", gen_base_name(w->loc.file), w->loc.line);
    buf_puts(&full, "\n");
    lab(m, "%s", m->b.wl);
    prologue(m);
    expand_body(m, body.s ? body.s : "", &full);
    lines_split(full.s, &ls);
    peephole1(&ls);
    for (i = 0; i < ls.n; i++) if (ls.a[i][0]) expand(&mid, ls.a[i]);
    lines_free(&ls);
    lines_split(mid.s ? mid.s : "", &ls);
    xpairs(&ls);
    peephole2(&ls);
    for (i = 0; i < ls.n; i++) if (ls.a[i][0]) { buf_puts(&m->b.o, ls.a[i]); buf_putc(&m->b.o, '\n'); }
    lines_free(&ls);
    buf_free(&body);
    buf_free(&full);
    buf_free(&mid);
    m->b.out = &m->b.o;
}

/* ---------------------------------------------------------------- program */

static const char *line_end(const char *p) { const char *q = strchr(p, '\n'); return q ? q + 1 : p + strlen(p); }

/* the last instruction of [s, e) is not RTS, RTI or JMP */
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
            while (q < le && *q != ':' && *q != ' ') q++;
            if (q < le && *q == ':') q++;
        }
        for (; q < le && *q != ';'; q++) {
            int ch = tolower((unsigned char)*q);
            if (ch == '\t' || ch == '\r' || ch == '\n') ch = ' ';
            if (ch == ' ' && (n == 0 || t[n - 1] == ' ')) continue;
            if (n < sizeof t - 1) t[n++] = (char)ch;
        }
        while (n && t[n - 1] == ' ') n--;
        t[n] = 0;
        if (n && t[0] != '.' && !strchr(t, '=')) strcpy(last, t);
        p = le;
    }
    return strncmp(last, "rts", 3) && strncmp(last, "rti", 3) && strncmp(last, "jmp", 3);
}

static const char *const s_builtin[] = { "rt_exit", "rt_bsp", "rt_sp0", NULL };
static const AsmSyntax s_syntax = { ".byte", ".word", ".byte", s_builtin, falls_through, NULL, 32, NULL, NULL };

/* the zero page: name, bytes, what it is */
static const struct { const char *name; int size; const char *what; } ZP[] = {
    { "zr0", 2, "the virtual stack's registers: zr0 the TOS, zr1-zr5 (low byte first)" },
    { "zr1", 2, NULL }, { "zr2", 2, NULL }, { "zr3", 2, NULL }, { "zr4", 2, NULL }, { "zr5", 2, NULL },
    { "zi0", 2, "the indexes of DO loops in the zero page" }, { "zi1", 2, NULL }, { "zi2", 2, NULL },
    { "zk0", 2, "their limits" }, { "zk1", 2, NULL }, { "zk2", 2, NULL },
    { "zfp", 2, "the frames of recursive words (growing down)" },
    { "zw", 8, "scratch: the code's and the runtime's" },
    { "zt", 16, "scratch of the runtime routines" },
    /* the floating-point routines' (rt/6502/fmath.asm): an operand's packed bytes, significand
       and exponent are 4 bytes from the other's, so that X = 0 or 4 picks one */
    { "f_a", 4, "floats: the operands, packed (IEEE 754, low byte first)" }, { "f_b", 4, NULL },
    { "f_ma", 4, "their significands, bit 31 the 1 of a normal number" }, { "f_mb", 4, NULL },
    { "f_ea", 2, "their exponents (signed)" }, { "f_sg", 1, "the result's sign (bit 7)" },
    { "f_k", 1, "a counter" }, { "f_eb", 2, NULL },
    { "f_x", 1, "X kept" }, { "f_y", 1, "a byte" },
    { "f_r", 4, "the result, packed" },
    { "f_mp", 8, "a product, a quotient" },
    { "zs0", 2, ">R values in the zero page (choose_rzs)" }, { "zs1", 2, NULL },
};

static int s_generate(Program *p, Analysis *an, Buf *out)
{
    S m;
    int i, z;
    const char *const *l;
    Buf head = { 0 };
    memset(&m, 0, sizeof m);
    m.b.p = p;
    m.b.an = an;
    m.b.syn = &s_syntax;
    m.b.vops = &s_vops;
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

    buf_printf(&head, "; Generated by pkforth " PKFORTH_VERSION ". MOS 6502 mnemonics, TASM syntax (TASM65.TAB).\n");
    buf_printf(&head, "; 6502: 16-bit cells. Data stack: TOS in zr0, the rest at rt_dlo,X and rt_dhi,X. Return stack: S. Entry word: %s\n",
               p->entry->name);
    buf_printf(&head, "; Target: %s\n\n", p->plat->desc);
    buf_puts(&head, "; ---- the zero page\n");
    for (i = 0, z = p->plat->zero_page; i < (int)(sizeof ZP / sizeof ZP[0]); z += ZP[i].size, i++) {
        if (ZP[i].what) buf_printf(&head, "%-7s = $%02X                   ; %s\n", ZP[i].name, z, ZP[i].what);
        else buf_printf(&head, "%-7s = $%02X\n", ZP[i].name, z);
    }
    buf_printf(&head, "zp_end  = $%02X\n\n", z);
    if (p->plat->include) buf_printf(&head, "        include \"%s\"\n", p->plat->include);
    buf_printf(&head, "        .org    $%04X\n", p->org);
    if (p->plat->head) for (l = p->plat->head; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "\n");
    buf_puts(&head, "; ======== start: set up the stacks, run the entry word, return ========\n");
    buf_puts(&head, "forth_start:\n");
    buf_puts(&head, "        cld\n");
    buf_puts(&head, "        tsx                             ; the caller's stack\n");
    buf_puts(&head, "        stx     rt_bsp\n");
    for (l = p->plat->start; *l; l++) {
        if (strcmp(*l, START_FRAMES)) buf_printf(&head, "%s\n", *l);
        else if (!gen_names(&m.b, "zfp")) break;
    }
    buf_puts(&head, "        ldx     #0                      ; the empty data stack\n");
    if (gen_names(&m.b, "rt_sp0")) buf_puts(&head, "        stx     rt_sp0\n");
    buf_puts(&head, "        stx     zr0                     ; the cell under it, in zr0\n");
    buf_puts(&head, "        stx     zr0+1\n");
    buf_printf(&head, "        jsr     %s\n", gen_word_label(&m.b, p->entry));
    buf_puts(&head, "rt_exit:\n");
    buf_puts(&head, "        ldx     rt_bsp\n        txs\n");
    for (l = p->plat->exit; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        rts\n");
    buf_puts(&head, "rt_bsp: .byte   0\n");
    if (gen_names(&m.b, "rt_sp0")) buf_puts(&head, "rt_sp0: .byte   0\n");

    buf_puts(out, head.s);
    buf_puts(out, m.b.o.s ? m.b.o.s : "");
    buf_puts(out, "\nforth_end:\n");
    buf_free(&head);
    return g_errors ? 1 : 0;
}

const Target target_6502 = { "6502", s_generate };
