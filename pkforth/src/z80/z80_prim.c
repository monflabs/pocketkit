/* z80_prim.c - Z80 code generation: the generic code of each primitive, for the canonical
 * stack (the TOS in HL, the rest in memory). The runtime model is described in z80_gen.c. */
#include "z80.h"

/* Compare A with a constant byte for an equality test (only Z, and C = 0, are used):
   or a is 1 byte and 3 T-states shorter than cp 0. */
void cp_byte(G *g, int n) { n &= 255; if (n) ins(g, "cp      %d", n); else ins(g, "or      a"); }

/* ---------------------------------------------------------------- primitives */

static void negate_hl(G *g)
{
    ins(g, "xor     a");
    ins(g, "sub     l");
    ins(g, "ld      l, a");
    ins(g, "sbc     a, a");
    ins(g, "sub     h");
    ins(g, "ld      h, a");
}

static void flag_from_z(G *g, int true_if_z)     /* HL = Z ? -1 : 0 (or the reverse) */
{
    int k = newlab(g);
    ins(g, "ld      hl, 0");
    ins(g, "jr      %s, %s__k%d", true_if_z ? "nz" : "z", g->b.wl, k);
    ins(g, "dec     hl");
    klabel(g, k);
}

static void flip_signs_hl_de(G *g)
{
    ins(g, "ld      a, h");
    ins(g, "xor     80h");
    ins(g, "ld      h, a");
    ins(g, "ld      a, d");
    ins(g, "xor     80h");
    ins(g, "ld      d, a");
}

static void dnegate(G *g)   /* HL = high, (SP) = low */
{
    ins(g, "pop     de");
    ins(g, "ld      b, h");
    ins(g, "ld      c, l");
    ins(g, "ld      hl, 0");
    ins(g, "or      a");
    ins(g, "sbc     hl, de");
    ins(g, "push    hl");
    ins(g, "ld      hl, 0");
    ins(g, "sbc     hl, bc");
}

static void logic(G *g, const char *op)
{
    ins(g, "pop     de");
    ins(g, "ld      a, l");
    ins(g, "%-7s e", op);
    ins(g, "ld      l, a");
    ins(g, "ld      a, h");
    ins(g, "%-7s d", op);
    ins(g, "ld      h, a");
}

