/* m6809_prim.c - 6809 code generation: the generic code of each primitive (gen_prim), for the
 * canonical stack: the TOS in D, the rest at U. The engine (src/gen/vgen.c) makes the stack
 * canonical first, when m6809_opt.c has no specialised code for the primitive. */
#include "m6809.h"

const char *const m6809_reg[5] = { "d", "x", "y", "u", "s" };

/* ---------------------------------------------------------------- helpers */

void push_tos(N *g) { ins(g, "%%push d"); }
void pop_tos(N *g) { ins(g, "%%pop d"); }
int newk(N *g) { return gen_newlab(&g->b); }
void klabel(N *g, int k) { gen_klabel(&g->b, k); }
void jk(N *g, const char *cc, int k) { ins(g, "b%-6s %s__k%d", cc ? cc : "ra", g->b.wl, k); }

/* a runtime routine: the assembler makes a JSR of a BSR that does not reach */
void call(N *g, const char *rt) { ins(g, "bsr     %s", rt); }

/* r = cc ? -1 : 0. The carry makes it without a branch: a load leaves the carry alone. */
void set_flag(Gen *g, const char *cc, int r)
{
    int k, e;
    if (r == D && !strcmp(cc, "lo")) { gen_ins(g, "ldb     #0"); gen_ins(g, "sbcb    #0"); gen_ins(g, "sex"); return; }
    if (r == D && !strcmp(cc, "hs")) { gen_ins(g, "ldb     #$FF"); gen_ins(g, "adcb    #0"); gen_ins(g, "sex"); return; }
    k = gen_newlab(g);
    e = gen_newlab(g);
    gen_ins(g, "b%-6s %s__k%d", cc, g->wl, k);
    gen_ins(g, "ld%s     #0", rn(r));
    gen_ins(g, "bra     %s__k%d", g->wl, e);
    gen_klabel(g, k);
    gen_ins(g, "ld%s     #-1", rn(r));
    gen_klabel(g, e);
}

void flag(N *g, const char *cc) { set_flag(&g->b, cc, D); }

void negate_d(N *g) { ins(g, "nega"); ins(g, "negb"); ins(g, "sbca    #0"); }

/* cells of the frame: >R slot k, then the index and limit of loop k */
int slot_off(N *g, int k) { return 2 * g->cell[k]; }
int idx_off(N *g, int k) { return 2 * g->cell[g->d->nslots + 2 * k]; }
int lim_off(N *g, int k) { return 2 * g->cell[g->d->nslots + 2 * k + 1]; }

const char *frame_cell(N *g, int off)
{
    static Buf t[2];
    static int n;
    Buf *o = &t[n++ & 1];
    o->n = 0;
    g->used[(off - g->pushed) / 2] = 1;
    if (off) buf_printf(o, "%d,s", off); else buf_puts(o, ",s");
    return o->s;
}

/* D = the second item OP D, for MAX MIN UMAX UMIN: keep D when cc holds after cmpd ,u++ */
static void keep_if(N *g, const char *cc)
{
    int k = newk(g);
    ins(g, "cmpd    ,u++");
    jk(g, cc, k);
    ins(g, "ldd     -2,u");
    klabel(g, k);
}

/* a comparison of the second item with D: cc is for D compared with it */
static void compare(N *g, const char *cc) { ins(g, "subd    ,u++"); flag(g, cc); }

static void emit(N *g, int c) { push_tos(g); ins(g, "ldb     #%d", c); call(g, "rt_emit"); pop_tos(g); }

static void dnegate(N *g)
{
    ins(g, "std     zw"); ins(g, "ldd     #0"); ins(g, "subd    ,u"); ins(g, "std     ,u");
    ins(g, "ldd     #0"); ins(g, "sbcb    zw+1"); ins(g, "sbca    zw");
}

/* ---------------------------------------------------------------- primitives */

