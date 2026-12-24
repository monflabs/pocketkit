/* ez80_gen.c - eZ80 code generation, in ADL mode: 24-bit registers, addresses and cells.
 *
 * Runtime model (the conventions of rt/ez80/):
 *   HL     the top of the data stack (TOS)
 *   IX     the rest of the data stack: (IX+0) is the second item, (IX+3) the third...; the
 *          stack grows down. rt_sp0 holds IX of the empty stack; DEPTH = (rt_sp0 - IX) / 3.
 *   SP     the return stack: return addresses, and a frame for each word that has >R cells
 *          or DO loops (3 bytes per cell). SP does not move inside a word between calls, so
 *          a cell is at a fixed offset from it: "ld iy, 0 / add iy, sp", then (IY+d).
 *   IY, A, BC, DE   scratch; runtime routines keep IX except where they say otherwise.
 *
 * The eZ80 has no instruction that reaches the top byte of HL alone, so the code works on
 * whole 24-bit registers (add, adc, sbc, ld rr,(ix+d), lea) or on memory, byte by byte (the
 * runtime routines for AND, OR, XOR and shifts). The code is plain: one snippet per IR op,
 * then a peephole pass that removes the push and pop of the TOS between snippets. What
 * every back end shares is in src/gen/.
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
} E;

#define ins(e, ...) gen_ins(&(e)->b, __VA_ARGS__)
#define lab(e, ...) gen_lab(&(e)->b, __VA_ARGS__)
#define val_expr(e, v) gen_val_expr(&(e)->b, v)

/* ---------------------------------------------------------------- stack helpers */

static void push_tos(E *e) { ins(e, "lea     ix, ix-3"); ins(e, "ld      (ix+0), hl"); }
static void pop_tos(E *e) { ins(e, "ld      hl, (ix+0)"); ins(e, "lea     ix, ix+3"); }
static void pop_de(E *e) { ins(e, "ld      de, (ix+0)"); ins(e, "lea     ix, ix+3"); }
static void drop_n(E *e, int n) { ins(e, "lea     ix, ix+%d", 3 * n); }
static void frame_base(E *e) { ins(e, "ld      iy, 0"); ins(e, "add     iy, sp"); }
static void call(E *e, const char *rt) { ins(e, "call    %s", rt); }

/* Z = (HL == 0); HL and DE unchanged */
static void test_hl(E *e) { ins(e, "add     hl, de"); ins(e, "or      a"); ins(e, "sbc     hl, de"); }

/* HL = Z ? -1 : 0 (true_if_z), or the reverse */
static void flag_from_z(E *e, int true_if_z)
{
    int k = gen_newlab(&e->b);
    ins(e, "ld      hl, 0");
    ins(e, "jr      %s, %s__k%d", true_if_z ? "nz" : "z", e->b.wl, k);
    ins(e, "dec     hl");
    gen_klabel(&e->b, k);
}

static void negate_hl(E *e) { ins(e, "ex      de, hl"); ins(e, "or      a"); ins(e, "sbc     hl, hl"); ins(e, "sbc     hl, de"); }

/* cells of the frame: >R slot k, then the index and limit of loop k */
static int slot_off(int k) { return 3 * k; }
static int idx_off(E *e, int k) { return 3 * (e->d->nslots + 2 * k); }
static int lim_off(E *e, int k) { return idx_off(e, k) + 3; }

/* ---------------------------------------------------------------- primitives */

/* a ( x1 x2 -- ) comparison: HL = x2, (IX+0) = x1; C = x1 < x2, after which x2 is gone */
static void cmp_setup(E *e, int is_signed, int swap)
{
    pop_de(e);                                  /* DE = x1, HL = x2 */
    if (is_signed) {
        ins(e, "ld      bc, 800000h");          /* adding 2^23 maps signed order onto unsigned */
        ins(e, "add     hl, bc");
        ins(e, "ex      de, hl");
        ins(e, "add     hl, bc");
    } else ins(e, "ex      de, hl");            /* HL = x1, DE = x2 */
    if (swap) ins(e, "ex      de, hl");
    ins(e, "or      a");
    ins(e, "sbc     hl, de");                   /* C = HL < DE */
}