void gen_prim(G *g, Prim p, Loc loc)
{
    int k;
    switch (p) {
    /* stack */
    case P_DUP: ins(g, "push    hl"); break;
    case P_DROP: ins(g, "pop     hl"); break;
    case P_SWAP: ins(g, "ex      (sp), hl"); break;
    case P_OVER: ins(g, "pop     de"); ins(g, "push    de"); ins(g, "push    hl"); ins(g, "ex      de, hl"); break;
    case P_ROT:                         /* ( a b c -- b c a ) */
        if (bc_reserved(g)) {            /* BC holds a loop index or >R: without it (67 T instead of 61) */
            ins(g, "pop     de"); ins(g, "ex      (sp), hl"); ins(g, "ex      de, hl");
            ins(g, "ex      (sp), hl"); ins(g, "push    hl"); ins(g, "ex      de, hl");
            break;
        }
        ins(g, "pop     de"); ins(g, "ex      (sp), hl"); ins(g, "pop     bc");
        ins(g, "push    de"); ins(g, "push    bc");
        break;
    case P_MROT:                        /* ( a b c -- c a b ) */
        ins(g, "pop     de"); ins(g, "ex      (sp), hl"); ins(g, "push    hl"); ins(g, "ex      de, hl");
        break;
    case P_NIP: ins(g, "pop     de"); break;
    case P_TUCK: ins(g, "pop     de"); ins(g, "push    hl"); ins(g, "push    de"); break;
    case P_QDUP:
        k = newlab(g);
        ins(g, "ld      a, h"); ins(g, "or      l"); ins(g, "jr      z, %s__k%d", g->b.wl, k);
        ins(g, "push    hl");
        klabel(g, k);
        break;
    case P_TWODUP: ins(g, "pop     de"); ins(g, "push    de"); ins(g, "push    hl"); ins(g, "push    de"); break;
    case P_TWODROP: ins(g, "pop     hl"); ins(g, "pop     hl"); break;
    case P_TWOSWAP:
        ins(g, "pop     de"); ins(g, "pop     bc"); ins(g, "ex      (sp), hl"); ins(g, "ex      de, hl");
        ins(g, "ex      (sp), hl"); ins(g, "push    hl"); ins(g, "push    de"); ins(g, "ld      h, b");
        ins(g, "ld      l, c");
        break;
    case P_TWOOVER:                     /* without BC, so a loop index can stay there */
        ins(g, "push    hl"); ins(g, "ld      hl, 4"); ins(g, "add     hl, sp");
        ins(g, "ld      e, (hl)"); ins(g, "inc     hl"); ins(g, "ld      d, (hl)"); ins(g, "inc     hl");
        ins(g, "ld      a, (hl)"); ins(g, "inc     hl"); ins(g, "ld      h, (hl)"); ins(g, "ld      l, a");
        ins(g, "push    hl"); ins(g, "ex      de, hl");
        break;
    case P_PICK:
        ins(g, "add     hl, hl"); ins(g, "add     hl, sp"); ins(g, "ld      a, (hl)");
        ins(g, "inc     hl"); ins(g, "ld      h, (hl)"); ins(g, "ld      l, a");
        break;
    case P_DEPTH:
        ins(g, "push    hl"); ins(g, "ld      hl, 2"); ins(g, "add     hl, sp"); ins(g, "ex      de, hl");
        ins(g, "ld      hl, (rt_sp0)"); ins(g, "or      a"); ins(g, "sbc     hl, de");
        ins(g, "sra     h"); ins(g, "rr      l");
        break;
    case P_CLEAR: ins(g, "ld      sp, (rt_sp0)"); break;
    case P_SPFETCH: ins(g, "push    hl"); ins(g, "ld      hl, 0"); ins(g, "add     hl, sp"); break;
    case P_SPSTORE: ins(g, "ld      sp, hl"); ins(g, "pop     hl"); break;

    /* arithmetic */
    case P_PLUS: ins(g, "pop     de"); ins(g, "add     hl, de"); break;
    case P_MINUS: ins(g, "pop     de"); ins(g, "ex      de, hl"); ins(g, "or      a"); ins(g, "sbc     hl, de"); break;
    case P_STAR:                        /* rt_mul uses BC: kept when it holds a loop index */
        ins(g, "pop     de");
        if (bc_reserved(g)) { ins(g, "push    bc"); ins(g, "call    rt_mul"); ins(g, "pop     bc"); }
        else ins(g, "call    rt_mul");
        break;
    case P_SLASH: case P_MOD: case P_SLMOD:
        ins(g, "ex      de, hl"); ins(g, "pop     bc"); ins(g, "call    rt_sdiv");
        if (p == P_SLMOD) ins(g, "push    hl");
        if (p != P_MOD) { ins(g, "ld      h, b"); ins(g, "ld      l, c"); }
        break;
    case P_STARSLASH: case P_STARSLMOD:
        ins(g, "ld      b, h"); ins(g, "ld      c, l"); ins(g, "pop     de"); ins(g, "pop     hl");
        ins(g, "call    rt_starslash");
        if (p == P_STARSLMOD) ins(g, "push    hl");
        ins(g, "ld      h, b"); ins(g, "ld      l, c");
        break;
    case P_NEGATE: negate_hl(g); break;
    case P_ABS:
        k = newlab(g);
        ins(g, "bit     7, h"); ins(g, "jr      z, %s__k%d", g->b.wl, k);
        negate_hl(g);
        klabel(g, k);
        break;
    case P_MAX: ins(g, "pop     de"); ins(g, "call    rt_max"); break;
    case P_MIN: ins(g, "pop     de"); ins(g, "call    rt_min"); break;
    case P_UMAX: case P_UMIN:
        k = newlab(g);
        ins(g, "pop     de"); ins(g, "or      a"); ins(g, "sbc     hl, de"); ins(g, "add     hl, de");
        ins(g, "jr      %s, %s__k%d", p == P_UMAX ? "nc" : "c", g->b.wl, k);
        ins(g, "ex      de, hl");
        klabel(g, k);
        break;
    case P_INC: case P_CHARPLUS: ins(g, "inc     hl"); break;
    case P_DEC: ins(g, "dec     hl"); break;
    case P_INC2: case P_CELLPLUS: ins(g, "inc     hl"); ins(g, "inc     hl"); break;
    case P_DEC2: ins(g, "dec     hl"); ins(g, "dec     hl"); break;
    case P_TWOSTAR: case P_CELLS: ins(g, "add     hl, hl"); break;
    case P_TWOSLASH: ins(g, "sra     h"); ins(g, "rr      l"); break;
    case P_CHARS: case P_ALIGNED: break;
    case P_LSHIFT: ins(g, "ex      de, hl"); ins(g, "pop     hl"); ins(g, "call    rt_lshift"); break;
    case P_RSHIFT: ins(g, "ex      de, hl"); ins(g, "pop     hl"); ins(g, "call    rt_rshift"); break;
    case P_MSTAR: case P_UMSTAR:
        ins(g, "pop     de"); ins(g, "call    %s", p == P_MSTAR ? "rt_mstar" : "rt_umstar");
        ins(g, "push    hl"); ins(g, "ex      de, hl");
        break;
    case P_UMSLMOD: case P_SMREM: case P_FMMOD:
        ins(g, "ex      de, hl"); ins(g, "pop     hl"); ins(g, "pop     bc");
        ins(g, "call    %s", p == P_UMSLMOD ? "rt_umdiv" : p == P_SMREM ? "rt_smrem" : "rt_fmmod");
        ins(g, "push    hl"); ins(g, "ld      h, b"); ins(g, "ld      l, c");
        break;
    case P_MPLUS:
        ins(g, "pop     de"); ins(g, "pop     bc"); ins(g, "ld      a, h"); ins(g, "rla");
        ins(g, "sbc     a, a"); ins(g, "add     hl, bc"); ins(g, "push    hl"); ins(g, "ex      de, hl");
        ins(g, "ld      e, a"); ins(g, "ld      d, a"); ins(g, "adc     hl, de");
        break;
    case P_STOD:
        ins(g, "push    hl"); ins(g, "ld      a, h"); ins(g, "rla"); ins(g, "sbc     a, a");
        ins(g, "ld      h, a"); ins(g, "ld      l, a");
        break;
    case P_DPLUS:
        ins(g, "pop     de"); ins(g, "pop     bc"); ins(g, "ex      (sp), hl"); ins(g, "add     hl, de");
        ins(g, "ex      (sp), hl"); ins(g, "adc     hl, bc");
        break;
    case P_DMINUS:
        ins(g, "pop     de"); ins(g, "pop     bc"); ins(g, "ex      (sp), hl"); ins(g, "or      a");
        ins(g, "sbc     hl, de"); ins(g, "ex      (sp), hl"); ins(g, "ex      de, hl"); ins(g, "ld      h, b");
        ins(g, "ld      l, c"); ins(g, "sbc     hl, de");
        break;
    case P_DNEGATE: dnegate(g); break;
    case P_DABS:
        k = newlab(g);
        ins(g, "bit     7, h"); ins(g, "jr      z, %s__k%d", g->b.wl, k);
        dnegate(g);
        klabel(g, k);
        break;
    case P_DTOS: ins(g, "pop     de"); ins(g, "call    rt_dtos"); break;

    /* floating point: BCDE = TOS float (HL high, (SP) low), BCDE' = the float under it; the
     * routines of the float runtime (fmath_*.asm, rt_m_*) return BCDE; only F>D can fail (CF) */
    case P_FPLUS: case P_FMINUS: case P_FSTAR: case P_FSLASH:
        if (g->b.p->opt_size) {           /* 3 bytes instead of 16 to 20: a shared stub (fop2.asm) */
            ins(g, "call    %s", p == P_FPLUS ? "rt_fplus" : p == P_FMINUS ? "rt_fminus" : p == P_FSTAR ? "rt_fstar" :
                "rt_fslash");
            break;
        }
        ins(g, "pop     de"); ins(g, "ld      b, h"); ins(g, "ld      c, l");
        ins(g, "exx"); ins(g, "pop     bc"); ins(g, "pop     de"); ins(g, "exx");
        ins(g, "call    %s", p == P_FPLUS ? "rt_m_fadd" : p == P_FMINUS ? "rt_m_fsuby" : p == P_FSTAR ? "rt_m_fmul" :
            "rt_m_fdivy");
        ins(g, "push    de"); ins(g, "ld      h, b"); ins(g, "ld      l, c");
        break;
    case P_FTRUNC: case P_FLOOR: case P_FROUND: case P_DTOF: case P_FTOD:
        if (g->b.p->opt_size) {
            ins(g, "call    %s", p == P_FTRUNC ? "rt_ftrunc" : p == P_FLOOR ? "rt_floor" : p == P_FROUND ? "rt_fround" :
                p == P_DTOF ? "rt_dtof" : "rt_ftod");
            break;
        }
        ins(g, "pop     de"); ins(g, "ld      b, h"); ins(g, "ld      c, l");
        ins(g, "call    %s", p == P_FTRUNC ? "rt_m_ftrunc" : p == P_FLOOR ? "rt_m_ffloor" : p == P_FROUND ?
            "rt_m_fround" : p == P_DTOF ? "rt_m_itof" : "rt_m_ftoi");
        if (p == P_FTOD) ins(g, "jp      c, rt_fdrange");
        ins(g, "push    de"); ins(g, "ld      h, b"); ins(g, "ld      l, c");
        break;
    case P_FSCALE: ins(g, "call    rt_fscale"); break;    /* fscale.asm: the float in place */
    /* f64's limbs (f64limb.asm): the arguments under the return address */
    case P_NADD: ins(g, "call    rt_nadd"); break;
    case P_NSUB: ins(g, "call    rt_nsub"); break;
    case P_NMULS: ins(g, "call    rt_nmuls"); break;
    case P_NMULADD: ins(g, "call    rt_nmuladd"); break;
    case P_NMULSUB: ins(g, "call    rt_nmulsub"); break;
    case P_NSHL: ins(g, "call    rt_nshl"); break;
    case P_NSHR: ins(g, "call    rt_nshr"); break;
    case P_NCMP: ins(g, "call    rt_ncmp"); break;
    case P_NDIVS: ins(g, "call    rt_ndivs"); break;
    case P_CLZ: ins(g, "call    rt_clz"); break;
    /* f32's comparison (fcmp.asm): BCDE = r2, BCDE' = r1 -> HL = -1, 0, 1 or 2 */
    case P_FCMP:
        ins(g, "pop     de"); ins(g, "ld      b, h"); ins(g, "ld      c, l");
        ins(g, "exx"); ins(g, "pop     bc"); ins(g, "pop     de"); ins(g, "exx");
        ins(g, "call    rt_fcmp");
        break;
    case P_FSCMP: ins(g, "call    rt_fscmp"); break;
    /* f32-stack's arithmetic in place (fstack.asm): HL = the float stack pointer's cell */
    case P_FSPLUS: case P_FSMINUS: case P_FSSTAR: case P_FSSLASH: case P_FSTRUNC: case P_FSFLOOR: case P_FSROUND:
        ins(g, "call    %s", p == P_FSPLUS ? "rt_fsplus" : p == P_FSMINUS ? "rt_fsminus" : p == P_FSSTAR ? "rt_fsstar" :
            p == P_FSSLASH ? "rt_fsslash" : p == P_FSTRUNC ? "rt_fstrunc" : p == P_FSFLOOR ? "rt_fsfloor" : "rt_fsround");
        ins(g, "pop     hl");
        break;
    case P_FNEGATE: ins(g, "ld      a, h"); ins(g, "xor     80h"); ins(g, "ld      h, a"); break;
    case P_FABS: ins(g, "res     7, h"); break;
    case P_D2STAR:
        ins(g, "pop     de"); ins(g, "ex      de, hl"); ins(g, "add     hl, hl"); ins(g, "ex      de, hl");
        ins(g, "adc     hl, hl"); ins(g, "push    de");
        break;
    case P_D2SLASH:
        ins(g, "sra     h"); ins(g, "rr      l"); ins(g, "pop     de"); ins(g, "rr      d");
        ins(g, "rr      e"); ins(g, "push    de");
        break;

    /* logic and comparison */
    case P_AND: logic(g, "and"); break;
    case P_OR: logic(g, "or"); break;
    case P_XOR: logic(g, "xor"); break;
    case P_INVERT:
        ins(g, "ld      a, l"); ins(g, "cpl"); ins(g, "ld      l, a");
        ins(g, "ld      a, h"); ins(g, "cpl"); ins(g, "ld      h, a");
        break;
    case P_EQ: case P_NE:
        ins(g, "pop     de"); ins(g, "or      a"); ins(g, "sbc     hl, de");
        flag_from_z(g, p == P_EQ);
        break;
    case P_LT: case P_GT:
        ins(g, "pop     de");
        flip_signs_hl_de(g);
        if (p == P_LT) ins(g, "ex      de, hl");
        ins(g, "or      a"); ins(g, "sbc     hl, de"); ins(g, "sbc     hl, hl");
        break;
    case P_ULT: case P_UGT:
        ins(g, "pop     de");
        if (p == P_ULT) ins(g, "ex      de, hl");
        ins(g, "or      a"); ins(g, "sbc     hl, de"); ins(g, "sbc     hl, hl");
        break;
    case P_ZEQ: ins(g, "ld      a, h"); ins(g, "or      l"); ins(g, "sub     1"); ins(g, "sbc     hl, hl"); break;
    case P_ZLT: ins(g, "add     hl, hl"); ins(g, "sbc     hl, hl"); break;
    case P_ZNE: ins(g, "ld      a, h"); ins(g, "or      l"); ins(g, "add     a, 0FFh"); ins(g, "sbc     hl, hl"); break;
    case P_ZGT:
        k = newlab(g);
        ins(g, "ld      a, h"); ins(g, "or      l"); ins(g, "jr      z, %s__k%d", g->b.wl, k);
        ins(g, "add     hl, hl"); ins(g, "ccf"); ins(g, "sbc     hl, hl");
        klabel(g, k);
        break;
    case P_WITHIN:                      /* (n-lo) U< (hi-lo), without BC */
        ins(g, "pop     de"); ins(g, "or      a"); ins(g, "sbc     hl, de");      /* hi-lo; DE = lo */
        ins(g, "ex      (sp), hl"); ins(g, "or      a"); ins(g, "sbc     hl, de");  /* n-lo */
        ins(g, "pop     de"); ins(g, "or      a"); ins(g, "sbc     hl, de");
        ins(g, "sbc     hl, hl");
        break;
    case P_DZEQ:
        ins(g, "pop     de"); ins(g, "ld      a, h"); ins(g, "or      l"); ins(g, "or      d");
        ins(g, "or      e"); ins(g, "sub     1"); ins(g, "sbc     hl, hl");
        break;
    case P_DZLT: ins(g, "pop     de"); ins(g, "add     hl, hl"); ins(g, "sbc     hl, hl"); break;
    case P_DEQ:
        ins(g, "pop     de"); ins(g, "pop     bc"); ins(g, "or      a"); ins(g, "sbc     hl, bc");
        ins(g, "pop     bc");
        k = newlab(g);
        ins(g, "jr      nz, %s__k%d", g->b.wl, k);
        ins(g, "ld      h, b"); ins(g, "ld      l, c"); ins(g, "sbc     hl, de");
        klabel(g, k);
        flag_from_z(g, 1);
        break;
    case P_DLT: case P_DULT:
        /* d1 d2: HL = hi2, then lo2, hi1, lo1 */
        ins(g, "pop     de"); ins(g, "pop     bc");
        if (p == P_DLT) {
            ins(g, "ld      a, h"); ins(g, "xor     80h"); ins(g, "ld      h, a");
            ins(g, "ld      a, b"); ins(g, "xor     80h"); ins(g, "ld      b, a");
        }
        ins(g, "ex      (sp), hl"); ins(g, "or      a"); ins(g, "sbc     hl, de"); ins(g, "pop     hl");
        ins(g, "ex      de, hl"); ins(g, "ld      h, b"); ins(g, "ld      l, c"); ins(g, "sbc     hl, de");
        ins(g, "sbc     hl, hl");
        break;

    /* memory */
    case P_FETCH: ins(g, "ld      a, (hl)"); ins(g, "inc     hl"); ins(g, "ld      h, (hl)"); ins(g, "ld      l, a"); break;
    case P_STORE:
        ins(g, "pop     de"); ins(g, "ld      (hl), e"); ins(g, "inc     hl"); ins(g, "ld      (hl), d");
        ins(g, "pop     hl");
        break;
    case P_CFETCH: ins(g, "ld      l, (hl)"); ins(g, "ld      h, 0"); break;
    case P_CSTORE: ins(g, "pop     de"); ins(g, "ld      (hl), e"); ins(g, "pop     hl"); break;
    case P_TWOFETCH:
        ins(g, "ld      e, (hl)"); ins(g, "inc     hl"); ins(g, "ld      d, (hl)"); ins(g, "inc     hl");
        ins(g, "ld      a, (hl)"); ins(g, "inc     hl"); ins(g, "ld      h, (hl)"); ins(g, "ld      l, a");
        ins(g, "push    hl"); ins(g, "ex      de, hl");
        break;
    case P_TWOSTORE:
        ins(g, "pop     de"); ins(g, "ld      (hl), e"); ins(g, "inc     hl"); ins(g, "ld      (hl), d");
        ins(g, "inc     hl"); ins(g, "pop     de"); ins(g, "ld      (hl), e"); ins(g, "inc     hl");
        ins(g, "ld      (hl), d"); ins(g, "pop     hl");
        break;
    case P_PSTORE:
        ins(g, "pop     de"); ins(g, "ld      a, (hl)"); ins(g, "add     a, e"); ins(g, "ld      (hl), a");
        ins(g, "inc     hl"); ins(g, "ld      a, (hl)"); ins(g, "adc     a, d"); ins(g, "ld      (hl), a");
        ins(g, "pop     hl");
        break;
    case P_ON: case P_OFF:
        ins(g, "ld      a, %s", p == P_ON ? "0FFh" : "0");
        ins(g, "ld      (hl), a"); ins(g, "inc     hl"); ins(g, "ld      (hl), a"); ins(g, "pop     hl");
        break;
    case P_COUNT:
        ins(g, "ld      a, (hl)"); ins(g, "inc     hl"); ins(g, "push    hl"); ins(g, "ld      l, a");
        ins(g, "ld      h, 0");
        break;
    case P_CMOVE: case P_CMOVEUP: case P_MOVE:
        ins(g, "ld      b, h"); ins(g, "ld      c, l"); ins(g, "pop     de"); ins(g, "pop     hl");
        ins(g, "call    %s", p == P_CMOVE ? "rt_cmove" : p == P_CMOVEUP ? "rt_cmoveup" : "rt_move");
        ins(g, "pop     hl");
        break;
    case P_FILL:
        ins(g, "ld      a, l"); ins(g, "pop     bc"); ins(g, "pop     hl"); ins(g, "call    rt_fill");
        ins(g, "pop     hl");
        break;

    /* screen */
    case P_EMIT: ins(g, "ld      a, l"); ins(g, "call    rt_emit"); ins(g, "pop     hl"); break;
    case P_TYPE:
        ins(g, "ld      b, h"); ins(g, "ld      c, l"); ins(g, "pop     de"); ins(g, "call    rt_type");
        ins(g, "pop     hl");
        break;
    case P_CR: ins(g, "ld      a, 0Ah"); ins(g, "call    rt_emit"); break;
    case P_SPACE: ins(g, "ld      a, ' '"); ins(g, "call    rt_emit"); break;
    case P_PAGE: ins(g, "ld      a, 0Ch"); ins(g, "call    rt_emit"); break;
    case P_ATXY: case P_XSTORE: case P_YSTORE: case P_XFETCH: case P_YFETCH:
        /* machine words: the analyser has checked that the target has rt_xy (MACHINE_LIST) */
        if (p == P_ATXY) {
            ins(g, "ld      a, l"); ins(g, "pop     de"); ins(g, "ld      d, a"); ins(g, "ld      (rt_xy), de");
            ins(g, "pop     hl");
        } else if (p == P_XSTORE || p == P_YSTORE) {
            ins(g, "ld      a, l"); ins(g, p == P_XSTORE ? "ld      (rt_xy), a" : "ld      (rt_xy+1), a");
            ins(g, "pop     hl");
        } else {
            ins(g, "push    hl"); ins(g, "ld      hl, (rt_xy)");
            if (p == P_YFETCH) ins(g, "ld      l, h");
            ins(g, "ld      h, 0");
        }
        break;

    /* ports */
    case P_OUT: ins(g, "ld      c, l"); ins(g, "pop     de"); ins(g, "out     (c), e"); ins(g, "pop     hl"); break;
    case P_INP: ins(g, "ld      c, l"); ins(g, "in      l, (c)"); ins(g, "ld      h, 0"); break;

    /* system */
    case P_EXECUTE: ins(g, "ex      de, hl"); ins(g, "pop     hl"); ins(g, "call    rt_exec_de"); break;
    case P_CATCH: ins(g, "ex      de, hl"); ins(g, "pop     hl"); ins(g, "call    rt_catch"); break;
    case P_THROW: ins(g, "ld      a, h"); ins(g, "or      l"); ins(g, "jp      nz, rt_throw"); ins(g, "pop     hl"); break;
    case P_BYE: ins(g, "jp      rt_exit"); break;
    case P_BASE: ins(g, "push    hl"); ins(g, "ld      hl, rt_base"); break;
    case P_PAD: ins(g, "push    hl"); ins(g, "ld      hl, %04Xh", g->b.p->plat->pad); break;
    case P_CATCHING: ins(g, "push    hl"); ins(g, g->catching ? "ld      hl, (rt_handler)" : "ld      hl, 0"); break;
    case P_TIB: ins(g, "push    hl"); ins(g, "ld      hl, %04Xh", g->b.p->plat->tib); break;
    case P_UNDEF: ins(g, "jp      rt_undef"); break;

    default:
        if (prim_mcall(p)) {                /* a machine word: the convention of MACHINE_LIST (prims.h) */
            int in = prim_info[p].in, out = prim_info[p].out;
            if (in == 0) ins(g, "push    hl");
            if (in >= 2) ins(g, "pop     de");
            if (in >= 3) ins(g, "pop     bc");
            ins(g, "call    %s", prim_needs(p));
            if (out == 0) ins(g, "pop     hl");
            if (out == 2) ins(g, "push    de");
        } else
            diag_error(loc, "%s is not implemented in the Z80 back end yet", prim_info[p].name);
        break;
    }
}