void gen_prim(N *g, Prim p, Loc loc)
{
    int k;
    switch (p) {
    /* stack */
    case P_DUP: push_tos(g); break;
    case P_DROP: pop_tos(g); break;
    case P_SWAP: ins(g, "%%pop x"); push_tos(g); ins(g, "tfr     x,d"); break;
    case P_OVER: push_tos(g); ins(g, "ldd     2,u"); break;
    case P_NIP: ins(g, "%%drop"); break;
    case P_TUCK: ins(g, "%%pop x"); push_tos(g); ins(g, "%%push x"); break;
    case P_ROT:                                 /* ( a b c -- b c a ) */
        ins(g, "ldx     ,u"); ins(g, "std     ,u"); ins(g, "ldd     2,u"); ins(g, "stx     2,u");
        break;
    case P_MROT:                                /* ( a b c -- c a b ) */
        ins(g, "ldx     2,u"); ins(g, "std     2,u"); ins(g, "ldd     ,u"); ins(g, "stx     ,u");
        break;
    case P_QDUP: k = newk(g); ins(g, "subd    #0"); jk(g, "eq", k); push_tos(g); klabel(g, k); break;
    case P_TWODUP: ins(g, "ldx     ,u"); push_tos(g); ins(g, "%%push x"); break;
    case P_TWODROP: ins(g, "%%drop"); pop_tos(g); break;
    case P_TWOSWAP:                             /* ( a b c d -- c d a b ) */
        ins(g, "ldx     2,u"); ins(g, "std     2,u"); ins(g, "ldd     4,u"); ins(g, "stx     zw");
        ins(g, "ldx     ,u"); ins(g, "stx     4,u"); ins(g, "std     ,u"); ins(g, "ldd     zw");
        break;
    case P_TWOOVER:                             /* ( a b c d -- a b c d a b ) */
        push_tos(g); ins(g, "ldd     6,u"); push_tos(g); ins(g, "ldd     6,u");
        break;
    case P_PICK: ins(g, "aslb"); ins(g, "rola"); ins(g, "ldd     d,u"); break;
    case P_DEPTH:
        ins(g, "stu     zw"); push_tos(g); ins(g, "ldd     rt_sp0"); ins(g, "subd    zw"); ins(g, "lsra"); ins(g, "rorb");
        break;
    case P_CLEAR: ins(g, "ldu     rt_sp0"); break;
    case P_SPFETCH: push_tos(g); ins(g, "tfr     u,d"); break;
    case P_SPSTORE: ins(g, "tfr     d,u"); pop_tos(g); break;

    /* arithmetic */
    case P_PLUS: ins(g, "addd    ,u++"); break;
    case P_MINUS: ins(g, "subd    ,u++"); negate_d(g); break;
    case P_STAR: ins(g, "%%pop x"); call(g, "rt_star"); break;
    case P_SLASH: ins(g, "%%pop x"); call(g, "rt_divmod"); break;
    case P_MOD: ins(g, "%%pop x"); call(g, "rt_divmod"); ins(g, "tfr     x,d"); break;
    case P_SLMOD: ins(g, "%%pop x"); call(g, "rt_divmod"); ins(g, "%%push x"); break;
    case P_STARSLASH: call(g, "rt_starslash"); break;
    case P_STARSLMOD: call(g, "rt_starslmod"); break;
    case P_NEGATE: negate_d(g); break;
    case P_ABS: k = newk(g); ins(g, "tsta"); jk(g, "pl", k); negate_d(g); klabel(g, k); break;
    case P_MAX: keep_if(g, "ge"); break;
    case P_MIN: keep_if(g, "le"); break;
    case P_UMAX: keep_if(g, "hs"); break;
    case P_UMIN: keep_if(g, "ls"); break;
    case P_INC: case P_CHARPLUS: ins(g, "addd    #1"); break;
    case P_DEC: ins(g, "subd    #1"); break;
    case P_INC2: case P_CELLPLUS: ins(g, "addd    #2"); break;
    case P_DEC2: ins(g, "subd    #2"); break;
    case P_CELLS: case P_TWOSTAR: ins(g, "aslb"); ins(g, "rola"); break;
    case P_TWOSLASH: ins(g, "asra"); ins(g, "rorb"); break;
    case P_CHARS: case P_ALIGNED: break;
    case P_LSHIFT: ins(g, "%%pop x"); call(g, "rt_lshift"); break;
    case P_RSHIFT: ins(g, "%%pop x"); call(g, "rt_rshift"); break;
    case P_MSTAR: ins(g, "%%pop x"); call(g, "rt_mstar"); ins(g, "%%push x"); break;
    case P_UMSTAR: ins(g, "%%pop x"); call(g, "rt_umstar"); ins(g, "%%push x"); break;
    case P_UMSLMOD: call(g, "rt_umslmod"); break;
    case P_SMREM: call(g, "rt_smrem"); break;
    case P_FMMOD: call(g, "rt_fmmod"); break;
    case P_MPLUS:                               /* ( lo hi n -- lo hi ) */
        k = newk(g);
        ins(g, "sta     zw"); ins(g, "addd    2,u"); ins(g, "std     2,u"); ins(g, "ldd     ,u++");
        ins(g, "adcb    #0"); ins(g, "adca    #0"); ins(g, "tst     zw"); jk(g, "pl", k); ins(g, "subd    #1");
        klabel(g, k);
        break;
    case P_STOD: push_tos(g); ins(g, "asla"); flag(g, "lo"); break;
    case P_DPLUS: case P_DMINUS:                /* ( lo1 hi1 lo2 hi2 -- lo hi ) */
        ins(g, "std     zw"); ins(g, "ldd     4,u"); ins(g, p == P_DPLUS ? "addd    ,u" : "subd    ,u"); ins(g, "std     4,u");
        ins(g, "ldd     2,u");
        ins(g, p == P_DPLUS ? "adcb    zw+1" : "sbcb    zw+1"); ins(g, p == P_DPLUS ? "adca    zw" : "sbca    zw");
        ins(g, "leau    4,u");
        break;
    case P_DNEGATE: dnegate(g); break;
    case P_DABS: k = newk(g); ins(g, "tsta"); jk(g, "pl", k); dnegate(g); klabel(g, k); break;
    case P_DTOS: call(g, "rt_dtos"); break;
    case P_D2STAR: ins(g, "asl     1,u"); ins(g, "rol     ,u"); ins(g, "rolb"); ins(g, "rola"); break;
    case P_D2SLASH: ins(g, "asra"); ins(g, "rorb"); ins(g, "ror     ,u"); ins(g, "ror     1,u"); break;

    /* logic and comparison */
    case P_AND: ins(g, "anda    ,u+"); ins(g, "andb    ,u+"); break;
    case P_OR: ins(g, "ora     ,u+"); ins(g, "orb     ,u+"); break;
    case P_XOR: ins(g, "eora    ,u+"); ins(g, "eorb    ,u+"); break;
    case P_INVERT: ins(g, "coma"); ins(g, "comb"); break;
    case P_EQ: compare(g, "eq"); break;
    case P_NE: compare(g, "ne"); break;
    case P_LT: compare(g, "gt"); break;
    case P_GT: compare(g, "lt"); break;
    case P_ULT: compare(g, "hi"); break;
    case P_UGT: compare(g, "lo"); break;
    case P_ZEQ: ins(g, "subd    #1"); flag(g, "lo"); break;
    case P_ZNE: ins(g, "subd    #1"); flag(g, "hs"); break;
    case P_ZLT: ins(g, "asla"); flag(g, "lo"); break;
    case P_ZGT: ins(g, "subd    #0"); flag(g, "gt"); break;
    case P_WITHIN:                              /* ( n lo hi ): (n-lo) U< (hi-lo) */
        ins(g, "subd    ,u"); ins(g, "std     zw"); ins(g, "ldd     2,u"); ins(g, "subd    ,u"); ins(g, "leau    4,u");
        ins(g, "subd    zw"); flag(g, "lo");
        break;
    case P_DZEQ: ins(g, "ora     ,u+"); ins(g, "orb     ,u+"); ins(g, "subd    #1"); flag(g, "lo"); break;
    case P_DZLT: ins(g, "%%drop"); ins(g, "asla"); flag(g, "lo"); break;
    case P_DEQ:                                 /* ( lo1 hi1 lo2 hi2 ) */
        k = newk(g);
        ins(g, "cmpd    2,u"); jk(g, "ne", k); ins(g, "ldd     4,u"); ins(g, "cmpd    ,u"); klabel(g, k);
        ins(g, "leau    6,u"); flag(g, "eq");
        break;
    case P_DLT: case P_DULT:
        ins(g, "std     zw"); ins(g, "ldd     4,u"); ins(g, "subd    ,u"); ins(g, "ldd     2,u"); ins(g, "sbcb    zw+1"); ins(g, "sbca    zw");
        ins(g, "leau    6,u"); flag(g, p == P_DLT ? "lt" : "lo");
        break;

    /* memory */
    case P_FETCH: ins(g, "tfr     d,x"); ins(g, "ldd     ,x"); break;
    case P_STORE: ins(g, "tfr     d,x"); pop_tos(g); ins(g, "std     ,x"); pop_tos(g); break;
    case P_CFETCH: ins(g, "tfr     d,x"); ins(g, "ldb     ,x"); ins(g, "clra"); break;
    case P_CSTORE: ins(g, "tfr     d,x"); pop_tos(g); ins(g, "stb     ,x"); pop_tos(g); break;
    case P_TWOFETCH: ins(g, "tfr     d,x"); ins(g, "ldd     2,x"); push_tos(g); ins(g, "ldd     ,x"); break;
    case P_TWOSTORE:
        ins(g, "tfr     d,x"); pop_tos(g); ins(g, "std     ,x"); pop_tos(g); ins(g, "std     2,x"); pop_tos(g);
        break;
    case P_PSTORE: ins(g, "tfr     d,x"); pop_tos(g); ins(g, "addd    ,x"); ins(g, "std     ,x"); pop_tos(g); break;
    case P_ON: case P_OFF: ins(g, "tfr     d,x"); ins(g, "ldd     #%d", p == P_ON ? -1 : 0); ins(g, "std     ,x"); pop_tos(g); break;
    case P_COUNT: ins(g, "tfr     d,x"); ins(g, "ldb     ,x+"); ins(g, "clra"); ins(g, "%%push x"); break;
    case P_CMOVE: call(g, "rt_cmove"); break;
    case P_CMOVEUP: call(g, "rt_cmoveup"); break;
    case P_MOVE: call(g, "rt_move"); break;
    case P_FILL: call(g, "rt_fill"); break;

    /* screen */
    case P_EMIT: call(g, "rt_emit"); pop_tos(g); break;
    case P_TYPE: ins(g, "%%pop x"); call(g, "rt_type"); pop_tos(g); break;
    case P_CR: emit(g, 10); break;
    case P_SPACE: emit(g, 32); break;
    case P_PAGE: emit(g, 12); break;

    /* system */
    case P_EXECUTE: ins(g, "tfr     d,x"); pop_tos(g); ins(g, "jsr     ,x"); break;
    case P_CATCH: ins(g, "tfr     d,x"); pop_tos(g); call(g, "rt_catch"); break;
    case P_THROW: k = newk(g); ins(g, "subd    #0"); jk(g, "eq", k); ins(g, "bsr     rt_throw"); klabel(g, k); pop_tos(g); break;
    case P_BYE: ins(g, "bra     rt_exit"); break;
    case P_BASE: push_tos(g); ins(g, "ldd     #rt_base"); break;
    case P_PAD:
        push_tos(g);
        if (g->b.p->plat->pad) ins(g, "ldd     #%d", (int)cell_of(g->b.p->plat->pad)); else ins(g, "ldd     #rt_pad");
        break;
    case P_TIB:
        push_tos(g);
        if (g->b.p->plat->tib) ins(g, "ldd     #%d", (int)cell_of(g->b.p->plat->tib)); else ins(g, "ldd     #rt_tib");
        break;
    case P_CATCHING: push_tos(g); ins(g, "ldd     rt_handler"); break;
    case P_UNDEF: ins(g, "bra     rt_undef"); break;

    /* floating point: IEEE 754 binary32 in two cells (rt/6809/f*.asm) */
    case P_FPLUS: call(g, "rt_fplus"); break;
    case P_FMINUS: call(g, "rt_fminus"); break;
    case P_FSTAR: call(g, "rt_fstar"); break;
    case P_FSLASH: call(g, "rt_fslash"); break;
    case P_FTRUNC: call(g, "rt_ftrunc"); break;
    case P_FLOOR: call(g, "rt_floor"); break;
    case P_FROUND: call(g, "rt_fround"); break;
    case P_DTOF: call(g, "rt_dtof"); break;
    case P_FTOD: call(g, "rt_ftod"); break;
    case P_FSCALE: call(g, "rt_fscale"); break;
    case P_FNEGATE: ins(g, "eora    #$80"); break;
    case P_FABS: ins(g, "anda    #$7F"); break;
    /* f64's limbs (f64limb.asm) */
    case P_NADD: call(g, "rt_nadd"); break;
    case P_NSUB: call(g, "rt_nsub"); break;
    case P_NMULS: call(g, "rt_nmuls"); break;
    case P_NMULADD: call(g, "rt_nmuladd"); break;
    case P_NMULSUB: call(g, "rt_nmulsub"); break;
    case P_NSHL: call(g, "rt_nshl"); break;
    case P_NSHR: call(g, "rt_nshr"); break;
    case P_NCMP: call(g, "rt_ncmp"); break;
    case P_NDIVS: call(g, "rt_ndivs"); break;
    case P_CLZ: call(g, "rt_clz"); break;
    case P_FCMP: call(g, "rt_fcmpd"); break;      /* f32's comparison (fcmp.asm) */
    case P_FSCMP: call(g, "rt_fscmp"); break;
    /* f32-stack's arithmetic in place (fstack.asm): D = the float stack pointer's cell */
    case P_FSPLUS: case P_FSMINUS: case P_FSSTAR: case P_FSSLASH: case P_FSTRUNC: case P_FSFLOOR: case P_FSROUND:
        call(g, p == P_FSPLUS ? "rt_fsplus" : p == P_FSMINUS ? "rt_fsminus" : p == P_FSSTAR ? "rt_fsstar" :
            p == P_FSSLASH ? "rt_fsslash" : p == P_FSTRUNC ? "rt_fstrunc" : p == P_FSFLOOR ? "rt_fsfloor" : "rt_fsround");
        pop_tos(g);
        break;

    default:
        if (prim_mcall(p) && !prim_info[p].in) {    /* a machine word without arguments: its result in D */
            if (prim_info[p].out) push_tos(g);
            call(g, prim_needs(p));
            break;
        }
        diag_error(loc, "%s is not available on the 6809", prim_info[p].name);
        break;
    }
}
