/* i86_prim.c - 8086 code generation: the generic code of each primitive (gen_prim), for the
 * canonical stack: the TOS in BX, the rest at SI. The engine (src/gen/vgen.c) makes the stack
 * canonical first, when i86_opt.c has no specialised code for the primitive. */
#include "i86.h"

const char *const i86_r16[8] = { "ax", "cx", "dx", "bx", "sp", "bp", "si", "di" };

/* ---------------------------------------------------------------- helpers */

void push_tos(I *g) { ins(g, "%%push bx"); }
void pop_tos(I *g) { ins(g, "%%pop bx"); }
int newk(I *g) { return gen_newlab(&g->b); }
void klabel(I *g, int k) { gen_klabel(&g->b, k); }
void jk(I *g, const char *cc, int k) { ins(g, "j%-6s %s__k%d", cc, g->b.wl, k); }

/* a runtime routine: it may change BP, except rt_emit */
void call(I *g, const char *rt)
{
    ins(g, "call    %s", rt);
    if (strcmp(rt, "rt_emit")) g->bp_ok = 0;
}

/* r = cc ? -1 : 0. A borrow makes it in one instruction; mov leaves the flags alone. */
void set_flag(Gen *g, const char *cc, int r)
{
    const char *n = i86_r16[r];
    int k;
    if (!strcmp(cc, "b")) { gen_ins(g, "sbb     %s,%s", n, n); return; }
    if (!strcmp(cc, "ae")) { gen_ins(g, "cmc"); gen_ins(g, "sbb     %s,%s", n, n); return; }
    k = gen_newlab(g);
    gen_ins(g, "mov     %s,0", n);
    gen_ins(g, "j%-6s %s__k%d", inv_cc(cc), g->wl, k);
    gen_ins(g, "dec     %s", n);
    gen_klabel(g, k);
}

void flag(I *g, const char *cc) { set_flag(&g->b, cc, BX); }

/* cells of the frame: >R slot k, then the index and limit of loop k */
int slot_off(int k) { return 2 * k; }
int idx_off(I *g, int k) { return 2 * (g->d->nslots + 2 * k); }
int lim_off(I *g, int k) { return idx_off(g, k) + 2; }

const char *frame_cell(I *g, int off)
{
    static Buf t[2];
    static int n;
    Buf *o = &t[n++ & 1];
    o->n = 0;
    if (!g->bp_ok) { ins(g, "mov     bp,sp"); g->bp_ok = 1; }
    if (off) buf_printf(o, "[bp+%d]", off); else buf_puts(o, "[bp]");
    return o->s;
}

/* BX = AX OP BX, for MAX MIN UMAX UMIN: keep BX when cc holds after cmp bx,ax */
static void keep_if(I *g, const char *cc)
{
    int k = newk(g);
    ins(g, "%%pop ax");
    ins(g, "cmp     bx,ax");
    jk(g, cc, k);
    ins(g, "mov     bx,ax");
    klabel(g, k);
}

/* LSHIFT and RSHIFT: the count in CL; 16 and more give 0 (the 80186 takes a count modulo 32) */
static void shift(I *g, const char *op)
{
    int k = newk(g);
    ins(g, "mov     cx,bx");
    pop_tos(g);
    ins(g, "cmp     cx,16");
    jk(g, "b", k);
    ins(g, "xor     bx,bx");
    klabel(g, k);
    ins(g, "%s     bx,cl", op);
}

/* ---------------------------------------------------------------- primitives */

