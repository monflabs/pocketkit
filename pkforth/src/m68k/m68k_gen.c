/* m68k_gen.c - 68000 code generation: 32-bit cells, high byte first, words and longs at even
 * addresses. The assembly is Motorola's syntax, which pkforth's own assembler
 * (src/asm/m68kasm.c) takes, and vasm, Devpac or A68k.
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
 *
 * The code is plain: one snippet per IR op, then a peephole pass that removes the push and
 * pop of the TOS between snippets and folds a literal into the next operation. Branches
 * inside a word have no size: the assembler makes them short when it can. Calls and
 * addresses are absolute (jsr label, #label): a machine that moves the program relocates
 * them with the assembler's --reloc list. What every back end shares is in src/gen/.
 */
#include "../version.h"
#include "../gen/gen.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

typedef struct {
    Gen b;
    Def *d;
    int frame;                  /* bytes of the word's frame on SP */
} M;

#define ins(m, ...) gen_ins(&(m)->b, __VA_ARGS__)
#define lab(m, ...) gen_lab(&(m)->b, __VA_ARGS__)
#define val_expr(m, v) gen_val_expr(&(m)->b, v)

/* ---------------------------------------------------------------- helpers */

static void push_tos(M *m) { ins(m, "move.l  d7,-(a6)"); }
static void pop_tos(M *m) { ins(m, "move.l  (a6)+,d7"); }
static void call(M *m, const char *rt) { ins(m, "jsr     %s", rt); }
static int newk(M *m) { return gen_newlab(&m->b); }
static void klabel(M *m, int k) { gen_klabel(&m->b, k); }
static void bk(M *m, const char *cc, int k) { ins(m, "b%-6s %s__k%d", cc, m->b.wl, k); }

/* D7 = the condition cc ? -1 : 0 */
static void flag(M *m, const char *cc) { ins(m, "s%-6s d7", cc); ins(m, "ext.w   d7"); ins(m, "ext.l   d7"); }

/* cells of the frame: >R slot k, then the index and limit of loop k */
static int slot_off(int k) { return 4 * k; }
static int idx_off(M *m, int k) { return 4 * (m->d->nslots + 2 * k); }
static int lim_off(M *m, int k) { return idx_off(m, k) + 4; }

/* D7 = (A6)+ OP D7, for MAX MIN UMAX UMIN: keep D7 when cc holds after cmp.l d0,d7 */
static void keep_if(M *m, const char *cc)
{
    int k = newk(m);
    ins(m, "move.l  (a6)+,d0");
    ins(m, "cmp.l   d0,d7");
    bk(m, cc, k);
    ins(m, "move.l  d0,d7");
    klabel(m, k);
}

static void shift(M *m, const char *op)
{
    int k1 = newk(m), k2 = newk(m);
    ins(m, "move.l  d7,d1");
    pop_tos(m);
    ins(m, "cmp.l   #31,d1");
    bk(m, "ls", k1);
    ins(m, "moveq   #0,d7");
    bk(m, "ra", k2);
    klabel(m, k1);
    ins(m, "%s.l   d1,d7", op);
    klabel(m, k2);
}

/* ---------------------------------------------------------------- primitives */