static void gen_prim(E *e, Prim p, Loc loc)
{
    int k;
    switch (p) {
    /* stack */
    case P_DUP: push_tos(e); break;
    case P_DROP: pop_tos(e); break;
    case P_SWAP: ins(e, "ld      de, (ix+0)"); ins(e, "ld      (ix+0), hl"); ins(e, "ex      de, hl"); break;
    case P_OVER: ins(e, "ld      de, (ix+0)"); push_tos(e); ins(e, "ex      de, hl"); break;
    case P_NIP: drop_n(e, 1); break;
    case P_TUCK:
        ins(e, "ld      de, (ix+0)"); ins(e, "ld      (ix+0), hl"); ins(e, "lea     ix, ix-3"); ins(e, "ld      (ix+0), de");
        break;
    case P_ROT:                                 /* ( a b c -- b c a ) */
        ins(e, "ld      de, (ix+3)"); ins(e, "ld      bc, (ix+0)"); ins(e, "ld      (ix+3), bc");
        ins(e, "ld      (ix+0), hl"); ins(e, "ex      de, hl");
        break;
    case P_MROT:                                /* ( a b c -- c a b ) */
        ins(e, "ld      de, (ix+0)"); ins(e, "ld      bc, (ix+3)"); ins(e, "ld      (ix+3), hl");
        ins(e, "ld      (ix+0), bc"); ins(e, "ex      de, hl");
        break;
    case P_QDUP:
        k = gen_newlab(&e->b);
        test_hl(e);
        ins(e, "jr      z, %s__k%d", e->b.wl, k);
        push_tos(e);
        gen_klabel(&e->b, k);
        break;
    case P_TWODUP: ins(e, "ld      de, (ix+0)"); ins(e, "lea     ix, ix-6"); ins(e, "ld      (ix+3), hl"); ins(e, "ld      (ix+0), de"); break;
    case P_TWODROP: ins(e, "ld      hl, (ix+3)"); drop_n(e, 2); break;
    case P_TWOSWAP:                             /* ( a b c d -- c d a b ) */
        ins(e, "ld      de, (ix+0)"); ins(e, "ld      bc, (ix+6)"); ins(e, "ld      (ix+6), de");
        ins(e, "ld      (ix+0), bc"); ins(e, "ld      de, (ix+3)"); ins(e, "ld      (ix+3), hl");
        ins(e, "ex      de, hl");
        break;
    case P_TWOOVER:                             /* ( a b c d -- a b c d a b ) */
        ins(e, "lea     ix, ix-6"); ins(e, "ld      (ix+3), hl"); ins(e, "ld      de, (ix+12)");
        ins(e, "ld      (ix+0), de"); ins(e, "ld      hl, (ix+9)");
        break;
    case P_PICK:                                /* HL = (IX + 3n) */
        ins(e, "push    hl"); ins(e, "pop     de"); ins(e, "add     hl, hl"); ins(e, "add     hl, de");
        ins(e, "push    ix"); ins(e, "pop     de"); ins(e, "add     hl, de"); ins(e, "ld      hl, (hl)");
        break;
    case P_DEPTH: push_tos(e); call(e, "rt_depth"); break;
    case P_CLEAR: ins(e, "ld      ix, (rt_sp0)"); break;
    case P_SPFETCH: push_tos(e); ins(e, "push    ix"); ins(e, "pop     hl"); break;
    case P_SPSTORE: ins(e, "push    hl"); ins(e, "pop     ix"); pop_tos(e); break;

    /* arithmetic */
    case P_PLUS: pop_de(e); ins(e, "add     hl, de"); break;
    case P_MINUS: pop_de(e); ins(e, "ex      de, hl"); ins(e, "or      a"); ins(e, "sbc     hl, de"); break;
    case P_STAR: pop_de(e); call(e, "rt_mul"); break;
    case P_SLASH: call(e, "rt_slash"); break;
    case P_MOD: call(e, "rt_mod"); break;
    case P_SLMOD: call(e, "rt_slmod"); break;
    case P_STARSLASH: call(e, "rt_starslash"); break;
    case P_STARSLMOD: call(e, "rt_starslmod"); break;
    case P_NEGATE: negate_hl(e); break;
    case P_ABS:
        k = gen_newlab(&e->b);
        ins(e, "push    hl"); ins(e, "add     hl, hl"); ins(e, "pop     hl");
        ins(e, "jr      nc, %s__k%d", e->b.wl, k);
        negate_hl(e);
        gen_klabel(&e->b, k);
        break;
    case P_MAX: call(e, "rt_max"); break;
    case P_MIN: call(e, "rt_min"); break;
    case P_UMAX: case P_UMIN:
        k = gen_newlab(&e->b);
        pop_de(e); ins(e, "or      a"); ins(e, "sbc     hl, de"); ins(e, "add     hl, de");
        ins(e, "jr      %s, %s__k%d", p == P_UMAX ? "nc" : "c", e->b.wl, k);
        ins(e, "ex      de, hl");
        gen_klabel(&e->b, k);
        break;
    case P_INC: case P_CHARPLUS: ins(e, "inc     hl"); break;
    case P_DEC: ins(e, "dec     hl"); break;
    case P_INC2: ins(e, "inc     hl"); ins(e, "inc     hl"); break;
    case P_DEC2: ins(e, "dec     hl"); ins(e, "dec     hl"); break;
    case P_CELLPLUS: ins(e, "inc     hl"); ins(e, "inc     hl"); ins(e, "inc     hl"); break;
    case P_CELLS: ins(e, "push    hl"); ins(e, "pop     de"); ins(e, "add     hl, hl"); ins(e, "add     hl, de"); break;
    case P_TWOSTAR: ins(e, "add     hl, hl"); break;
    case P_TWOSLASH: call(e, "rt_twoslash"); break;
    case P_CHARS: case P_ALIGNED: break;
    case P_LSHIFT: call(e, "rt_lshift"); break;
    case P_RSHIFT: call(e, "rt_rshift"); break;
    case P_MSTAR: call(e, "rt_mstar"); break;
    case P_UMSTAR: call(e, "rt_umstar"); break;
    case P_UMSLMOD: call(e, "rt_umslmod"); break;
    case P_SMREM: call(e, "rt_smrem"); break;
    case P_FMMOD: call(e, "rt_fmmod"); break;
    case P_MPLUS: call(e, "rt_mplus"); break;
    case P_STOD: push_tos(e); ins(e, "add     hl, hl"); ins(e, "sbc     hl, hl"); break;
    case P_DPLUS:                               /* ( lo1 hi1 lo2 hi2 -- lo hi ) */
        ins(e, "ex      de, hl"); ins(e, "ld      hl, (ix+6)"); ins(e, "ld      bc, (ix+0)"); ins(e, "add     hl, bc");
        ins(e, "ld      (ix+6), hl"); ins(e, "ld      hl, (ix+3)"); ins(e, "adc     hl, de"); drop_n(e, 2);
        break;
    case P_DMINUS:
        ins(e, "ex      de, hl"); ins(e, "ld      hl, (ix+6)"); ins(e, "ld      bc, (ix+0)"); ins(e, "or      a");
        ins(e, "sbc     hl, bc"); ins(e, "ld      (ix+6), hl"); ins(e, "ld      hl, (ix+3)"); ins(e, "sbc     hl, de");
        drop_n(e, 2);
        break;
    case P_DNEGATE: call(e, "rt_dnegate"); break;
    case P_DABS:
        ins(e, "push    hl"); ins(e, "add     hl, hl"); ins(e, "pop     hl");
        ins(e, "call    c, rt_dnegate");
        break;
    case P_DTOS: call(e, "rt_dtos"); break;
    case P_D2STAR:
        ins(e, "ld      de, (ix+0)"); ins(e, "ex      de, hl"); ins(e, "add     hl, hl"); ins(e, "ld      (ix+0), hl");
        ins(e, "ex      de, hl"); ins(e, "adc     hl, hl");
        break;
    case P_D2SLASH: call(e, "rt_d2slash"); break;

    /* logic and comparison */
    case P_AND: call(e, "rt_and"); break;
    case P_OR: call(e, "rt_or"); break;
    case P_XOR: call(e, "rt_xor"); break;
    case P_INVERT: negate_hl(e); ins(e, "dec     hl"); break;
    case P_EQ: case P_NE: pop_de(e); ins(e, "or      a"); ins(e, "sbc     hl, de"); flag_from_z(e, p == P_EQ); break;
    case P_LT: cmp_setup(e, 1, 0); ins(e, "sbc     hl, hl"); break;
    case P_GT: cmp_setup(e, 1, 1); ins(e, "sbc     hl, hl"); break;
    case P_ULT: cmp_setup(e, 0, 0); ins(e, "sbc     hl, hl"); break;
    case P_UGT: cmp_setup(e, 0, 1); ins(e, "sbc     hl, hl"); break;
    case P_ZEQ: ins(e, "ld      de, 1"); ins(e, "or      a"); ins(e, "sbc     hl, de"); ins(e, "sbc     hl, hl"); break;
    case P_ZNE: ins(e, "ex      de, hl"); ins(e, "or      a"); ins(e, "sbc     hl, hl"); ins(e, "sbc     hl, de"); ins(e, "sbc     hl, hl"); break;
    case P_ZLT: ins(e, "add     hl, hl"); ins(e, "sbc     hl, hl"); break;
    case P_ZGT:
        ins(e, "ld      de, 800000h"); ins(e, "add     hl, de"); ins(e, "ex      de, hl"); ins(e, "or      a");
        ins(e, "sbc     hl, de"); ins(e, "sbc     hl, hl");
        break;
    case P_WITHIN:                              /* (n-lo) U< (hi-lo) */
        ins(e, "ld      de, (ix+0)"); ins(e, "or      a"); ins(e, "sbc     hl, de"); ins(e, "ex      de, hl");
        ins(e, "push    hl"); ins(e, "ld      hl, (ix+3)"); ins(e, "pop     bc"); ins(e, "or      a");
        ins(e, "sbc     hl, bc"); ins(e, "or      a"); ins(e, "sbc     hl, de"); ins(e, "sbc     hl, hl");
        drop_n(e, 2);
        break;
    case P_DZEQ:
        pop_de(e);                              /* DE = low cell, HL = high cell */
        test_hl(e);
        ins(e, "ld      hl, 0");
        k = gen_newlab(&e->b);
        ins(e, "jr      nz, %s__k%d", e->b.wl, k);
        ins(e, "ex      de, hl");               /* the high cell is 0: zero when the low cell is */
        ins(e, "ld      de, 1"); ins(e, "or      a"); ins(e, "sbc     hl, de"); ins(e, "sbc     hl, hl");
        gen_klabel(&e->b, k);
        break;
    case P_DZLT: drop_n(e, 1); ins(e, "add     hl, hl"); ins(e, "sbc     hl, hl"); break;
    case P_DEQ: call(e, "rt_deq"); break;
    case P_DLT: call(e, "rt_dlt"); break;
    case P_DULT: call(e, "rt_dult"); break;

    /* memory */
    case P_FETCH: ins(e, "ld      hl, (hl)"); break;
    case P_STORE: ins(e, "ld      de, (ix+0)"); ins(e, "ld      (hl), de"); ins(e, "ld      hl, (ix+3)"); drop_n(e, 2); break;
    case P_CFETCH: ins(e, "ld      a, (hl)"); ins(e, "or      a"); ins(e, "sbc     hl, hl"); ins(e, "ld      l, a"); break;
    case P_CSTORE: ins(e, "ld      a, (ix+0)"); ins(e, "ld      (hl), a"); ins(e, "ld      hl, (ix+3)"); drop_n(e, 2); break;
    case P_TWOFETCH:                            /* ( a -- x1 x2 ): x2 at a, x1 at a+3 */
        ins(e, "ld      de, (hl)"); ins(e, "inc     hl"); ins(e, "inc     hl"); ins(e, "inc     hl");
        ins(e, "ld      hl, (hl)"); push_tos(e); ins(e, "ex      de, hl");
        break;
    case P_TWOSTORE:                            /* ( x1 x2 a -- ) */
        ins(e, "ld      de, (ix+0)"); ins(e, "ld      (hl), de"); ins(e, "inc     hl"); ins(e, "inc     hl");
        ins(e, "inc     hl"); ins(e, "ld      de, (ix+3)"); ins(e, "ld      (hl), de"); ins(e, "ld      hl, (ix+6)");
        drop_n(e, 3);
        break;
    case P_PSTORE:
        ins(e, "ld      de, (ix+0)"); ins(e, "push    hl"); ins(e, "ld      hl, (hl)"); ins(e, "add     hl, de");
        ins(e, "pop     de"); ins(e, "ex      de, hl"); ins(e, "ld      (hl), de"); ins(e, "ld      hl, (ix+3)");
        drop_n(e, 2);
        break;
    case P_ON: case P_OFF:
        ins(e, "ld      de, %d", p == P_ON ? -1 : 0); ins(e, "ld      (hl), de"); pop_tos(e);
        break;
    case P_COUNT:
        ins(e, "ld      a, (hl)"); ins(e, "inc     hl"); push_tos(e); ins(e, "or      a"); ins(e, "sbc     hl, hl");
        ins(e, "ld      l, a");
        break;
    case P_CMOVE: call(e, "rt_cmove"); break;
    case P_CMOVEUP: call(e, "rt_cmoveup"); break;
    case P_MOVE: call(e, "rt_move"); break;
    case P_FILL: call(e, "rt_fill"); break;

    /* screen */
    case P_EMIT: ins(e, "ld      a, l"); call(e, "rt_emit"); pop_tos(e); break;
    case P_TYPE: call(e, "rt_type"); break;
    case P_CR: ins(e, "ld      a, 0Ah"); call(e, "rt_emit"); break;
    case P_SPACE: ins(e, "ld      a, ' '"); call(e, "rt_emit"); break;
    case P_PAGE: ins(e, "ld      a, 0Ch"); call(e, "rt_emit"); break;

    /* ports: a 16-bit I/O address */
    case P_OUT: ins(e, "push    hl"); ins(e, "pop     bc"); ins(e, "ld      a, (ix+0)"); ins(e, "out     (c), a");
        ins(e, "ld      hl, (ix+3)"); drop_n(e, 2); break;
    case P_INP: ins(e, "push    hl"); ins(e, "pop     bc"); ins(e, "in      a, (c)"); ins(e, "or      a");
        ins(e, "sbc     hl, hl"); ins(e, "ld      l, a"); break;

    /* system */
    case P_EXECUTE: ins(e, "ex      de, hl"); pop_tos(e); call(e, "rt_exec_de"); break;
    case P_CATCH: ins(e, "ex      de, hl"); pop_tos(e); call(e, "rt_catch"); break;
    case P_THROW: test_hl(e); ins(e, "jp      nz, rt_throw"); pop_tos(e); break;
    case P_BYE: ins(e, "jp      rt_exit"); break;
    case P_BASE: push_tos(e); ins(e, "ld      hl, rt_base"); break;
    case P_PAD: push_tos(e); ins(e, "ld      hl, 0%06Xh", e->b.p->plat->pad); break;
    case P_TIB: push_tos(e); ins(e, "ld      hl, 0%06Xh", e->b.p->plat->tib); break;
    case P_CATCHING: push_tos(e); ins(e, "ld      hl, (rt_handler)"); break;
    case P_UNDEF: ins(e, "jp      rt_undef"); break;

    default:
        if (prim_mcall(p)) {                /* a machine word: HL (1), DE HL (2), BC DE HL (3) */
            int in = prim_info[p].in, out = prim_info[p].out;
            if (in == 0) push_tos(e);
            if (in >= 2) pop_de(e);
            if (in >= 3) { ins(e, "ld      bc, (ix+0)"); drop_n(e, 1); }
            call(e, prim_needs(p));
            if (out == 0) pop_tos(e);
            if (out == 2) { ins(e, "lea     ix, ix-3"); ins(e, "ld      (ix+0), de"); }
        } else
            diag_error(loc, "%s is not implemented in the eZ80 back end yet", prim_info[p].name);
        break;
    }
}