void gen_prim(I *g, Prim p, Loc loc)
{
    int k;
    switch (p) {
    /* stack */
    case P_DUP: push_tos(g); break;
    case P_DROP: pop_tos(g); break;
    case P_SWAP: ins(g, "xchg    bx,[si]"); break;
    case P_OVER: ins(g, "mov     ax,[si]"); push_tos(g); ins(g, "mov     bx,ax"); break;
    case P_NIP: ins(g, "%%drop"); break;
    case P_TUCK: ins(g, "mov     ax,[si]"); ins(g, "mov     [si],bx"); ins(g, "%%push ax"); break;
    case P_ROT:                                 /* ( a b c -- b c a ) */
        ins(g, "xchg    bx,[si]"); ins(g, "xchg    bx,[si+2]");
        break;
    case P_MROT:                                /* ( a b c -- c a b ) */
        ins(g, "xchg    bx,[si+2]"); ins(g, "xchg    bx,[si]");
        break;
    case P_QDUP: k = newk(g); ins(g, "test    bx,bx"); jk(g, "e", k); push_tos(g); klabel(g, k); break;
    case P_TWODUP: ins(g, "mov     ax,[si]"); push_tos(g); ins(g, "%%push ax"); break;
    case P_TWODROP: ins(g, "%%drop"); pop_tos(g); break;
    case P_TWOSWAP:                             /* ( a b c d -- c d a b ) */
        ins(g, "mov     ax,[si]"); ins(g, "xchg    ax,[si+4]"); ins(g, "mov     [si],ax"); ins(g, "xchg    bx,[si+2]");
        break;
    case P_TWOOVER:                             /* ( a b c d -- a b c d a b ) */
        ins(g, "mov     ax,[si+4]"); ins(g, "mov     cx,[si+2]"); push_tos(g); ins(g, "%%push ax"); ins(g, "mov     bx,cx");
        break;
    case P_PICK: ins(g, "shl     bx,1"); ins(g, "mov     bx,[bx+si]"); break;
    case P_DEPTH:
        ins(g, "mov     ax,[rt_sp0]"); ins(g, "sub     ax,si"); ins(g, "shr     ax,1"); push_tos(g); ins(g, "mov     bx,ax");
        break;
    case P_CLEAR: ins(g, "mov     si,[rt_sp0]"); break;
    case P_SPFETCH: push_tos(g); ins(g, "mov     bx,si"); break;
    case P_SPSTORE: ins(g, "mov     si,bx"); pop_tos(g); break;

    /* arithmetic */
    case P_PLUS: ins(g, "%%pop ax"); ins(g, "add     bx,ax"); break;
    case P_MINUS: ins(g, "%%pop ax"); ins(g, "sub     ax,bx"); ins(g, "mov     bx,ax"); break;
    case P_STAR: ins(g, "%%pop ax"); ins(g, "mul     bx"); ins(g, "mov     bx,ax"); break;
    case P_SLASH: call(g, "rt_slash"); break;
    case P_MOD: call(g, "rt_mod"); break;
    case P_SLMOD: call(g, "rt_slmod"); break;
    case P_STARSLASH: call(g, "rt_starslash"); break;
    case P_STARSLMOD: call(g, "rt_starslmod"); break;
    case P_NEGATE: ins(g, "neg     bx"); break;
    case P_ABS: k = newk(g); ins(g, "test    bx,bx"); jk(g, "ns", k); ins(g, "neg     bx"); klabel(g, k); break;
    case P_MAX: keep_if(g, "ge"); break;
    case P_MIN: keep_if(g, "le"); break;
    case P_UMAX: keep_if(g, "ae"); break;
    case P_UMIN: keep_if(g, "be"); break;
    case P_INC: case P_CHARPLUS: ins(g, "inc     bx"); break;
    case P_DEC: ins(g, "dec     bx"); break;
    case P_INC2: case P_CELLPLUS: ins(g, "inc     bx"); ins(g, "inc     bx"); break;
    case P_DEC2: ins(g, "dec     bx"); ins(g, "dec     bx"); break;
    case P_CELLS: case P_TWOSTAR: ins(g, "shl     bx,1"); break;
    case P_TWOSLASH: ins(g, "sar     bx,1"); break;
    case P_CHARS: case P_ALIGNED: break;
    case P_LSHIFT: shift(g, "shl"); break;
    case P_RSHIFT: shift(g, "shr"); break;
    case P_MSTAR: ins(g, "mov     ax,[si]"); ins(g, "imul    bx"); ins(g, "mov     [si],ax"); ins(g, "mov     bx,dx"); break;
    case P_UMSTAR: ins(g, "mov     ax,[si]"); ins(g, "mul     bx"); ins(g, "mov     [si],ax"); ins(g, "mov     bx,dx"); break;
    case P_UMSLMOD: call(g, "rt_umslmod"); break;
    case P_SMREM: call(g, "rt_smrem"); break;
    case P_FMMOD: call(g, "rt_fmmod"); break;
    case P_MPLUS:                               /* ( lo hi n -- lo hi ) */
        ins(g, "mov     ax,bx"); ins(g, "cwd"); pop_tos(g); ins(g, "add     [si],ax"); ins(g, "adc     bx,dx");
        break;
    case P_STOD: push_tos(g); ins(g, "add     bx,bx"); ins(g, "sbb     bx,bx"); break;
    case P_DPLUS:                               /* ( lo1 hi1 lo2 hi2 -- lo hi ) */
        ins(g, "%%pop ax"); ins(g, "%%pop dx"); ins(g, "add     [si],ax"); ins(g, "adc     bx,dx");
        break;
    case P_DMINUS:
        ins(g, "%%pop ax"); ins(g, "%%pop dx"); ins(g, "sub     [si],ax"); ins(g, "sbb     dx,bx"); ins(g, "mov     bx,dx");
        break;
    case P_DNEGATE: ins(g, "neg     bx"); ins(g, "neg     word [si]"); ins(g, "sbb     bx,0"); break;
    case P_DABS:
        k = newk(g);
        ins(g, "test    bx,bx"); jk(g, "ns", k); ins(g, "neg     bx"); ins(g, "neg     word [si]"); ins(g, "sbb     bx,0");
        klabel(g, k);
        break;
    case P_DTOS: call(g, "rt_dtos"); break;
    case P_D2STAR: ins(g, "shl     word [si],1"); ins(g, "rcl     bx,1"); break;
    case P_D2SLASH: ins(g, "sar     bx,1"); ins(g, "rcr     word [si],1"); break;

    /* logic and comparison */
    case P_AND: ins(g, "%%pop ax"); ins(g, "and     bx,ax"); break;
    case P_OR: ins(g, "%%pop ax"); ins(g, "or      bx,ax"); break;
    case P_XOR: ins(g, "%%pop ax"); ins(g, "xor     bx,ax"); break;
    case P_INVERT: ins(g, "not     bx"); break;
    /* cmp ax,bx: the flags of x1 - x2 */
    case P_EQ: ins(g, "%%pop ax"); ins(g, "cmp     ax,bx"); flag(g, "e"); break;
    case P_NE: ins(g, "%%pop ax"); ins(g, "cmp     ax,bx"); flag(g, "ne"); break;
    case P_LT: ins(g, "%%pop ax"); ins(g, "cmp     ax,bx"); flag(g, "l"); break;
    case P_GT: ins(g, "%%pop ax"); ins(g, "cmp     ax,bx"); flag(g, "g"); break;
    case P_ULT: ins(g, "%%pop ax"); ins(g, "cmp     ax,bx"); flag(g, "b"); break;
    case P_UGT: ins(g, "%%pop ax"); ins(g, "cmp     ax,bx"); flag(g, "a"); break;
    case P_ZEQ: ins(g, "cmp     bx,1"); flag(g, "b"); break;
    case P_ZNE: ins(g, "neg     bx"); flag(g, "b"); break;
    case P_ZLT: ins(g, "add     bx,bx"); flag(g, "b"); break;
    case P_ZGT: ins(g, "test    bx,bx"); flag(g, "g"); break;
    case P_WITHIN:                              /* ( n lo hi ): (n-lo) U< (hi-lo) */
        ins(g, "%%pop ax"); ins(g, "%%pop dx"); ins(g, "sub     bx,ax"); ins(g, "sub     dx,ax");
        ins(g, "cmp     dx,bx"); flag(g, "b");
        break;
    case P_DZEQ: ins(g, "%%pop ax"); ins(g, "or      bx,ax"); ins(g, "cmp     bx,1"); flag(g, "b"); break;
    case P_DZLT: ins(g, "%%drop"); ins(g, "add     bx,bx"); flag(g, "b"); break;
    case P_DEQ: case P_DLT: case P_DULT:        /* ( lo1 hi1 lo2 hi2 ) */
        ins(g, "%%pop ax"); ins(g, "%%pop dx"); ins(g, "%%pop cx"); ins(g, "sub     cx,ax");
        if (p == P_DEQ) { ins(g, "sub     bx,dx"); ins(g, "or      bx,cx"); ins(g, "cmp     bx,1"); flag(g, "b"); }
        else { ins(g, "sbb     dx,bx"); flag(g, p == P_DLT ? "l" : "b"); }
        break;

    /* memory */
    case P_FETCH: ins(g, "mov     bx,[bx]"); break;
    case P_STORE: ins(g, "%%pop ax"); ins(g, "mov     [bx],ax"); pop_tos(g); break;
    case P_CFETCH: ins(g, "mov     bl,[bx]"); ins(g, "mov     bh,0"); break;
    case P_CSTORE: ins(g, "%%pop ax"); ins(g, "mov     [bx],al"); pop_tos(g); break;
    case P_TWOFETCH: ins(g, "mov     ax,[bx+2]"); ins(g, "%%push ax"); ins(g, "mov     bx,[bx]"); break;
    case P_TWOSTORE: ins(g, "%%pop ax"); ins(g, "%%pop dx"); ins(g, "mov     [bx],ax"); ins(g, "mov     [bx+2],dx"); pop_tos(g); break;
    case P_PSTORE: ins(g, "%%pop ax"); ins(g, "add     [bx],ax"); pop_tos(g); break;
    case P_ON: ins(g, "mov     word [bx],-1"); pop_tos(g); break;
    case P_OFF: ins(g, "mov     word [bx],0"); pop_tos(g); break;
    case P_COUNT:
        ins(g, "mov     al,[bx]"); ins(g, "mov     ah,0"); ins(g, "inc     bx"); push_tos(g); ins(g, "mov     bx,ax");
        break;
    case P_CMOVE: call(g, "rt_cmove"); break;
    case P_CMOVEUP: call(g, "rt_cmoveup"); break;
    case P_MOVE: call(g, "rt_move"); break;
    case P_FILL: call(g, "rt_fill"); break;

    /* long addresses ( segment offset ): ES is scratch */
    case P_LFETCH: ins(g, "%%pop ax"); ins(g, "mov     es,ax"); ins(g, "mov     bx,[es:bx]"); break;
    case P_LCFETCH: ins(g, "%%pop ax"); ins(g, "mov     es,ax"); ins(g, "mov     bl,[es:bx]"); ins(g, "mov     bh,0"); break;
    case P_LSTORE: case P_LCSTORE:              /* ( x seg off -- ) */
        ins(g, "%%pop ax"); ins(g, "mov     es,ax"); ins(g, "%%pop ax");
        ins(g, "mov     [es:bx],%s", p == P_LSTORE ? "ax" : "al"); pop_tos(g);
        break;
    case P_LMOVE: call(g, "rt_movel"); break;
    case P_LNORM:                               /* ( seg off -- seg' off' ), off' below 16 */
        ins(g, "mov     ax,bx"); ins(g, "and     bx,15"); shift_k(g, "shr", AX, 4); ins(g, "add     [si],ax");
        break;
    case P_DSFETCH: push_tos(g); ins(g, "mov     bx,ds"); break;
    case P_CSFETCH: push_tos(g); ins(g, "mov     bx,cs"); break;

    /* ports: a byte */
    case P_OUT: ins(g, "%%pop ax"); ins(g, "mov     dx,bx"); ins(g, "out     dx,al"); pop_tos(g); break;
    case P_INP: ins(g, "mov     dx,bx"); ins(g, "in      al,dx"); ins(g, "mov     ah,0"); ins(g, "mov     bx,ax"); break;

    /* screen */
    case P_EMIT: ins(g, "mov     ax,bx"); call(g, "rt_emit"); pop_tos(g); break;
    case P_TYPE: call(g, "rt_type"); break;
    case P_CR: ins(g, "mov     al,10"); call(g, "rt_emit"); break;
    case P_SPACE: ins(g, "mov     al,32"); call(g, "rt_emit"); break;
    case P_PAGE: ins(g, "mov     al,12"); call(g, "rt_emit"); break;
    /* machine words: rt_xy puts the cursor at column AL, row AH; rt_getxy says where it is */
    case P_ATXY: ins(g, "%%pop ax"); ins(g, "mov     ah,bl"); call(g, "rt_xy"); pop_tos(g); break;
    case P_XSTORE: call(g, "rt_getxy"); ins(g, "mov     al,bl"); call(g, "rt_xy"); pop_tos(g); break;
    case P_YSTORE: call(g, "rt_getxy"); ins(g, "mov     ah,bl"); call(g, "rt_xy"); pop_tos(g); break;
    case P_XFETCH: push_tos(g); call(g, "rt_getxy"); ins(g, "mov     bl,al"); ins(g, "mov     bh,0"); break;
    case P_YFETCH: push_tos(g); call(g, "rt_getxy"); ins(g, "mov     bl,ah"); ins(g, "mov     bh,0"); break;

    /* system */
    case P_EXECUTE: ins(g, "mov     ax,bx"); pop_tos(g); ins(g, "call    ax"); g->bp_ok = 0; break;
    case P_CATCH: ins(g, "mov     ax,bx"); pop_tos(g); call(g, "rt_catch"); break;
    case P_THROW: k = newk(g); ins(g, "test    bx,bx"); jk(g, "e", k); ins(g, "jmp     rt_throw"); klabel(g, k); pop_tos(g); break;
    case P_DEFERCELL: ins(g, "mov     bx,[cs:bx+2]"); break;     /* the stub is "jmp [cell]": FF 26, the cell's address */
    case P_BYE: ins(g, "jmp     rt_exit"); break;
    case P_BASE: push_tos(g); ins(g, "mov     bx,rt_base"); break;
    case P_PAD:
        push_tos(g);
        if (g->b.p->plat->pad) ins(g, "mov     bx,%d", (int)cell_of(g->b.p->plat->pad)); else ins(g, "mov     bx,rt_pad");
        break;
    case P_TIB:
        push_tos(g);
        if (g->b.p->plat->tib) ins(g, "mov     bx,%d", (int)cell_of(g->b.p->plat->tib)); else ins(g, "mov     bx,rt_tib");
        break;
    case P_CATCHING: push_tos(g); ins(g, "mov     bx,[rt_handler]"); break;
    case P_UNDEF: ins(g, "jmp     rt_undef"); break;

    /* floating point: IEEE 754 binary32 in two cells (rt/8086/f*.asm) */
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
    case P_FNEGATE: ins(g, "xor     bh,80h"); break;
    case P_FABS: ins(g, "and     bh,7Fh"); break;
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
    /* f32-stack's arithmetic in place (fstack.asm): BX = the float stack pointer's cell */
    case P_FSPLUS: case P_FSMINUS: case P_FSSTAR: case P_FSSLASH: case P_FSTRUNC: case P_FSFLOOR: case P_FSROUND:
        call(g, p == P_FSPLUS ? "rt_fsplus" : p == P_FSMINUS ? "rt_fsminus" : p == P_FSSTAR ? "rt_fsstar" :
            p == P_FSSLASH ? "rt_fsslash" : p == P_FSTRUNC ? "rt_fstrunc" : p == P_FSFLOOR ? "rt_fsfloor" : "rt_fsround");
        pop_tos(g);
        break;

    default:
        if (prim_mcall(p)) {                /* a machine word: BX (1), CX BX (2), DX CX BX (3) */
            int in = prim_info[p].in, out = prim_info[p].out;
            if (in == 0 && out) push_tos(g);
            if (in >= 2) ins(g, "%%pop cx");
            if (in >= 3) ins(g, "%%pop dx");
            call(g, prim_needs(p));
            if (out == 2) ins(g, "%%push cx");
            if (in && !out) pop_tos(g);
            break;
        }
        diag_error(loc, "%s is not implemented in the 8086 back end yet", prim_info[p].name);
        break;
    }
}
