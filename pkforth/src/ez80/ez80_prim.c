/* ez80_prim.c - eZ80 code generation: the generic code of each primitive (gen_prim), for the
 * canonical stack: the TOS in HL, the rest at IX. The engine (src/gen/vgen.c) makes the stack
 * canonical first, when ez80_opt.c has no specialised code for the primitive. */
#include "ez80.h"

/* ---------------------------------------------------------------- stack helpers */

void push_tos(E *e) { ins(e, "lea     ix, ix-3"); ins(e, "ld      (ix+0), hl"); }
void pop_tos(E *e) { ins(e, "ld      hl, (ix+0)"); ins(e, "lea     ix, ix+3"); }
void pop_de(E *e) { ins(e, "ld      de, (ix+0)"); ins(e, "lea     ix, ix+3"); }
void drop_n(E *e, int n) { ins(e, "lea     ix, ix+%d", 3 * n); }
void call(E *e, const char *rt) { ins(e, "call    %s", rt); }

/* Z = (HL == 0); HL and DE unchanged */
void test_hl(E *e) { ins(e, "add     hl, de"); ins(e, "or      a"); ins(e, "sbc     hl, de"); }

/* HL = Z ? -1 : 0 (true_if_z), or the reverse */
void flag_from_z(E *e, int true_if_z)
{
    int k = gen_newlab(&e->b);
    ins(e, "ld      hl, 0");
    ins(e, "jr      %s, %s__k%d", true_if_z ? "nz" : "z", e->b.wl, k);
    ins(e, "dec     hl");
    gen_klabel(&e->b, k);
}

void negate_hl(E *e) { ins(e, "ex      de, hl"); ins(e, "or      a"); ins(e, "sbc     hl, hl"); ins(e, "sbc     hl, de"); }

/* cells of the frame: >R slot k, then the index and limit of loop k */
int slot_off(int k) { return 3 * k; }
int idx_off(E *e, int k) { return 3 * (e->d->nslots + 2 * k); }
int lim_off(E *e, int k) { return idx_off(e, k) + 3; }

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

void gen_prim(E *e, Prim p, Loc loc)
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
    case P_SLASH: pop_de(e); call(e, "rt_slmod"); break;
    case P_MOD: pop_de(e); call(e, "rt_slmod"); ins(e, "ex      de, hl"); break;
    case P_SLMOD: ins(e, "ld      de, (ix+0)"); call(e, "rt_slmod"); ins(e, "ld      (ix+0), de"); break;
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
    case P_AND: pop_de(e); call(e, "rt_and"); break;
    case P_OR: pop_de(e); call(e, "rt_or"); break;
    case P_XOR: pop_de(e); call(e, "rt_xor"); break;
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

    /* floating point: IEEE 754 binary32 in two cells (rt/ez80/fop.asm, on the Z80's routines) */
    case P_FPLUS: call(e, "rt_fplus"); break;
    case P_FMINUS: call(e, "rt_fminus"); break;
    case P_FSTAR: call(e, "rt_fstar"); break;
    case P_FSLASH: call(e, "rt_fslash"); break;
    case P_FTRUNC: call(e, "rt_ftrunc"); break;
    case P_FLOOR: call(e, "rt_floor"); break;
    case P_FROUND: call(e, "rt_fround"); break;
    case P_DTOF: call(e, "rt_dtof"); break;
    case P_FTOD: call(e, "rt_ftod"); break;
    case P_FSCALE: call(e, "rt_fscale"); break;
    /* f64's limbs (f64limb.asm) */
    case P_NADD: call(e, "rt_nadd"); break;
    case P_NSUB: call(e, "rt_nsub"); break;
    case P_NMULS: call(e, "rt_nmuls"); break;
    case P_NMULADD: call(e, "rt_nmuladd"); break;
    case P_NMULSUB: call(e, "rt_nmulsub"); break;
    case P_NSHL: call(e, "rt_nshl"); break;
    case P_NSHR: call(e, "rt_nshr"); break;
    case P_NCMP: call(e, "rt_ncmp"); break;
    case P_NDIVS: call(e, "rt_ndivs"); break;
    case P_CLZ: call(e, "rt_clz"); break;
    case P_FCMP: call(e, "rt_fcmpd"); break;      /* f32's comparison (fcmp.asm) */
    case P_FSCMP: call(e, "rt_fscmp"); break;
    /* f32-stack's arithmetic in place (fstack.asm): HL = the float stack pointer's cell */
    case P_FSPLUS: case P_FSMINUS: case P_FSSTAR: case P_FSSLASH: case P_FSTRUNC: case P_FSFLOOR: case P_FSROUND:
        call(e, p == P_FSPLUS ? "rt_fsplus" : p == P_FSMINUS ? "rt_fsminus" : p == P_FSSTAR ? "rt_fsstar" :
            p == P_FSSLASH ? "rt_fsslash" : p == P_FSTRUNC ? "rt_fstrunc" : p == P_FSFLOOR ? "rt_fsfloor" : "rt_fsround");
        pop_tos(e);
        break;
    case P_FNEGATE: case P_FABS:                /* the high cell's bit 15, and its sign extension */
        ins(e, "ld      a, h");
        ins(e, p == P_FNEGATE ? "xor     80h" : "and     7Fh");
        ins(e, "ld      b, a");
        ins(e, "ld      c, l");
        ins(e, "rla");
        ins(e, "sbc     hl, hl");
        ins(e, "ld      h, b");
        ins(e, "ld      l, c");
        break;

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