static void gen_prim(M *m, Prim p, Loc loc)
{
    int k;
    switch (p) {
    /* stack */
    case P_DUP: push_tos(m); break;
    case P_DROP: pop_tos(m); break;
    case P_SWAP: ins(m, "move.l  (a6),d0"); ins(m, "move.l  d7,(a6)"); ins(m, "move.l  d0,d7"); break;
    case P_OVER: ins(m, "move.l  (a6),d0"); push_tos(m); ins(m, "move.l  d0,d7"); break;
    case P_NIP: ins(m, "addq.l  #4,a6"); break;
    case P_TUCK: ins(m, "move.l  (a6),d0"); ins(m, "move.l  d7,(a6)"); ins(m, "move.l  d0,-(a6)"); break;
    case P_ROT:                                 /* ( a b c -- b c a ) */
        ins(m, "move.l  4(a6),d0"); ins(m, "move.l  (a6),4(a6)"); ins(m, "move.l  d7,(a6)"); ins(m, "move.l  d0,d7");
        break;
    case P_MROT:                                /* ( a b c -- c a b ) */
        ins(m, "move.l  (a6),d0"); ins(m, "move.l  4(a6),(a6)"); ins(m, "move.l  d7,4(a6)"); ins(m, "move.l  d0,d7");
        break;
    case P_QDUP: k = newk(m); ins(m, "tst.l   d7"); bk(m, "eq", k); push_tos(m); klabel(m, k); break;
    case P_TWODUP: ins(m, "move.l  (a6),d0"); push_tos(m); ins(m, "move.l  d0,-(a6)"); break;
    case P_TWODROP: ins(m, "addq.l  #4,a6"); pop_tos(m); break;
    case P_TWOSWAP:                             /* ( a b c d -- c d a b ) */
        ins(m, "move.l  8(a6),d0"); ins(m, "move.l  4(a6),d1"); ins(m, "move.l  (a6),8(a6)"); ins(m, "move.l  d7,4(a6)");
        ins(m, "move.l  d0,(a6)"); ins(m, "move.l  d1,d7");
        break;
    case P_TWOOVER:                             /* ( a b c d -- a b c d a b ) */
        ins(m, "move.l  8(a6),d0"); ins(m, "move.l  4(a6),d1"); push_tos(m); ins(m, "move.l  d0,-(a6)"); ins(m, "move.l  d1,d7");
        break;
    case P_PICK: ins(m, "lsl.l   #2,d7"); ins(m, "move.l  0(a6,d7.l),d7"); break;
    case P_DEPTH:
        ins(m, "move.l  rt_sp0,d0"); ins(m, "sub.l   a6,d0"); ins(m, "lsr.l   #2,d0"); push_tos(m); ins(m, "move.l  d0,d7");
        break;
    case P_CLEAR: ins(m, "move.l  rt_sp0,a6"); break;
    case P_SPFETCH: push_tos(m); ins(m, "move.l  a6,d7"); break;
    case P_SPSTORE: ins(m, "move.l  d7,a6"); pop_tos(m); break;

    /* arithmetic */
    case P_PLUS: ins(m, "add.l   (a6)+,d7"); break;
    case P_MINUS: ins(m, "move.l  (a6)+,d0"); ins(m, "sub.l   d7,d0"); ins(m, "move.l  d0,d7"); break;
    case P_STAR: call(m, "rt_mul"); break;
    case P_SLASH: call(m, "rt_slash"); break;
    case P_MOD: call(m, "rt_mod"); break;
    case P_SLMOD: call(m, "rt_slmod"); break;
    case P_STARSLASH: call(m, "rt_starslash"); break;
    case P_STARSLMOD: call(m, "rt_starslmod"); break;
    case P_NEGATE: ins(m, "neg.l   d7"); break;
    case P_ABS: k = newk(m); ins(m, "tst.l   d7"); bk(m, "pl", k); ins(m, "neg.l   d7"); klabel(m, k); break;
    case P_MAX: keep_if(m, "ge"); break;
    case P_MIN: keep_if(m, "le"); break;
    case P_UMAX: keep_if(m, "cc"); break;
    case P_UMIN: keep_if(m, "ls"); break;
    case P_INC: case P_CHARPLUS: ins(m, "addq.l  #1,d7"); break;
    case P_DEC: ins(m, "subq.l  #1,d7"); break;
    case P_INC2: ins(m, "addq.l  #2,d7"); break;
    case P_DEC2: ins(m, "subq.l  #2,d7"); break;
    case P_CELLPLUS: ins(m, "addq.l  #4,d7"); break;
    case P_CELLS: ins(m, "lsl.l   #2,d7"); break;
    case P_TWOSTAR: ins(m, "add.l   d7,d7"); break;
    case P_TWOSLASH: ins(m, "asr.l   #1,d7"); break;
    case P_CHARS: break;
    case P_ALIGNED:
        if (cpu->align > 1) { ins(m, "addq.l  #%d,d7", cpu->align - 1); ins(m, "and.l   #%d,d7", -cpu->align); }
        break;
    case P_LSHIFT: shift(m, "lsl"); break;
    case P_RSHIFT: shift(m, "lsr"); break;
    case P_MSTAR: call(m, "rt_mstar"); break;
    case P_UMSTAR: call(m, "rt_umstar"); break;
    case P_UMSLMOD: call(m, "rt_umslmod"); break;
    case P_SMREM: call(m, "rt_smrem"); break;
    case P_FMMOD: call(m, "rt_fmmod"); break;
    case P_MPLUS:                               /* ( lo hi n -- lo hi ) */
        k = newk(m);
        ins(m, "move.l  d7,d0"); ins(m, "moveq   #0,d1"); ins(m, "tst.l   d0"); bk(m, "pl", k); ins(m, "moveq   #-1,d1");
        klabel(m, k);
        pop_tos(m); ins(m, "add.l   d0,(a6)"); ins(m, "addx.l  d1,d7");
        break;
    case P_STOD: push_tos(m); ins(m, "add.l   d7,d7"); ins(m, "subx.l  d7,d7"); break;
    case P_DPLUS:                               /* ( lo1 hi1 lo2 hi2 -- lo hi ) */
        ins(m, "move.l  (a6)+,d0"); ins(m, "move.l  (a6)+,d1"); ins(m, "add.l   d0,(a6)"); ins(m, "addx.l  d1,d7");
        break;
    case P_DMINUS:
        ins(m, "move.l  (a6)+,d0"); ins(m, "move.l  (a6)+,d1"); ins(m, "sub.l   d0,(a6)"); ins(m, "subx.l  d7,d1");
        ins(m, "move.l  d1,d7");
        break;
    case P_DNEGATE: ins(m, "neg.l   (a6)"); ins(m, "negx.l  d7"); break;
    case P_DABS: k = newk(m); ins(m, "tst.l   d7"); bk(m, "pl", k); ins(m, "neg.l   (a6)"); ins(m, "negx.l  d7"); klabel(m, k); break;
    case P_DTOS: call(m, "rt_dtos"); break;
    case P_D2STAR: ins(m, "move.l  (a6),d0"); ins(m, "add.l   d0,d0"); ins(m, "move.l  d0,(a6)"); ins(m, "addx.l  d7,d7"); break;
    case P_D2SLASH: ins(m, "move.l  (a6),d0"); ins(m, "asr.l   #1,d7"); ins(m, "roxr.l  #1,d0"); ins(m, "move.l  d0,(a6)"); break;

    /* logic and comparison */
    case P_AND: ins(m, "and.l   (a6)+,d7"); break;
    case P_OR: ins(m, "or.l    (a6)+,d7"); break;
    case P_XOR: ins(m, "move.l  (a6)+,d0"); ins(m, "eor.l   d0,d7"); break;
    case P_INVERT: ins(m, "not.l   d7"); break;
    /* cmp.l (a6)+,d7 sets the flags of x2 - x1 (x2 in D7) */
    case P_EQ: ins(m, "cmp.l   (a6)+,d7"); flag(m, "eq"); break;
    case P_NE: ins(m, "cmp.l   (a6)+,d7"); flag(m, "ne"); break;
    case P_LT: ins(m, "cmp.l   (a6)+,d7"); flag(m, "gt"); break;
    case P_GT: ins(m, "cmp.l   (a6)+,d7"); flag(m, "lt"); break;
    case P_ULT: ins(m, "cmp.l   (a6)+,d7"); flag(m, "hi"); break;
    case P_UGT: ins(m, "cmp.l   (a6)+,d7"); flag(m, "cs"); break;
    case P_ZEQ: ins(m, "tst.l   d7"); flag(m, "eq"); break;
    case P_ZNE: ins(m, "tst.l   d7"); flag(m, "ne"); break;
    case P_ZLT: ins(m, "tst.l   d7"); flag(m, "mi"); break;
    case P_ZGT: ins(m, "tst.l   d7"); flag(m, "gt"); break;
    case P_WITHIN:                              /* ( n lo hi ): (n-lo) U< (hi-lo) */
        ins(m, "move.l  (a6)+,d0"); ins(m, "move.l  (a6)+,d1"); ins(m, "sub.l   d0,d7"); ins(m, "sub.l   d0,d1");
        ins(m, "cmp.l   d7,d1"); flag(m, "cs");
        break;
    case P_DZEQ: ins(m, "move.l  (a6)+,d0"); ins(m, "or.l    d0,d7"); flag(m, "eq"); break;
    case P_DZLT: ins(m, "addq.l  #4,a6"); ins(m, "tst.l   d7"); flag(m, "mi"); break;
    case P_DEQ: case P_DLT: case P_DULT:        /* d7 = hi2, (a6) = lo2, 4(a6) = hi1, 8(a6) = lo1 */
        ins(m, "move.l  (a6)+,d0"); ins(m, "move.l  (a6)+,d1"); ins(m, "move.l  (a6)+,d2"); ins(m, "sub.l   d0,d2");
        if (p == P_DEQ) { ins(m, "sub.l   d1,d7"); ins(m, "or.l    d2,d7"); flag(m, "eq"); }
        else { ins(m, "subx.l  d7,d1"); flag(m, p == P_DLT ? "lt" : "cs"); }
        break;

    /* memory */
    case P_FETCH: ins(m, "move.l  d7,a0"); ins(m, "move.l  (a0),d7"); break;
    case P_STORE: ins(m, "move.l  d7,a0"); ins(m, "move.l  (a6)+,(a0)"); pop_tos(m); break;
    case P_CFETCH: ins(m, "move.l  d7,a0"); ins(m, "moveq   #0,d7"); ins(m, "move.b  (a0),d7"); break;
    case P_CSTORE: ins(m, "move.l  d7,a0"); ins(m, "move.l  (a6)+,d0"); ins(m, "move.b  d0,(a0)"); pop_tos(m); break;
    case P_TWOFETCH: ins(m, "move.l  d7,a0"); ins(m, "move.l  4(a0),-(a6)"); ins(m, "move.l  (a0),d7"); break;
    case P_TWOSTORE: ins(m, "move.l  d7,a0"); ins(m, "move.l  (a6)+,(a0)"); ins(m, "move.l  (a6)+,4(a0)"); pop_tos(m); break;
    case P_PSTORE: ins(m, "move.l  d7,a0"); ins(m, "move.l  (a6)+,d0"); ins(m, "add.l   d0,(a0)"); pop_tos(m); break;
    case P_ON: ins(m, "move.l  d7,a0"); ins(m, "moveq   #-1,d0"); ins(m, "move.l  d0,(a0)"); pop_tos(m); break;
    case P_OFF: ins(m, "move.l  d7,a0"); ins(m, "clr.l   (a0)"); pop_tos(m); break;
    case P_COUNT:
        ins(m, "move.l  d7,a0"); ins(m, "moveq   #0,d0"); ins(m, "move.b  (a0)+,d0"); ins(m, "move.l  a0,-(a6)"); ins(m, "move.l  d0,d7");
        break;
    case P_CMOVE: call(m, "rt_cmove"); break;
    case P_CMOVEUP: call(m, "rt_cmoveup"); break;
    case P_MOVE: call(m, "rt_move"); break;
    case P_FILL: call(m, "rt_fill"); break;

    /* screen */
    case P_EMIT: ins(m, "move.l  d7,d0"); call(m, "rt_emit"); pop_tos(m); break;
    case P_TYPE: call(m, "rt_type"); break;
    case P_CR: ins(m, "moveq   #10,d0"); call(m, "rt_emit"); break;
    case P_SPACE: ins(m, "moveq   #32,d0"); call(m, "rt_emit"); break;
    case P_PAGE: ins(m, "moveq   #12,d0"); call(m, "rt_emit"); break;

    /* system */
    case P_EXECUTE: ins(m, "move.l  d7,a0"); pop_tos(m); ins(m, "jsr     (a0)"); break;
    case P_CATCH: ins(m, "move.l  d7,a0"); pop_tos(m); call(m, "rt_catch"); break;
    case P_THROW: k = newk(m); ins(m, "tst.l   d7"); bk(m, "eq", k); ins(m, "jmp     rt_throw"); klabel(m, k); pop_tos(m); break;
    case P_BYE: ins(m, "jmp     rt_exit"); break;
    case P_BASE: push_tos(m); ins(m, "move.l  #rt_base,d7"); break;
    case P_PAD:
        push_tos(m);
        if (m->b.p->plat->pad) ins(m, "move.l  #$%X,d7", m->b.p->plat->pad);
        else ins(m, "move.l  #rt_pad,d7");
        break;
    case P_TIB:
        push_tos(m);
        if (m->b.p->plat->tib) ins(m, "move.l  #$%X,d7", m->b.p->plat->tib);
        else ins(m, "move.l  #rt_tib,d7");
        break;
    case P_CATCHING: push_tos(m); ins(m, "move.l  rt_handler,d7"); break;
    case P_UNDEF: ins(m, "jmp     rt_undef"); break;

    case P_OUT: case P_INP:
        diag_error(loc, "%s: the 68000 has no I/O ports", prim_info[p].name);
        break;
    default:
        diag_error(loc, "%s is not implemented in the 68000 back end yet", prim_info[p].name);
        break;
    }
}

