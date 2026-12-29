/* lh5801_prim.c - LH5801 code generation: the generic code of each primitive (gen_prim), for
 * the canonical stack: the TOS in Y, the rest at U, X free. The engine (src/gen/vgen.c) makes
 * the stack canonical first, when lh5801_opt.c has no specialised code for the primitive. */
#include "lh5801.h"

/* push and pop are written as %push and %pop, for the peephole pass, then expanded */
void push_tos(L *m) { ins(m, "%%push"); }
void pop_tos(L *m) { ins(m, "%%pop"); }
void call(L *m, const char *rt) { ins(m, "SJP     %s", rt); }
int newk(L *m) { return gen_newlab(&m->b); }
void klabel(L *m, int k) { gen_klabel(&m->b, k); }

/* X = the address of the frame byte at offset off */
const char *cell_at(L *m, int off)
{
    static char b[2][GEN_MAX_LABEL + 32];
    static int k;
    k ^= 1;
    if (off) snprintf(b[k], sizeof b[k], "%s__f+%d", m->b.wl, off);
    else snprintf(b[k], sizeof b[k], "%s__f", m->b.wl);
    return b[k];
}

void frame_x(L *m, int off)
{
    if (m->stat) {
        const char *a = cell_at(m, off);
        ins(m, "LDI     XH,(%s) >> 8", a); ins(m, "LDI     XL,(%s) & $FF", a);
        return;
    }
    ins(m, "LDX     S"); ins(m, "LDI     A,%d", 1 + off); ins(m, "ADR     X");
}
int slot_off(int k) { return 2 * k; }
int idx_off(L *m, int k) { return 2 * (m->d->nslots + 2 * k); }

/* R (X, Y or U) = the address e: TASM evaluates from left to right, without precedence, so
 * an expression other than a name is bracketed */
void addr_halves(L *m, const char *r, const char *e)
{
    int simple = 1;
    const char *c;
    for (c = e; *c; c++) if (!isalnum((unsigned char)*c) && *c != '_') simple = 0;
    if (simple) { ins(m, "LDI     %sH,%s >> 8", r, e); ins(m, "LDI     %sL,%s & $FF", r, e); }
    else { ins(m, "LDI     %sH,(%s) >> 8", r, e); ins(m, "LDI     %sL,(%s) & $FF", r, e); }
}

/* Y = the cell at X */
void y_from_x(L *m) { ins(m, "LIN     X"); ins(m, "STA     YH"); ins(m, "LDA     (X)"); ins(m, "STA     YL"); }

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
    { P_TYPE, "rt_type" },
};

/* Y = A2 op A1 on the low and high bytes: the bitwise operations with the second item */
static void bitwise(L *m, const char *op)
{
    ins(m, "DEC     U"); ins(m, "LDA     YL"); ins(m, "%s     (U)", op); ins(m, "STA     YL");
    ins(m, "DEC     U"); ins(m, "LDA     YH"); ins(m, "%s     (U)", op); ins(m, "STA     YH");
}

