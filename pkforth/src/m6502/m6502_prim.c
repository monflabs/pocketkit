/* m6502_prim.c - 6502 code generation: the generic code of each primitive (gen_prim), for the
 * canonical stack: the TOS in zr0, the rest at rt_dlo,X and rt_dhi,X. The engine (src/gen/
 * vgen.c) makes the stack canonical first, when m6502_opt.c has no specialised code for the
 * primitive. */
#include "m6502.h"

/* push and pop are written as %push 0 and %pop 0, for the peephole pass, then expanded */
void push_tos(S *m) { ins(m, "%%push 0"); }
void pop_tos(S *m) { ins(m, "%%pop 0"); }
void call(S *m, const char *rt) { ins(m, "jsr     %s", rt); }
int newk(S *m) { return gen_newlab(&m->b); }
void klabel(S *m, int k) { gen_klabel(&m->b, k); }
void bk(S *m, const char *cc, int k)
{
    if (cc) ins(m, "b%s     %s__k%d", cc, m->b.wl, k);
    else ins(m, "jmp     %s__k%d", m->b.wl, k);
}

/* the address of the byte at off of a word's static cells */
const char *cell_at(S *m, int off)
{
    static char b[4][GEN_MAX_LABEL + 32];
    static int k;
    k = (k + 1) & 3;
    if (off) snprintf(b[k], sizeof b[k], "%s__f+%d", m->b.wl, off);
    else snprintf(b[k], sizeof b[k], "%s__f", m->b.wl);
    return b[k];
}

int slot_off(int k) { return 2 * k; }
int idx_off(S *m, int k) { return 2 * (m->d->nslots + 2 * k); }

/* ---------------------------------------------------------------- primitives */

/* the primitives that are runtime routines */
static const struct { Prim p; const char *rt; } RT[] = {
    { P_ROT, "rt_rot" }, { P_MROT, "rt_mrot" }, { P_TUCK, "rt_tuck" }, { P_TWODUP, "rt_2dup" },
    { P_TWOSWAP, "rt_2swap" }, { P_TWOOVER, "rt_2over" }, { P_PICK, "rt_pick" }, { P_DEPTH, "rt_depth" },
    { P_STAR, "rt_mul" }, { P_SLASH, "rt_slash" }, { P_MOD, "rt_mod" }, { P_SLMOD, "rt_slmod" },
    { P_STARSLASH, "rt_starslash" }, { P_STARSLMOD, "rt_starslmod" }, { P_ABS, "rt_abs" },
    { P_MAX, "rt_max" }, { P_MIN, "rt_min" }, { P_UMAX, "rt_umax" }, { P_UMIN, "rt_umin" },
    { P_LSHIFT, "rt_lshift" }, { P_RSHIFT, "rt_rshift" }, { P_MSTAR, "rt_mstar" }, { P_UMSTAR, "rt_umstar" },
    { P_UMSLMOD, "rt_umslmod" }, { P_SMREM, "rt_smrem" }, { P_FMMOD, "rt_fmmod" }, { P_MPLUS, "rt_mplus" },
    { P_STOD, "rt_stod" }, { P_DPLUS, "rt_dplus" }, { P_DMINUS, "rt_dminus" }, { P_DNEGATE, "rt_dnegate" },
    { P_DABS, "rt_dabs" }, { P_DTOS, "rt_dtos" }, { P_D2STAR, "rt_d2star" }, { P_D2SLASH, "rt_d2slash" },
    { P_FPLUS, "rt_fplus" }, { P_FMINUS, "rt_fminus" }, { P_FSTAR, "rt_fstar" }, { P_FSLASH, "rt_fslash" },
    { P_FTRUNC, "rt_ftrunc" }, { P_FLOOR, "rt_floor" }, { P_FROUND, "rt_fround" }, { P_DTOF, "rt_dtof" },
    { P_FTOD, "rt_ftod" }, { P_FSCALE, "rt_fscale" }, { P_FCMP, "rt_fcmpd" }, { P_FSCMP, "rt_fscmp" },
    /* f64's limbs (f64limb.asm) */
    { P_NADD, "rt_nadd" }, { P_NSUB, "rt_nsub" }, { P_NMULS, "rt_nmuls" }, { P_NMULADD, "rt_nmuladd" }, { P_NMULSUB, "rt_nmulsub" },
    { P_NSHL, "rt_nshl" }, { P_NSHR, "rt_nshr" }, { P_NCMP, "rt_ncmp" }, { P_NDIVS, "rt_ndivs" }, { P_CLZ, "rt_clz" },
    { P_EQ, "rt_eq" }, { P_NE, "rt_ne" }, { P_LT, "rt_lt" }, { P_GT, "rt_gt" }, { P_ULT, "rt_ult" },
    { P_UGT, "rt_ugt" }, { P_ZEQ, "rt_zeq" }, { P_ZNE, "rt_zne" }, { P_ZLT, "rt_zlt" }, { P_ZGT, "rt_zgt" },
    { P_WITHIN, "rt_within" }, { P_DZEQ, "rt_dzeq" }, { P_DZLT, "rt_dzlt" }, { P_DEQ, "rt_deq" },
    { P_DLT, "rt_dlt" }, { P_DULT, "rt_dult" }, { P_TWOFETCH, "rt_2fetch" }, { P_TWOSTORE, "rt_2store" },
    { P_PSTORE, "rt_pstore" }, { P_ON, "rt_on" }, { P_OFF, "rt_off" }, { P_COUNT, "rt_count" },
    { P_CMOVE, "rt_cmove" }, { P_CMOVEUP, "rt_cmoveup" }, { P_MOVE, "rt_move" }, { P_FILL, "rt_fill" },
    { P_TYPE, "rt_type" }, { P_FETCH, "rt_fetch" }, { P_STORE, "rt_store" }, { P_CSTORE, "rt_cstore" },
};

