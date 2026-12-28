/* m68k_prim.c - 68000 code generation: the generic code of each primitive (gen_prim), for the
 * canonical stack: the TOS in D7, the rest at A6. The engine (src/gen/vgen.c) makes the stack
 * canonical first, when m68k_opt.c has no specialised code for the primitive. */
#include "m68k.h"

/* ---------------------------------------------------------------- helpers */

void push_tos(M *m) { ins(m, "move.l  d7,-(a6)"); }
void pop_tos(M *m) { ins(m, "move.l  (a6)+,d7"); }
void call(M *m, const char *rt) { ins(m, "jsr     %s", rt); }
int newk(M *m) { return gen_newlab(&m->b); }
void klabel(M *m, int k) { gen_klabel(&m->b, k); }
void bk(M *m, const char *cc, int k) { ins(m, "b%-6s %s__k%d", cc, m->b.wl, k); }

/* D7 = the condition cc ? -1 : 0 */
void flag(M *m, const char *cc) { ins(m, "s%-6s d7", cc); ins(m, "ext.w   d7"); ins(m, "ext.l   d7"); }

/* cells of the frame: >R slot k, then the index and limit of loop k */
int slot_off(int k) { return 4 * k; }
int idx_off(M *m, int k) { return 4 * (m->d->nslots + 2 * k); }
int lim_off(M *m, int k) { return idx_off(m, k) + 4; }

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

void gen_prim(M *m, Prim p, Loc loc)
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

    /* floating point: IEEE 754 binary32 in two cells (rt/m68k/f*.asm) */
    case P_FPLUS: call(m, "rt_fplus"); break;
    case P_FMINUS: call(m, "rt_fminus"); break;
    case P_FSTAR: call(m, "rt_fstar"); break;
    case P_FSLASH: call(m, "rt_fslash"); break;
    case P_FTRUNC: call(m, "rt_ftrunc"); break;
    case P_FLOOR: call(m, "rt_floor"); break;
    case P_FROUND: call(m, "rt_fround"); break;
    case P_DTOF: call(m, "rt_dtof"); break;
    case P_FTOD: call(m, "rt_ftod"); break;
    case P_FSCALE: call(m, "rt_fscale"); break;
    /* f64's limbs (f64limb.asm) */
    case P_NADD: call(m, "rt_nadd"); break;
    case P_NSUB: call(m, "rt_nsub"); break;
    case P_NMULS: call(m, "rt_nmuls"); break;
    case P_NMULADD: call(m, "rt_nmuladd"); break;
    case P_NMULSUB: call(m, "rt_nmulsub"); break;
    case P_NSHL: call(m, "rt_nshl"); break;
    case P_NSHR: call(m, "rt_nshr"); break;
    case P_NCMP: call(m, "rt_ncmp"); break;
    case P_NDIVS: call(m, "rt_ndivs"); break;
    case P_CLZ: call(m, "rt_clz"); break;
    /* --float f64's arithmetic and comparison (f64.asm) */
    case P_F64ADD: call(m, "rt_f64add"); break;
    case P_F64SUB: call(m, "rt_f64sub"); break;
    case P_F64MUL: call(m, "rt_f64mul"); break;
    case P_F64DIV: call(m, "rt_f64div"); break;
    case P_F64CMP: call(m, "rt_f64cmp"); break;
    case P_FCMP: call(m, "rt_fcmpd"); break;      /* f32's comparison (fcmp.asm) */
    case P_FSCMP: call(m, "rt_fscmp"); break;
    /* f32-stack's arithmetic in place (fstack.asm): D7 = the float stack pointer's cell */
    case P_FSPLUS: case P_FSMINUS: case P_FSSTAR: case P_FSSLASH: case P_FSTRUNC: case P_FSFLOOR: case P_FSROUND:
        call(m, p == P_FSPLUS ? "rt_fsplus" : p == P_FSMINUS ? "rt_fsminus" : p == P_FSSTAR ? "rt_fsstar" :
            p == P_FSSLASH ? "rt_fsslash" : p == P_FSTRUNC ? "rt_fstrunc" : p == P_FSFLOOR ? "rt_fsfloor" : "rt_fsround");
        pop_tos(m);
        break;
    case P_FNEGATE: ins(m, "eor.l   #$FFFF8000,d7"); break;    /* the high cell is sign-extended */
    case P_FABS: ins(m, "and.l   #$7FFF,d7"); break;

    case P_OUT: case P_INP:
        diag_error(loc, "%s: the 68000 has no I/O ports", prim_info[p].name);
        break;
    default:
        if (prim_mcall(p) && prim_info[p].in == 0) {    /* a machine word: its result is the new TOS */
            if (prim_info[p].out) push_tos(m);
            call(m, prim_needs(p));
            break;
        }
        diag_error(loc, "%s is not implemented in the 68000 back end yet", prim_info[p].name);
        break;
    }
}