/* ---------------------------------------------------------------- IR ops */

static void prologue(E *e)
{
    if (!e->frame) return;
    ins(e, "ld      iy, %d", -e->frame);
    ins(e, "add     iy, sp");
    ins(e, "ld      sp, iy");
}

static void epilogue(E *e)
{
    if (e->frame) {
        ins(e, "ld      iy, %d", e->frame);
        ins(e, "add     iy, sp");
        ins(e, "ld      sp, iy");
    }
    ins(e, "ret");
}

static void jump(E *e, const char *cc, int L)
{
    if (cc) ins(e, "jp      %s, %s__%d", cc, e->b.wl, L);
    else ins(e, "jp      %s__%d", e->b.wl, L);
}

/* returns the IR ops after i that it consumed */
static int gen_ir(E *e, Def *d, int i)
{
    Ir *x = &d->code.a[i];
    switch (x->op) {
    case I_LIT: push_tos(e); ins(e, "ld      hl, %s", val_expr(e, x->v)); break;
    case I_SLIT:
        push_tos(e); ins(e, "ld      hl, %s", val_expr(e, x->v));
        push_tos(e); ins(e, "ld      hl, %d", x->b);
        break;
    case I_PRIM: gen_prim(e, (Prim)x->a, x->loc); break;
    case I_CALL:
        if (!e->frame && i + 1 < d->code.n && d->code.a[i + 1].op == I_EXIT) {
            ins(e, "jp      %s", gen_word_label(&e->b, x->w));     /* tail call */
            return 1;
        }
        ins(e, "call    %s", gen_word_label(&e->b, x->w));
        break;
    case I_LABEL: lab(e, "%s__%d", e->b.wl, x->a); break;
    case I_BRANCH: jump(e, NULL, x->a); break;
    case I_0BRANCH: test_hl(e); pop_tos(e); jump(e, "z", x->a); break;
    case I_DO:                                  /* ( limit index -- ) */
        if (x->b) { ins(e, "ld      de, (ix+0)"); ins(e, "or      a"); ins(e, "sbc     hl, de"); ins(e, "add     hl, de"); }
        frame_base(e);
        ins(e, "ld      (iy+%d), hl", idx_off(e, x->a));
        ins(e, "ld      hl, (ix+0)");
        ins(e, "ld      (iy+%d), hl", lim_off(e, x->a));
        ins(e, "ld      hl, (ix+3)");
        drop_n(e, 2);
        if (x->b) jump(e, "z", x->c);           /* ?DO with index = limit: the flags of the test */
        break;
    case I_LOOP:
        frame_base(e);
        ins(e, "ld      de, (iy+%d)", idx_off(e, x->a));
        ins(e, "inc     de");
        ins(e, "ld      (iy+%d), de", idx_off(e, x->a));
        ins(e, "ld      bc, (iy+%d)", lim_off(e, x->a));
        ins(e, "ex      de, hl");
        ins(e, "or      a");
        ins(e, "sbc     hl, bc");
        ins(e, "ex      de, hl");
        jump(e, "nz", x->b);
        break;
    case I_PLOOP:
        /* the loop ends when the index crosses the boundary between limit-1 and limit: with
           v = (index - limit) + 2^23, that is a signed overflow of v + step */
        ins(e, "ex      de, hl");               /* DE = step */
        frame_base(e);
        ins(e, "ld      hl, (iy+%d)", idx_off(e, x->a));
        ins(e, "add     hl, de");
        ins(e, "ld      (iy+%d), hl", idx_off(e, x->a));
        ins(e, "or      a");
        ins(e, "sbc     hl, de");               /* the old index */
        ins(e, "ld      bc, (iy+%d)", lim_off(e, x->a));
        ins(e, "or      a");
        ins(e, "sbc     hl, bc");
        ins(e, "ld      bc, 800000h");
        ins(e, "add     hl, bc");
        ins(e, "or      a");
        ins(e, "adc     hl, de");               /* P/V: the boundary was crossed */
        pop_tos(e);
        jump(e, "po", x->b);
        break;
    case I_LEAVE: jump(e, NULL, x->c); break;
    case I_UNLOOP: case I_NOP: break;
    case I_LOOPI: push_tos(e); frame_base(e); ins(e, "ld      hl, (iy+%d)", idx_off(e, x->a)); break;
    case I_RPUSH: frame_base(e); ins(e, "ld      (iy+%d), hl", slot_off(x->a)); pop_tos(e); break;
    case I_RPOP: case I_RFETCH: push_tos(e); frame_base(e); ins(e, "ld      hl, (iy+%d)", slot_off(x->a)); break;
    case I_EXIT: epilogue(e); break;
    case I_BREAK: {
        const char *const *l;
        for (l = e->b.p->plat->brk; l && *l; l++) { buf_puts(e->b.out, *l); buf_putc(e->b.out, '\n'); }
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

/* Between snippets the TOS is often pushed and popped at once. On consecutive code lines:
 *   push TOS, pop TOS                  -> nothing
 *   pop TOS, push TOS                  -> ld hl, (ix+0)
 *   push TOS, ld hl, X, pop DE         -> ex de, hl / ld hl, X      (X: a number or label)
 */
static void peephole(Lines *ls)
{
    int changed = 1, i, j, n;
    int c[5];
    while (changed) {
        changed = 0;
        for (i = 0; i < ls->n; i++) {
            if (!line_is_code(ls->a[i])) continue;
            c[0] = i;
            for (n = 1, j = i; n < 5; n++) {
                j = lines_next_code(ls, j);
                if (j < 0 || !line_is_code(ls->a[j])) break;
                c[n] = j;
            }
            if (n >= 4 && is(ls->a[c[0]], "lea     ix, ix-3") && is(ls->a[c[1]], "ld      (ix+0), hl")
                && is(ls->a[c[2]], "ld      hl, (ix+0)") && is(ls->a[c[3]], "lea     ix, ix+3")) {
                for (j = 0; j < 4; j++) line_kill(ls, c[j]);
                changed = 1;
            } else if (n >= 4 && is(ls->a[c[0]], "ld      hl, (ix+0)") && is(ls->a[c[1]], "lea     ix, ix+3")
                       && is(ls->a[c[2]], "lea     ix, ix-3") && is(ls->a[c[3]], "ld      (ix+0), hl")) {
                for (j = 1; j < 4; j++) line_kill(ls, c[j]);
                changed = 1;
            } else if (n >= 5 && is(ls->a[c[0]], "lea     ix, ix-3") && is(ls->a[c[1]], "ld      (ix+0), hl")
                       && !strncmp(line_op(ls->a[c[2]]), "ld      hl, ", 12) && !strchr(line_op(ls->a[c[2]]), '(')
                       && is(ls->a[c[3]], "ld      de, (ix+0)") && is(ls->a[c[4]], "lea     ix, ix+3")) {
                char t[200];
                snprintf(t, sizeof t, "%s", ls->a[c[2]]);
                lines_set(ls, c[0], "        ex      de, hl");
                lines_set(ls, c[1], t);
                line_kill(ls, c[2]); line_kill(ls, c[3]); line_kill(ls, c[4]);
                changed = 1;
            }
        }
    }
}

/* ---------------------------------------------------------------- words */

static void gen_word(E *e, Word *w)
{
    Def *d = w->def;
    Buf body = { 0 }, full = { 0 };
    Lines ls = { 0 };
    int i;
    e->b.w = w;
    e->d = d;
    e->b.wl = gen_word_label(&e->b, w);
    e->b.klab = 0;
    e->b.last_file = NULL;
    e->frame = 3 * (d->nslots + 2 * d->nloops);
    if (e->frame > 126)
        diag_error(w->loc, "%s: too many >R cells and loops for the eZ80 back end (%d bytes, at most 126)", w->name, e->frame);
    gen_notes_reset();
    e->b.out = &body;
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        Buf snip = { 0 };
        int used;
        if (x->op != I_LABEL && x->op != I_EXIT && x->op != I_NOP) gen_source_comment(&e->b, x->loc);
        gen_code_note(&e->b, x);
        e->b.out = &snip;
        used = gen_ir(e, d, i);
        e->b.out = &body;
        if (used) gen_code_note(&e->b, &d->code.a[i + 1]);
        if (snip.n) { gen_code_note_flush(&body); buf_puts(&body, snip.s); }
        buf_free(&snip);
        i += used;
    }
    if (gen_notes_pending()) gen_code_note_flush(&body);
    e->b.out = &full;
    buf_printf(&full, "\n; ---- %s", w->name);
    if (w->loc.file) buf_printf(&full, "   (%s:%d)", gen_base_name(w->loc.file), w->loc.line);
    buf_puts(&full, "\n");
    lab(e, "%s", e->b.wl);
    prologue(e);
    if (body.s) buf_puts(&full, body.s);
    lines_split(full.s, &ls);
    peephole(&ls);
    for (i = 0; i < ls.n; i++)
        if (ls.a[i][0]) { buf_puts(&e->b.o, ls.a[i]); buf_putc(&e->b.o, '\n'); }
    lines_free(&ls);
    buf_free(&body);
    buf_free(&full);
    e->b.out = &e->b.o;
}

/* ---------------------------------------------------------------- program */

static const char *line_end(const char *p) { const char *q = strchr(p, '\n'); return q ? q + 1 : p + strlen(p); }

/* the last instruction of [s, e) is not ret or an unconditional jp / jr */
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
        if (n) strcpy(last, t);
        p = le;
    }
    if (!strcmp(last, "ret") || !strcmp(last, "reti") || !strcmp(last, "retn")) return 0;
    if ((!strncmp(last, "jp ", 3) || !strncmp(last, "jr ", 3)) && !strchr(last, ',')) return 0;
    return 1;
}