/* zr0 = second op zr0, byte by byte (ADC with CLC, SBC with SEC, AND, ORA, EOR), the second
 * dropped */
static void binary(S *m, const char *op, const char *pre)
{
    if (pre) ins(m, "%s", pre);
    ins(m, "lda     rt_dlo,x"); ins(m, "%s     zr0", op); ins(m, "sta     zr0");
    ins(m, "lda     rt_dhi,x"); ins(m, "%s     zr0+1", op); ins(m, "sta     zr0+1");
    ins(m, "inx");
}

/* zr0 = a constant or a label's address */
static void ld_tos(S *m, const char *e)
{
    ins(m, "lda     #(%s) & $FF", e); ins(m, "sta     zr0");
    ins(m, "lda     #(%s) >> 8", e); ins(m, "sta     zr0+1");
}

void gen_prim(S *m, Prim p, Loc loc)
{
    int k, k2;
    size_t i;
    for (i = 0; i < sizeof RT / sizeof RT[0]; i++)
        if (RT[i].p == p) { call(m, RT[i].rt); return; }
    switch (p) {
    /* stack */
    case P_DUP: push_tos(m); break;
    case P_DROP: pop_tos(m); break;
    case P_NIP: ins(m, "inx"); break;
    case P_TWODROP: ins(m, "inx"); pop_tos(m); break;
    case P_SWAP:
        ins(m, "ldy     rt_dlo,x"); ins(m, "lda     zr0"); ins(m, "sta     rt_dlo,x"); ins(m, "sty     zr0");
        ins(m, "ldy     rt_dhi,x"); ins(m, "lda     zr0+1"); ins(m, "sta     rt_dhi,x"); ins(m, "sty     zr0+1");
        break;
    case P_OVER:                                /* the TOS pushed, then the item under it copied */
        push_tos(m);
        ins(m, "lda     rt_dlo+1,x"); ins(m, "sta     zr0"); ins(m, "lda     rt_dhi+1,x"); ins(m, "sta     zr0+1");
        break;
    case P_QDUP:
        k = newk(m);
        ins(m, "lda     zr0"); ins(m, "ora     zr0+1"); bk(m, "eq", k);
        push_tos(m);
        klabel(m, k);
        break;
    case P_CLEAR: ins(m, "ldx     rt_sp0"); break;
    case P_SPFETCH:                             /* the address of the second item's low byte */
        push_tos(m);
        ins(m, "stx     zr0"); ins(m, "lda     #rt_dlo >> 8"); ins(m, "sta     zr0+1");
        break;
    case P_SPSTORE: ins(m, "ldx     zr0"); pop_tos(m); break;

    /* arithmetic */
    case P_PLUS: binary(m, "adc", "clc"); break;
    case P_MINUS:                               /* second - TOS */
        ins(m, "sec");
        ins(m, "lda     rt_dlo,x"); ins(m, "sbc     zr0"); ins(m, "sta     zr0");
        ins(m, "lda     rt_dhi,x"); ins(m, "sbc     zr0+1"); ins(m, "sta     zr0+1");
        ins(m, "inx");
        break;
    case P_NEGATE:
        ins(m, "sec"); ins(m, "lda     #0"); ins(m, "sbc     zr0"); ins(m, "sta     zr0");
        ins(m, "lda     #0"); ins(m, "sbc     zr0+1"); ins(m, "sta     zr0+1");
        break;
    case P_INVERT:
        ins(m, "lda     zr0"); ins(m, "eor     #$FF"); ins(m, "sta     zr0");
        ins(m, "lda     zr0+1"); ins(m, "eor     #$FF"); ins(m, "sta     zr0+1");
        break;
    case P_INC: case P_CHARPLUS:
        k = newk(m); ins(m, "inc     zr0"); bk(m, "ne", k); ins(m, "inc     zr0+1"); klabel(m, k);
        break;
    case P_DEC:
        k = newk(m); ins(m, "lda     zr0"); bk(m, "ne", k); ins(m, "dec     zr0+1"); klabel(m, k); ins(m, "dec     zr0");
        break;
    case P_INC2: case P_CELLPLUS: case P_DEC2: {
        int up = p != P_DEC2;
        ins(m, up ? "clc" : "sec"); ins(m, "lda     zr0"); ins(m, "%s     #2", up ? "adc" : "sbc"); ins(m, "sta     zr0");
        k = newk(m); bk(m, up ? "cc" : "cs", k); ins(m, "%s     zr0+1", up ? "inc" : "dec"); klabel(m, k);
        break;
    }
    case P_CELLS: case P_TWOSTAR: ins(m, "asl     zr0"); ins(m, "rol     zr0+1"); break;
    case P_TWOSLASH: ins(m, "lda     zr0+1"); ins(m, "cmp     #$80"); ins(m, "ror     zr0+1"); ins(m, "ror     zr0"); break;
    case P_CHARS: case P_ALIGNED: break;        /* cells need no alignment */

    /* logic */
    case P_AND: binary(m, "and", NULL); break;
    case P_OR: binary(m, "ora", NULL); break;
    case P_XOR: binary(m, "eor", NULL); break;

    /* memory */
    case P_CFETCH: ins(m, "ldy     #0"); ins(m, "lda     (zr0),y"); ins(m, "sta     zr0"); ins(m, "sty     zr0+1"); break;

    /* floats: the sign bit of the high cell, the TOS */
    case P_FNEGATE: ins(m, "lda     zr0+1"); ins(m, "eor     #$80"); ins(m, "sta     zr0+1"); break;
    case P_FABS: ins(m, "lda     zr0+1"); ins(m, "and     #$7F"); ins(m, "sta     zr0+1"); break;
    /* f32-stack's arithmetic in place (fstack.asm): zr0 = the float stack pointer's cell */
    case P_FSPLUS: case P_FSMINUS: case P_FSSTAR: case P_FSSLASH: case P_FSTRUNC: case P_FSFLOOR: case P_FSROUND:
        call(m, p == P_FSPLUS ? "rt_fsplus" : p == P_FSMINUS ? "rt_fsminus" : p == P_FSSTAR ? "rt_fsstar" :
            p == P_FSSLASH ? "rt_fsslash" : p == P_FSTRUNC ? "rt_fstrunc" : p == P_FSFLOOR ? "rt_fsfloor" : "rt_fsround");
        pop_tos(m);
        break;

    /* screen */
    case P_EMIT: ins(m, "lda     zr0"); call(m, "rt_emit"); pop_tos(m); break;
    case P_CR: ins(m, "lda     #10"); call(m, "rt_emit"); break;
    case P_SPACE: ins(m, "lda     #32"); call(m, "rt_emit"); break;
    case P_PAGE: ins(m, "lda     #12"); call(m, "rt_emit"); break;

    /* system */
    case P_EXECUTE:                             /* zw = the xt, then JMP (zw) from rt_execute */
        ins(m, "lda     zr0"); ins(m, "sta     zw"); ins(m, "lda     zr0+1"); ins(m, "sta     zw+1");
        pop_tos(m);
        call(m, "rt_execute");
        break;
    case P_CATCH: call(m, "rt_catch"); break;
    case P_THROW:
        k = newk(m); k2 = newk(m);
        ins(m, "lda     zr0"); ins(m, "ora     zr0+1"); bk(m, "eq", k2);
        ins(m, "jmp     rt_throw");
        klabel(m, k2); pop_tos(m);
        (void)k;
        break;
    case P_BYE: ins(m, "jmp     rt_exit"); break;
    case P_BASE: push_tos(m); ld_tos(m, "rt_base"); break;
    case P_PAD: case P_TIB: {
        int a = p == P_PAD ? m->b.p->plat->pad : m->b.p->plat->tib;
        char e[16];
        push_tos(m);
        if (a) { snprintf(e, sizeof e, "%d", a); ld_tos(m, e); }
        else ld_tos(m, p == P_PAD ? "rt_pad" : "rt_tib");
        break;
    }
    case P_CATCHING:
        push_tos(m);
        ins(m, "lda     rt_handler"); ins(m, "sta     zr0"); ins(m, "lda     #0"); ins(m, "sta     zr0+1");
        break;
    case P_UNDEF: ins(m, "jmp     rt_undef"); break;

    case P_OUT: case P_INP:
        diag_error(loc, "%s: pkforth's 6502 machines have no I/O ports (use C@ and C! at the device's address)", prim_info[p].name);
        break;
    default:
        if (prim_mcall(p) && prim_info[p].in == 0) {    /* a machine word: its result is the new TOS */
            if (prim_info[p].out) push_tos(m);
            call(m, prim_needs(p));
            break;
        }
        diag_error(loc, "%s is not implemented in the 6502 back end yet", prim_info[p].name);
        break;
    }
}