void gen_prim(L *m, Prim p, Loc loc)
{
    int k, k2;
    size_t i;
    for (i = 0; i < sizeof RT / sizeof RT[0]; i++)
        if (RT[i].p == p) { call(m, RT[i].rt); return; }
    switch (p) {
    /* stack */
    case P_DUP: push_tos(m); break;
    case P_DROP: pop_tos(m); break;
    case P_NIP: ins(m, "DEC     U"); ins(m, "DEC     U"); break;
    case P_TWODROP: ins(m, "DEC     U"); ins(m, "DEC     U"); pop_tos(m); break;
    case P_SWAP:
        ins(m, "LDX     U"); ins(m, "DEC     X");
        ins(m, "LDA     (X)"); ins(m, "PSH     A"); ins(m, "LDA     YL"); ins(m, "STA     (X)"); ins(m, "POP     A"); ins(m, "STA     YL");
        ins(m, "DEC     X");
        ins(m, "LDA     (X)"); ins(m, "PSH     A"); ins(m, "LDA     YH"); ins(m, "STA     (X)"); ins(m, "POP     A"); ins(m, "STA     YH");
        break;
    case P_OVER: ins(m, "LDX     U"); ins(m, "DEC     X"); ins(m, "DEC     X"); push_tos(m); y_from_x(m); break;
    case P_QDUP:
        k = newk(m); k2 = newk(m);
        ins(m, "LDA     YL"); ins(m, "BZR     %s__k%d", m->b.wl, k); ins(m, "LDA     YH"); ins(m, "BZS     %s__k%d", m->b.wl, k2);
        klabel(m, k); push_tos(m); klabel(m, k2);
        break;
    case P_CLEAR: ins(m, "LDA     (rt_sp0)"); ins(m, "STA     UH"); ins(m, "LDA     (rt_sp0+1)"); ins(m, "STA     UL"); break;
    case P_SPFETCH: push_tos(m); ins(m, "LDX     U"); ins(m, "STX     Y"); break;
    case P_SPSTORE: ins(m, "LDX     Y"); ins(m, "STX     U"); pop_tos(m); break;

    /* arithmetic */
    case P_PLUS:
        ins(m, "DEC     U"); ins(m, "LDE     U"); ins(m, "REC"); ins(m, "ADC     YL"); ins(m, "STA     YL");
        ins(m, "LDA     (U)"); ins(m, "ADC     YH"); ins(m, "STA     YH");
        break;
    case P_MINUS:
        ins(m, "DEC     U"); ins(m, "LDE     U"); ins(m, "SEC"); ins(m, "SBC     YL"); ins(m, "STA     YL");
        ins(m, "LDA     (U)"); ins(m, "SBC     YH"); ins(m, "STA     YH");
        break;
    case P_NEGATE:
        ins(m, "LDI     A,0"); ins(m, "SEC"); ins(m, "SBC     YL"); ins(m, "STA     YL");
        ins(m, "LDI     A,0"); ins(m, "SBC     YH"); ins(m, "STA     YH");
        break;
    case P_INVERT:
        ins(m, "LDA     YL"); ins(m, "EAI     0FFh"); ins(m, "STA     YL"); ins(m, "LDA     YH"); ins(m, "EAI     0FFh"); ins(m, "STA     YH");
        break;
    case P_INC: case P_CHARPLUS: ins(m, "INC     Y"); break;
    case P_DEC: ins(m, "DEC     Y"); break;
    case P_INC2: case P_CELLPLUS: ins(m, "INC     Y"); ins(m, "INC     Y"); break;
    case P_DEC2: ins(m, "DEC     Y"); ins(m, "DEC     Y"); break;
    case P_CELLS: case P_TWOSTAR:
        ins(m, "LDA     YL"); ins(m, "SHL"); ins(m, "STA     YL"); ins(m, "LDA     YH"); ins(m, "ROL"); ins(m, "STA     YH");
        break;
    case P_TWOSLASH:
        ins(m, "LDA     YH"); ins(m, "SHL"); ins(m, "LDA     YH"); ins(m, "ROR"); ins(m, "STA     YH");
        ins(m, "LDA     YL"); ins(m, "ROR"); ins(m, "STA     YL");
        break;
    case P_CHARS: case P_ALIGNED: break;        /* cells need no alignment */

    /* logic */
    case P_AND: bitwise(m, "AND"); break;
    case P_OR: bitwise(m, "ORA"); break;
    case P_XOR: bitwise(m, "EOR"); break;

    /* memory */
    case P_FETCH: ins(m, "LDX     Y"); y_from_x(m); break;
    case P_STORE:
        ins(m, "LDX     Y"); pop_tos(m); ins(m, "LDA     YH"); ins(m, "SIN     X"); ins(m, "LDA     YL"); ins(m, "STA     (X)"); pop_tos(m);
        break;
    case P_CFETCH: ins(m, "LDX     Y"); ins(m, "LDA     (X)"); ins(m, "STA     YL"); ins(m, "LDI     YH,0"); break;
    case P_CSTORE: ins(m, "LDX     Y"); pop_tos(m); ins(m, "LDA     YL"); ins(m, "STA     (X)"); pop_tos(m); break;

    /* screen */
    case P_FNEGATE: ins(m, "LDA     YH"); ins(m, "EAI     80h"); ins(m, "STA     YH"); break;    /* the sign bit */
    /* f32-stack's arithmetic in place (fstack.asm): Y = the float stack pointer's cell */
    case P_FSPLUS: case P_FSMINUS: case P_FSSTAR: case P_FSSLASH: case P_FSTRUNC: case P_FSFLOOR: case P_FSROUND:
        call(m, p == P_FSPLUS ? "rt_fsplus" : p == P_FSMINUS ? "rt_fsminus" : p == P_FSSTAR ? "rt_fsstar" :
            p == P_FSSLASH ? "rt_fsslash" : p == P_FSTRUNC ? "rt_fstrunc" : p == P_FSFLOOR ? "rt_fsfloor" : "rt_fsround");
        pop_tos(m);
        break;
    case P_FABS: ins(m, "LDA     YH"); ins(m, "ANI     A,7Fh"); ins(m, "STA     YH"); break;
    case P_EMIT: ins(m, "LDA     YL"); call(m, "rt_emit"); pop_tos(m); break;
    case P_CR: ins(m, "LDI     A,10"); call(m, "rt_emit"); break;
    case P_SPACE: ins(m, "LDI     A,32"); call(m, "rt_emit"); break;
    case P_PAGE: ins(m, "LDI     A,12"); call(m, "rt_emit"); break;

    /* system */
    case P_EXECUTE: ins(m, "LDX     Y"); pop_tos(m); call(m, "rt_execute"); break;
    case P_CATCH: ins(m, "LDX     Y"); pop_tos(m); call(m, "rt_catch"); break;
    case P_THROW:
        k = newk(m); k2 = newk(m);
        ins(m, "LDA     YL"); ins(m, "BZR     %s__k%d", m->b.wl, k); ins(m, "LDA     YH"); ins(m, "BZS     %s__k%d", m->b.wl, k2);
        klabel(m, k); ins(m, "JMP     rt_throw");
        klabel(m, k2); pop_tos(m);
        break;
    case P_BYE: ins(m, "JMP     rt_exit"); break;
    case P_BASE: push_tos(m); ins(m, "LDI     YH,rt_base >> 8"); ins(m, "LDI     YL,rt_base & $FF"); break;
    case P_PAD: case P_TIB: {
        int a = p == P_PAD ? m->b.p->plat->pad : m->b.p->plat->tib;
        push_tos(m);
        if (a) { ins(m, "LDI     YH,%d", (a >> 8) & 0xFF); ins(m, "LDI     YL,%d", a & 0xFF); }
        else { const char *n = p == P_PAD ? "rt_pad" : "rt_tib"; ins(m, "LDI     YH,%s >> 8", n); ins(m, "LDI     YL,%s & $FF", n); }
        break;
    }
    case P_CATCHING: push_tos(m); ins(m, "LDA     (rt_handler)"); ins(m, "STA     YH"); ins(m, "LDA     (rt_handler+1)"); ins(m, "STA     YL"); break;
    case P_UNDEF: ins(m, "JMP     rt_undef"); break;

    case P_OUT: case P_INP:
        diag_error(loc, "%s: pkforth's LH5801 machines have no I/O ports", prim_info[p].name);
        break;
    default:
        if (prim_mcall(p)) {                    /* a machine word: without arguments its (last) result is the
                                                   new TOS; with some, the routine does all its stack effect */
            if (prim_info[p].in == 0 && prim_info[p].out) push_tos(m);
            call(m, prim_needs(p));
            break;
        }
        diag_error(loc, "%s is not implemented in the LH5801 back end yet", prim_info[p].name);
        break;
    }
}