static const char *const ez80_builtin[] = { "rt_exit", "rt_bsp", "rt_sp0", NULL };
static const AsmSyntax ez80_syntax = { "defb", "dw24", "defm", ez80_builtin, falls_through, NULL, 0 };

static int ez80_generate(Program *p, Analysis *an, Buf *out)
{
    E e;
    int i;
    const char *const *l;
    Buf head = { 0 };
    memset(&e, 0, sizeof e);
    e.b.p = p;
    e.b.an = an;
    e.b.syn = &ez80_syntax;
    e.b.out = &e.b.o;
    for (i = 0; i < an->code.n; i++) gen_word(&e, an->code.a[i]);
    buf_puts(&e.b.o, "\n; ======== data ========\n");
    gen_data(&e.b);
    gen_strings(&e.b);
    gen_runtime(&e.b);

    buf_printf(&head, "; Generated by pkforth " PKFORTH_VERSION ". Zilog's syntax (ZDS II): pkforth -o file.bin assembles it.\n");
    buf_printf(&head, "; eZ80, ADL mode: 24-bit cells. Data stack: TOS in HL, the rest at IX. Return stack: SP. Entry word: %s\n",
               p->entry->name);
    buf_printf(&head, "; Target: %s\n\n", p->plat->desc);
    if (p->plat->include) buf_printf(&head, "        include \"%s\"\n", p->plat->include);
    buf_puts(&head, "        .assume adl=1                   ; 24-bit addresses and registers\n");
    buf_printf(&head, "        org     0%06Xh\n", p->org);
    if (p->plat->head) for (l = p->plat->head; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "\n");
    buf_puts(&head, "; ======== start: set up the stacks, run the entry word, return ========\n");
    buf_puts(&head, "forth_start:\n");
    buf_puts(&head, "        ld      (rt_bsp), sp            ; the caller's stack\n");
    for (l = p->plat->start; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        ld      (rt_sp0), ix            ; the empty data stack\n");
    buf_puts(&head, "        ld      hl, 0                   ; the cell under it, in HL\n");
    buf_printf(&head, "        call    %s\n", gen_word_label(&e.b, p->entry));
    buf_puts(&head, "rt_exit:\n");
    buf_puts(&head, "        ld      sp, (rt_bsp)\n");
    for (l = p->plat->exit; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        ret\n");
    buf_puts(&head, "rt_bsp: dw24    0\n");
    buf_puts(&head, "rt_sp0: dw24    0\n");

    buf_puts(out, head.s);
    buf_puts(out, e.b.o.s ? e.b.o.s : "");
    buf_puts(out, "\nforth_end:\n");
    buf_free(&head);
    return g_errors ? 1 : 0;
}

const Target target_ez80 = { "ez80", ez80_generate };