/* ---------------------------------------------------------------- IR ops */

static void prologue(M *m) { if (m->frame) ins(m, "lea     -%d(sp),sp", m->frame); }

static void epilogue(M *m)
{
    if (m->frame) ins(m, "lea     %d(sp),sp", m->frame);
    ins(m, "rts");
}

static void jump(M *m, const char *cc, int L) { ins(m, "b%-6s %s__%d", cc ? cc : "ra", m->b.wl, L); }

/* returns the IR ops after i that it consumed */
static int gen_ir(M *m, Def *d, int i)
{
    Ir *x = &d->code.a[i];
    switch (x->op) {
    case I_LIT:
        push_tos(m);
        if (!x->v.sym && cell_of(x->v.n) >= -128 && cell_of(x->v.n) <= 127) ins(m, "moveq   #%d,d7", (int)cell_of(x->v.n));
        else ins(m, "move.l  #%s,d7", val_expr(m, x->v));
        break;
    case I_SLIT:
        push_tos(m); ins(m, "move.l  #%s,d7", val_expr(m, x->v));
        push_tos(m); ins(m, "move.l  #%d,d7", x->b);
        break;
    case I_PRIM: gen_prim(m, (Prim)x->a, x->loc); break;
    case I_CALL:
        if (!m->frame && i + 1 < d->code.n && d->code.a[i + 1].op == I_EXIT) {
            ins(m, "jmp     %s", gen_word_label(&m->b, x->w));     /* tail call */
            return 1;
        }
        ins(m, "jsr     %s", gen_word_label(&m->b, x->w));
        break;
    case I_LABEL: lab(m, "%s__%d", m->b.wl, x->a); break;
    case I_BRANCH: jump(m, NULL, x->a); break;
    case I_0BRANCH: ins(m, "tst.l   d7"); ins(m, "movem.l (a6)+,d7"); jump(m, "eq", x->a); break;     /* movem keeps the flags */
    case I_DO:                                  /* ( limit index -- ) */
        ins(m, "move.l  d7,%d(sp)", idx_off(m, x->a));
        ins(m, "move.l  (a6)+,%d(sp)", lim_off(m, x->a));
        pop_tos(m);
        if (x->b) {                             /* ?DO: nothing when index = limit */
            ins(m, "move.l  %d(sp),d0", idx_off(m, x->a));
            ins(m, "cmp.l   %d(sp),d0", lim_off(m, x->a));
            jump(m, "eq", x->c);
        }
        break;
    case I_LOOP:
        ins(m, "addq.l  #1,%d(sp)", idx_off(m, x->a));
        ins(m, "move.l  %d(sp),d0", idx_off(m, x->a));
        ins(m, "cmp.l   %d(sp),d0", lim_off(m, x->a));
        jump(m, "ne", x->b);
        break;
    case I_PLOOP:
        /* the loop ends when the index crosses the boundary between limit-1 and limit: with
           v = (index - limit) + 2^31, that is a signed overflow of v + step */
        ins(m, "move.l  %d(sp),d0", idx_off(m, x->a));
        ins(m, "sub.l   %d(sp),d0", lim_off(m, x->a));
        ins(m, "bchg    #31,d0");
        ins(m, "add.l   d7,%d(sp)", idx_off(m, x->a));
        ins(m, "add.l   d7,d0");                /* V: the boundary was crossed */
        ins(m, "movem.l (a6)+,d7");
        jump(m, "vc", x->b);
        break;
    case I_LEAVE: jump(m, NULL, x->c); break;
    case I_UNLOOP: case I_NOP: break;
    case I_LOOPI: push_tos(m); ins(m, "move.l  %d(sp),d7", idx_off(m, x->a)); break;
    case I_RPUSH: ins(m, "move.l  d7,%d(sp)", slot_off(x->a)); pop_tos(m); break;
    case I_RPOP: case I_RFETCH: push_tos(m); ins(m, "move.l  %d(sp),d7", slot_off(x->a)); break;
    case I_EXIT: epilogue(m); break;
    case I_BREAK: {
        const char *const *l;
        for (l = m->b.p->plat->brk; l && *l; l++) { buf_puts(m->b.out, *l); buf_putc(m->b.out, '\n'); }
        break;
    }
    default:
        diag_error(x->loc, "internal: IR op %s in compiled code", ir_opname(x->op));
        break;
    }
    return 0;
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
static void peephole(Lines *ls)
{
    int changed = 1, i, j, n;
    int c[4];
    char x[128], t[200];
    while (changed) {
        changed = 0;
        for (i = 0; i < ls->n; i++) {
            if (!line_is_code(ls->a[i])) continue;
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

static void gen_word(M *m, Word *w)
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
    m->frame = 4 * (d->nslots + 2 * d->nloops);
    gen_notes_reset();
    m->b.out = &body;
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        Buf snip = { 0 };
        int used;
        if (x->op != I_LABEL && x->op != I_EXIT && x->op != I_NOP) gen_source_comment(&m->b, x->loc);
        gen_code_note(&m->b, x);
        m->b.out = &snip;
        used = gen_ir(m, d, i);
        m->b.out = &body;
        if (used) gen_code_note(&m->b, &d->code.a[i + 1]);
        if (snip.n) { gen_code_note_flush(&body); buf_puts(&body, snip.s); }
        buf_free(&snip);
        i += used;
    }
    if (gen_notes_pending()) gen_code_note_flush(&body);
    m->b.out = &full;
    buf_printf(&full, "\n; ---- %s", w->name);
    if (w->loc.file) buf_printf(&full, "   (%s:%d)", gen_base_name(w->loc.file), w->loc.line);
    buf_puts(&full, "\n");
    lab(m, "%s", m->b.wl);
    prologue(m);
    if (body.s) buf_puts(&full, body.s);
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
static const AsmSyntax m68k_syntax = { "dc.b", "dc.l", "dc.b", m68k_builtin, falls_through, "even", 0 };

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
    buf_puts(&head, "        move.l  a6,rt_sp0               ; the empty data stack\n");
    buf_puts(&head, "        moveq   #0,d7                   ; the cell under it, in D7\n");
    buf_printf(&head, "        jsr     %s\n", gen_word_label(&m.b, p->entry));
    buf_puts(&head, "rt_exit:\n");
    buf_puts(&head, "        move.l  rt_bsp,sp\n");
    for (l = p->plat->exit; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        rts\n");
    buf_puts(&head, "rt_bsp: dc.l    0\n");
    buf_puts(&head, "rt_sp0: dc.l    0\n");

    buf_puts(out, head.s);
    buf_puts(out, m.b.o.s ? m.b.o.s : "");
    buf_puts(out, "\nforth_end:\n");
    buf_free(&head);
    return g_errors ? 1 : 0;
}

const Target target_m68k = { "m68k", m68k_generate };
