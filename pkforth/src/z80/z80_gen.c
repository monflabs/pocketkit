/* z80_gen.c - Z80 code generation.
 *
 * Runtime model: the data stack is SP with the top item in HL. A word is entered with
 * "call"; its return address therefore sits on top of the data stack. Depending on what
 * the word does, the return address is handled in one of four ways:
 *
 *   LEAF    only HL is used and no word is called: plain "ret".
 *   IX      the stack is used but no word is called: "pop ix" ... "jp (ix)".
 *   STATIC  words are called, not recursive: "pop ix / ld (w_x__ret),ix" ... "ld ix,(..) / jp (ix)".
 *   RSTACK  recursive (or re-entered through EXECUTE/DEFER): a frame on the memory return
 *           stack rt_rp holds the return address, the >R cells and the loop parameters.
 *
 * >R cells and DO-loop parameters of non-recursive words live in static cells next to
 * the word. Runtime routines take their arguments in registers and keep IX.
 */
#include "../version.h"
#include "../target.h"
#include "../platform.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <stdarg.h>


/* C_KEEP: the return address stays where CALL put it, on the data stack, under everything
 * the word pushes; the word ends with RET. Only for words whose stack effect is known, that
 * leave the depth unchanged, never take more than the TOS (HL) from the caller, and do not
 * look at the stack by position (DEPTH, PICK ...) and cannot throw, themselves or in the
 * words they call: THROW restores SP and finds the cells the xt changed at their places in
 * memory (rt/z80/catch.asm), which a return address in between would shift. */
enum { C_LEAF, C_IX, C_STATIC, C_RSTACK, C_KEEP };
static const char *cls_name[] = { "leaf", "ix", "static", "rstack", "keep" };

typedef struct {
    Program *p;
    Analysis *an;
    Buf o;                  /* code */
    Buf *out;               /* where ins() writes */
    Buf vars;               /* static cells */
    Word *w;
    const char *wl;         /* label of the word */
    int cls;
    int frame;              /* RSTACK frame size in bytes */
    int catching;           /* the program uses CATCH: (CATCHING) reads rt_handler */
    int klab;               /* generated local labels */
    const char *last_file;
    int last_line;
    VEC(char *) labels;     /* every label assigned, for uniqueness */
} G;

/* ---------------------------------------------------------------- output helpers */

static void ins(G *g, const char *fmt, ...)
{
    va_list ap;
    buf_puts(g->out, "        ");
    va_start(ap, fmt);
    buf_vprintf(g->out, fmt, ap);
    va_end(ap);
    buf_putc(g->out, '\n');
}

static void lab(G *g, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    buf_vprintf(g->out, fmt, ap);
    va_end(ap);
    buf_puts(g->out, ":\n");
}

static int newlab(G *g) { return g->klab++; }
static void klabel(G *g, int k) { lab(g, "%s__k%d", g->wl, k); }
/* Compare A with a constant byte for an equality test (only Z, and C = 0, are used):
   or a is 1 byte and 3 T-states shorter than cp 0. */
static void cp_byte(G *g, int n) { n &= 255; if (n) ins(g, "cp      %d", n); else ins(g, "or      a"); }

/* ---------------------------------------------------------------- labels */

static const struct { char c; const char *s; } punct[] = {
    { '!', "store" }, { '@', "fetch" }, { '+', "plus" }, { '-', "minus" }, { '*', "star" },
    { '/', "slash" }, { '<', "lt" }, { '>', "gt" }, { '=', "eq" }, { '.', "dot" }, { ',', "comma" },
    { '\'', "tick" }, { '"', "quote" }, { '#', "num" }, { '$', "dollar" }, { '%', "pct" },
    { '&', "amp" }, { '?', "q" }, { '(', "lp" }, { ')', "rp" }, { '[', "lb" }, { ']', "rb" },
    { ':', "colon" }, { ';', "semi" }, { '\\', "bs" }, { '^', "caret" }, { '~', "tilde" },
    { '|', "bar" }, { '{', "lc" }, { '}', "rc" }, { '`', "bq" }, { 0, NULL }
};

static void mangle(const char *name, Buf *b)
{
    size_t i, n = strlen(name);
    int sep = 1;            /* last output was a separator */
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)name[i];
        const char *word = NULL;
        int k;
        if (isalnum(c)) {
            buf_putc(b, (char)tolower(c));
            sep = 0;
            continue;
        }
        if (c == '_') { if (!sep) buf_putc(b, '_'); sep = 1; continue; }
        if (c == '>') {
            int before = i > 0 && isalnum((unsigned char)name[i - 1]);
            int after = i + 1 < n && isalnum((unsigned char)name[i + 1]);
            word = after ? "to" : before ? "from" : "gt";
        } else {
            for (k = 0; punct[k].c; k++) if (punct[k].c == c) { word = punct[k].s; break; }
        }
        if (!word) { char hx[8]; sprintf(hx, "x%02x", c); word = hx; if (!sep) buf_putc(b, '_'); buf_puts(b, word); sep = 0; continue; }
        if (!sep) buf_putc(b, '_');
        buf_puts(b, word);
        buf_putc(b, '_');
        sep = 1;
    }
    while (b->n && b->s[b->n - 1] == '_') b->s[--b->n] = 0;
}

static char *unique_label(G *g, const char *prefix, const char *name)
{
    Buf b = { 0 };
    int i, k = 1;
    const char *suffix = "";
    char *base;
    size_t nl = strlen(name);
    if (nl > 5 && strcmp(name + nl - 5, "~does") == 0) {
        char *t = xstrndup(name, nl - 5);
        buf_puts(&b, prefix);
        mangle(t, &b);
        free(t);
        suffix = "_does";
    } else {
        buf_puts(&b, prefix);
        mangle(name, &b);
    }
    buf_puts(&b, suffix);
    if (b.n == strlen(prefix)) buf_puts(&b, "anon");
    base = b.s;
    for (;;) {
        Buf t = { 0 };
        int clash = 0;
        if (k == 1) buf_puts(&t, base); else buf_printf(&t, "%s_%d", base, k);
        for (i = 0; i < g->labels.n; i++) if (strcmp(g->labels.a[i], t.s) == 0) { clash = 1; break; }
        if (!clash) { VEC_PUSH(g->labels, t.s); free(base); return t.s; }
        buf_free(&t);
        k++;
    }
}

static const char *word_label(G *g, Word *w)
{
    if (!w->label) w->label = unique_label(g, "w_", w->name);
    return w->label;
}

static const char *area_label(G *g, DataArea *d)
{
    if (!d->owner) return "forth_data";
    if (d->owner->kind == W_DEFER) return word_label(g, d->owner);
    if (!d->owner->label) d->owner->label = unique_label(g, "v_", d->owner->name);
    return d->owner->label;
}

static const char *str_label(G *g, Sym *s)
{
    if (!s->name) {
        char t[32];
        sprintf(t, "s_%d", s->id);
        s->name = xstrdup(t);
    }
    (void)g;
    return s->name;
}

/* Value as an assembler expression. */
static const char *val_expr(G *g, Value v)
{
    static char buf[4][128];
    static int k;
    char *o = buf[k++ & 3];
    const char *base;
    int off = v.n;
    if (!v.sym) { sprintf(o, "%d", cell_of(v.n)); return o; }
    switch (v.sym->kind) {
    case SYM_DATA: {
        DataArea *d = data_area_of(g->an, v.n);
        /* an area that is not emitted has no label: count from the last one before it that is
         * (an end pointer, one past the end of a table, may lie in the next, unused area) */
        while (!d->reachable && d > g->an->areas.a) d--;
        base = area_label(g, d);
        off = v.n - d->start;
        break;
    }
    case SYM_WORD: base = word_label(g, v.sym->word); break;
    case SYM_STR: base = str_label(g, v.sym); break;
    default: base = v.sym->name; break;
    }
    if (off) sprintf(o, "%s%+d", base, off); else sprintf(o, "%s", base);
    return o;
}

/* ---------------------------------------------------------------- return-stack cells */

/* cell kinds: slot k (>R), loop index k, loop limit k */
enum { CELL_SLOT, CELL_IDX, CELL_LIM };

static int cell_off(G *g, int kind, int k)
{
    int base = 2;
    if (kind == CELL_SLOT) return base + 2 * k;
    base += 2 * g->w->def->nslots;
    return base + 4 * k + (kind == CELL_LIM ? 2 : 0);
}

static const char *cell_name(G *g, int kind, int k)
{
    static char t[2][160];
    static int n;
    char *o = t[n++ & 1];
    sprintf(o, "%s__%s%d", g->wl, kind == CELL_SLOT ? "r" : kind == CELL_IDX ? "i" : "l", k);
    return o;
}

/* load cell into rr ("hl", "de", "bc") */
static void cell_ld(G *g, const char *rr, int kind, int k)
{
    if (g->cls == C_RSTACK) {
        int o = cell_off(g, kind, k);
        ins(g, "ld      ix, (rt_rp)");
        ins(g, "ld      %c, (ix+%d)", rr[1], o);
        ins(g, "ld      %c, (ix+%d)", rr[0], o + 1);
    } else ins(g, "ld      %s, (%s)", rr, cell_name(g, kind, k));
}

static void cell_st(G *g, const char *rr, int kind, int k)
{
    if (g->cls == C_RSTACK) {
        int o = cell_off(g, kind, k);
        ins(g, "ld      ix, (rt_rp)");
        ins(g, "ld      (ix+%d), %c", o, rr[1]);
        ins(g, "ld      (ix+%d), %c", o + 1, rr[0]);
    } else ins(g, "ld      (%s), %s", cell_name(g, kind, k), rr);
}

/* ---------------------------------------------------------------- prologue / epilogue */

static void prologue(G *g)
{
    switch (g->cls) {
    case C_LEAF: break;
    case C_IX: ins(g, "pop     ix"); break;
    case C_STATIC:
        ins(g, "pop     ix");
        ins(g, "ld      (%s__ret), ix", g->wl);
        break;
    case C_KEEP: break;
    case C_RSTACK:
        ins(g, "pop     de");
        ins(g, "ld      ix, (rt_rp)");
        ins(g, "ld      bc, %d", -g->frame);
        ins(g, "add     ix, bc");
        ins(g, "ld      (rt_rp), ix");
        ins(g, "ld      (ix+0), e");
        ins(g, "ld      (ix+1), d");
        break;
    }
}

static void epilogue(G *g)
{
    switch (g->cls) {
    case C_LEAF: case C_KEEP: ins(g, "ret"); break;
    case C_IX: ins(g, "jp      (ix)"); break;
    case C_STATIC:
        ins(g, "ld      ix, (%s__ret)", g->wl);
        ins(g, "jp      (ix)");
        break;
    case C_RSTACK:
        ins(g, "ld      ix, (rt_rp)");
        ins(g, "ld      e, (ix+0)");
        ins(g, "ld      d, (ix+1)");
        ins(g, "ld      bc, %d", g->frame);
        ins(g, "add     ix, bc");
        ins(g, "ld      (rt_rp), ix");
        ins(g, "push    de");
        ins(g, "ret");
        break;
    }
}

/* ---------------------------------------------------------------- primitives */
static int bc_reserved(void);       /* below: BC holds a loop index or a >R value */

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
    ins(g, "jr      %s, %s__k%d", true_if_z ? "nz" : "z", g->wl, k);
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

static void gen_prim(G *g, Prim p, Loc loc)
{
    int k;
    switch (p) {
    /* stack */
    case P_DUP: ins(g, "push    hl"); break;
    case P_DROP: ins(g, "pop     hl"); break;
    case P_SWAP: ins(g, "ex      (sp), hl"); break;
    case P_OVER: ins(g, "pop     de"); ins(g, "push    de"); ins(g, "push    hl"); ins(g, "ex      de, hl"); break;
    case P_ROT:                         /* ( a b c -- b c a ) */
        if (bc_reserved()) {            /* BC holds a loop index or >R: without it (67 T instead of 61) */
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
        ins(g, "ld      a, h"); ins(g, "or      l"); ins(g, "jr      z, %s__k%d", g->wl, k);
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
        if (bc_reserved()) { ins(g, "push    bc"); ins(g, "call    rt_mul"); ins(g, "pop     bc"); }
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
        ins(g, "bit     7, h"); ins(g, "jr      z, %s__k%d", g->wl, k);
        negate_hl(g);
        klabel(g, k);
        break;
    case P_MAX: ins(g, "pop     de"); ins(g, "call    rt_max"); break;
    case P_MIN: ins(g, "pop     de"); ins(g, "call    rt_min"); break;
    case P_UMAX: case P_UMIN:
        k = newlab(g);
        ins(g, "pop     de"); ins(g, "or      a"); ins(g, "sbc     hl, de"); ins(g, "add     hl, de");
        ins(g, "jr      %s, %s__k%d", p == P_UMAX ? "nc" : "c", g->wl, k);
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
        ins(g, "bit     7, h"); ins(g, "jr      z, %s__k%d", g->wl, k);
        dnegate(g);
        klabel(g, k);
        break;
    case P_DTOS: ins(g, "pop     de"); ins(g, "call    rt_dtos"); break;

    /* floating point: BCDE = TOS float (HL high, (SP) low), BCDE' = the float under it; the
     * routines of Forth850's library (rt_m_*) return BCDE, with CF set on an error */
    case P_FPLUS: case P_FMINUS: case P_FSTAR: case P_FSLASH:
        if (g->p->opt_size) {           /* 3 bytes instead of 16 to 20: a shared stub (fop2.asm) */
            ins(g, "call    %s", p == P_FPLUS ? "rt_fplus" : p == P_FMINUS ? "rt_fminus" : p == P_FSTAR ? "rt_fstar" :
                "rt_fslash");
            break;
        }
        ins(g, "pop     de"); ins(g, "ld      b, h"); ins(g, "ld      c, l");
        ins(g, "exx"); ins(g, "pop     bc"); ins(g, "pop     de"); ins(g, "exx");
        if (p == P_FSLASH) { ins(g, "ld      a, b"); ins(g, "or      c"); ins(g, "jp      z, rt_fdivzero"); }
        ins(g, "call    %s", p == P_FPLUS ? "rt_m_fadd" : p == P_FMINUS ? "rt_m_fsuby" : p == P_FSTAR ? "rt_m_fmul" :
            "rt_m_fdivy");
        ins(g, "jp      c, rt_frange");
        ins(g, "push    de"); ins(g, "ld      h, b"); ins(g, "ld      l, c");
        break;
    case P_FTRUNC: case P_FLOOR: case P_FROUND: case P_DTOF: case P_FTOD:
        if (g->p->opt_size) {
            ins(g, "call    %s", p == P_FTRUNC ? "rt_ftrunc" : p == P_FLOOR ? "rt_floor" : p == P_FROUND ? "rt_fround" :
                p == P_DTOF ? "rt_dtof" : "rt_ftod");
            break;
        }
        ins(g, "pop     de"); ins(g, "ld      b, h"); ins(g, "ld      c, l");
        ins(g, "call    %s", p == P_FTRUNC ? "rt_m_ftrunc" : p == P_FLOOR ? "rt_m_ffloor" : p == P_FROUND ?
            "rt_m_fround" : p == P_DTOF ? "rt_m_itof" : "rt_m_ftoi");
        if (p == P_FLOOR || p == P_FROUND) ins(g, "jp      c, rt_frange");
        if (p == P_FTOD) ins(g, "jp      c, rt_fdrange");
        ins(g, "push    de"); ins(g, "ld      h, b"); ins(g, "ld      l, c");
        break;
    case P_FNEGATE:                     /* as Forth850's fneg: zero stays zero (no -0) */
        k = newlab(g);
        ins(g, "ld      a, h"); ins(g, "or      l"); ins(g, "jr      z, %s__k%d", g->wl, k);
        ins(g, "ld      a, h"); ins(g, "xor     80h"); ins(g, "ld      h, a");
        klabel(g, k);
        break;
    case P_FABS: ins(g, "res     7, h"); break;
    case P_TOFLOAT: ins(g, "ld      a, l"); ins(g, "pop     hl"); ins(g, "call    rt_tofloat"); break;
    case P_REPRESENT:
        ins(g, "ld      a, l"); ins(g, "pop     hl"); ins(g, "pop     bc"); ins(g, "pop     de");
        ins(g, "call    rt_represent");
        break;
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
        ins(g, "ld      a, h"); ins(g, "or      l"); ins(g, "jr      z, %s__k%d", g->wl, k);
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
        ins(g, "jr      nz, %s__k%d", g->wl, k);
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
    case P_PAD: ins(g, "push    hl"); ins(g, "ld      hl, %04Xh", g->p->plat->pad); break;
    case P_CATCHING: ins(g, "push    hl"); ins(g, g->catching ? "ld      hl, (rt_handler)" : "ld      hl, 0"); break;
    case P_TIB: ins(g, "push    hl"); ins(g, "ld      hl, %04Xh", g->p->plat->tib); break;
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

/* ---------------------------------------------------------------- virtual stack */

/* The top cells of the data stack that are not in memory. Canonical state: one REG HL
 * item (the TOS) with everything else in memory. IT_COND is a flag that only exists
 * as processor flags (cc = condition for "true"); it can only be the top item. */
enum { IT_REG, IT_CONST, IT_COND };
enum { R_HL, R_DE, R_BC, R__N };
static const char *rn[] = { "hl", "de", "bc" };
static const char *rh[] = { "h", "d", "b" };
static const char *rl[] = { "l", "e", "c" };

typedef struct { int kind, r; Value v; const char *cc; } Item;

#define VS_MAX 12
static Item vs[VS_MAX];
static int nvs;

typedef struct {
    int lim_const; Value lim;
    int in_bc;          /* index in BC */
    int countdown;      /* I is not used: BC counts the iterations left */
    int b_only;         /* countdown with a constant count of 1..256: B alone */
    int ptr, scale;     /* strength reduction: I is only used as base + I*scale, so the loop runs
                           on that address instead (BC or the index cell = base + I*scale) */
    Value base;
} LoopInfo;
static LoopInfo *loops;
static int reserved;                        /* registers not available to the stack (BC: loop index) */
static char *rbc;                           /* per IR op: 1 = >R R@ R> of a slot kept in BC, 2 = also its last use */
static int bc_reserved(void) { return (reserved & (1 << R_BC)) != 0; }

static Item *top(int d) { return &vs[nvs - 1 - d]; }

static int refs(int r)
{
    int i, n = 0;
    for (i = 0; i < nvs; i++) if (vs[i].kind == IT_REG && vs[i].r == r) n++;
    return n;
}

static int free_reg(int avoid)            /* avoid = bit mask of registers */
{
    static const int order[] = { R_HL, R_DE, R_BC };
    int i;
    avoid |= reserved;
    for (i = 0; i < 3; i++)
        if (!(avoid & (1 << order[i])) && !refs(order[i])) return order[i];
    return -1;
}

static const char *inv_cc(const char *cc)
{
    if (!strcmp(cc, "z")) return "nz";
    if (!strcmp(cc, "nz")) return "z";
    if (!strcmp(cc, "c")) return "nc";
    if (!strcmp(cc, "nc")) return "c";
    if (!strcmp(cc, "m")) return "p";
    if (!strcmp(cc, "p")) return "m";
    if (!strcmp(cc, "pe")) return "po";
    return "pe";
}

static void spill_bottom(G *g);
static void materialize(G *g);

/* jr exists only for z, nz, c and nc */
static int jr_cc(const char *cc) { return !strcmp(cc, "z") || !strcmp(cc, "nz") || !strcmp(cc, "c") || !strcmp(cc, "nc"); }

/* A free register not in avoid, spilling bottom items while more than keep items remain. */
static int get_free(G *g, int avoid, int keep)
{
    int f = free_reg(avoid);
    while (f < 0 && nvs > keep) {
        spill_bottom(g);
        f = free_reg(avoid);
    }
    return f;
}

static void spill_bottom(G *g)
{
    Item it = vs[0];
    int i, f;
    if (it.kind == IT_COND) { materialize(g); it = vs[0]; }
    for (i = 1; i < nvs; i++) vs[i - 1] = vs[i];
    nvs--;
    if (it.kind == IT_REG) { ins(g, "push    %s", rn[it.r]); return; }
    f = free_reg(0);
    if (f >= 0) {
        ins(g, "ld      %s, %s", rn[f], val_expr(g, it.v));
        ins(g, "push    %s", rn[f]);
    } else {
        ins(g, "push    hl");
        ins(g, "ld      hl, %s", val_expr(g, it.v));
        ins(g, "ex      (sp), hl");
    }
}

static void cond_below_top(void)
{
    Loc l = { NULL, 0, 0 };
    if (nvs && vs[nvs - 1].kind == IT_COND) diag_fatal(l, "internal: z80 flag item below the top of the stack");
}
static void vpush_reg(int r) { cond_below_top(); vs[nvs].kind = IT_REG; vs[nvs].r = r; nvs++; }
static void vpush_const(Value v) { cond_below_top(); vs[nvs].kind = IT_CONST; vs[nvs].v = v; nvs++; }
static void vpush_cond(const char *cc) { vs[nvs].kind = IT_COND; vs[nvs].cc = cc; nvs++; }
static void vdrop(void) { nvs--; }

/* Bring memory cells into registers until at least k items are virtual. */
static int fill(G *g, int k)
{
    if (k > VS_MAX - 1) return 0;
    while (nvs < k) {
        int f = free_reg(0), i;
        if (f < 0) return 0;
        ins(g, "pop     %s", rn[f]);
        for (i = nvs; i > 0; i--) vs[i] = vs[i - 1];
        vs[0].kind = IT_REG;
        vs[0].r = f;
        nvs++;
    }
    return 1;
}

/* Turn the COND on top into a -1/0 value in a register. */
static void materialize(G *g)
{
    const char *cc;
    int r, k;
    if (!nvs || top(0)->kind != IT_COND) return;
    cc = top(0)->cc;
    vdrop();
    r = get_free(g, 0, 0);          /* spilling uses push/ld/ex only: flags survive */
    if (r == R_HL && !strcmp(cc, "c")) ins(g, "sbc     hl, hl");
    else {
        k = newlab(g);
        ins(g, "ld      %s, 0", rn[r]);
        ins(g, "%s %s, %s__k%d", jr_cc(cc) ? "jr     " : "jp     ", inv_cc(cc), g->wl, k);
        ins(g, "dec     %s", rn[r]);
        klabel(g, k);
    }
    vpush_reg(r);
}

/* Put the item at depth d into register r (other items stay valid). */
static int to_reg(G *g, int d, int r)
{
    Item *it = top(d);
    if (it->kind == IT_COND) return 0;
    if (it->kind == IT_REG && it->r == r) return 1;
    if (refs(r)) {
        int s = it->kind == IT_REG ? it->r : -1, f, i;
        if (s >= 0 && ((r == R_HL && s == R_DE) || (r == R_DE && s == R_HL))) {
            ins(g, "ex      de, hl");
            for (i = 0; i < nvs; i++)
                if (vs[i].kind == IT_REG) {
                    if (vs[i].r == R_HL) vs[i].r = R_DE;
                    else if (vs[i].r == R_DE) vs[i].r = R_HL;
                }
            return 1;
        }
        f = get_free(g, (1 << r) | (s >= 0 ? 1 << s : 0), d + 2 > 2 ? d + 2 : 2);
        it = top(d);
        if (refs(r)) {                          /* still occupied after spilling */
            if (f < 0) return 0;
            ins(g, "ld      %s, %s", rh[f], rh[r]);
            ins(g, "ld      %s, %s", rl[f], rl[r]);
            for (i = 0; i < nvs; i++) if (vs[i].kind == IT_REG && vs[i].r == r) vs[i].r = f;
            it = top(d);
        }
    }
    if (it->kind == IT_REG) {
        int s = it->r;
        if (((r == R_HL && s == R_DE) || (r == R_DE && s == R_HL)) && refs(s) == 1) ins(g, "ex      de, hl");
        else { ins(g, "ld      %s, %s", rh[r], rh[s]); ins(g, "ld      %s, %s", rl[r], rl[s]); }
    } else ins(g, "ld      %s, %s", rn[r], val_expr(g, it->v));
    it->kind = IT_REG;
    it->r = r;
    return 1;
}

/* Like to_reg, and no other item uses r (so it can be modified in place). */
static int own(G *g, int d, int r)
{
    int f, i;
    if (!to_reg(g, d, r)) return 0;
    if (refs(r) == 1) return 1;
    f = get_free(g, 1 << r, d + 2 > 2 ? d + 2 : 2);
    if (f < 0) return 0;
    ins(g, "ld      %s, %s", rh[f], rh[r]);
    ins(g, "ld      %s, %s", rl[f], rl[r]);
    for (i = 0; i < nvs; i++)
        if (i != nvs - 1 - d && vs[i].kind == IT_REG && vs[i].r == r) vs[i].r = f;
    return 1;
}

/* Own the item at depth d in any register (the one it is in, if possible). */
static int own_any(G *g, int d)
{
    Item *it = top(d);
    int r;
    if (it->kind == IT_REG) return own(g, d, it->r) ? top(d)->r : -1;   /* top(d): spilling shifts vs */
    if (it->kind == IT_COND) return -1;
    r = get_free(g, 0, d + 1);
    if (r < 0) return -1;
    return own(g, d, r) ? top(d)->r : -1;
}

/* Item at depth dh in HL (owned), item at depth ds in another register; returns it. */
static int pair_hl(G *g, int dh, int ds)
{
    Item *s = top(ds);
    int f;
    if (top(dh)->kind == IT_COND || s->kind == IT_COND) return -1;
    if (s->kind == IT_REG && s->r == R_HL) {
        Item *h = top(dh);
        if (h->kind == IT_REG && h->r == R_DE && refs(R_HL) == 1 && refs(R_DE) == 1) {
            ins(g, "ex      de, hl");
            h->r = R_HL;
            s->r = R_DE;
        } else {
            f = get_free(g, 1 << R_HL, 2);
            if (f < 0) return -1;
            s = top(ds);
            ins(g, "ld      %s, h", rh[f]);
            ins(g, "ld      %s, l", rl[f]);
            s->r = f;
        }
    }
    if (!own(g, dh, R_HL)) return -1;
    s = top(ds);
    if (s->kind == IT_CONST) {
        f = get_free(g, 1 << R_HL, 2);
        if (f < 0) return -1;
        s = top(ds);
        ins(g, "ld      %s, %s", rn[f], val_expr(g, s->v));
        s->kind = IT_REG;
        s->r = f;
    }
    return s->r;
}

/* Canonical state: TOS in HL, the rest in memory. avoid: registers not to use as scratch. */
static void flush(G *g)
{
    materialize(g);
    if (nvs == 0) { ins(g, "pop     hl"); vpush_reg(R_HL); return; }
    while (nvs > 1) spill_bottom(g);
    to_reg(g, 0, R_HL);
}

/* ---------------------------------------------------------------- operations */

static int is_numc(Item *it) { return it->kind == IT_CONST && !it->v.sym; }
static int cnum(Item *it) { return cell_of(it->v.n); }

static void inc_dec(G *g, int r, int n)
{
    while (n > 0) { ins(g, "inc     %s", rn[r]); n--; }
    while (n < 0) { ins(g, "dec     %s", rn[r]); n++; }
}

static int v_add(G *g, int negate)
{
    Item *a, *b;
    int r, s;
    if (!fill(g, 2)) return 0;
    a = top(1); b = top(0);
    if (a->kind == IT_COND || b->kind == IT_COND) return 0;
    if (is_numc(b) || (!negate && is_numc(a))) {
        int n, d;
        if (is_numc(b)) { n = cnum(b); d = 1; } else { n = cnum(a); d = 0; }
        if (negate) n = -n;
        n = cell_of(n);
        if (n >= -4 && n <= 4) {
            /* adjust the other item in place, then remove the constant */
            int od = d == 1 ? 1 : 0;                /* depth of the other item */
            Item *o = top(od);
            if (o->kind == IT_CONST) {
                o->v.n = cell_of(o->v.n + n);
            } else {
                r = own_any(g, od);
                if (r < 0) return 0;
                inc_dec(g, r, n);
            }
            if (d == 0) vs[nvs - 2] = vs[nvs - 1];  /* the constant was below */
            vdrop();
            return 1;
        }
        if (negate) {                           /* a - n = a + (-n) */
            int saved = b->v.n;
            b->v.n = cell_of(-cnum(b));
            s = pair_hl(g, 1, 0);
            if (s < 0) { if (top(0)->kind == IT_CONST) top(0)->v.n = saved; return 0; }
            ins(g, "add     hl, %s", rn[s]);
            vdrop();
            return 1;
        }
    }
    if (!negate && b->kind == IT_REG && b->r == R_HL && !(a->kind == IT_REG && a->r == R_HL)) {
        Item t = *a; *a = *b; *b = t;           /* commutative: keep the HL item as the target */
    }
    /* HL holds another item, neither operand is in HL and no register is free: add or
     * subtract byte by byte in the register of a, instead of moving items out of HL */
    if (!negate && a->kind == IT_CONST && b->kind == IT_REG && b->r != R_HL && refs(R_HL)) {
        Item t = *a; *a = *b; *b = t;           /* commutative: the register is the target */
    }
    if (a->kind == IT_REG && a->r != R_HL && refs(R_HL) && free_reg(0) < 0
        && (b->kind == IT_CONST || (b->kind == IT_REG && b->r != R_HL))) {
        int bc = b->kind == IT_CONST;
        char lo[160], hi[160];
        if (bc && is_numc(b)) { sprintf(lo, "%d", cnum(b) & 255); sprintf(hi, "%d", (cnum(b) >> 8) & 255); }
        else if (bc) { const char *e = val_expr(g, b->v); sprintf(lo, "(%s) & 255", e); sprintf(hi, "(%s) >> 8", e); }
        r = own_any(g, 1);
        if (r >= 0 && r != R_HL) {
            b = top(0);
            if (bc || (b->kind == IT_REG && b->r != R_HL)) {
                if (!bc) { strcpy(lo, rl[b->r]); strcpy(hi, rh[b->r]); }
                ins(g, "ld      a, %s", rl[r]); ins(g, "%s %s", negate ? "sub    " : "add     a,", lo); ins(g, "ld      %s, a", rl[r]);
                ins(g, "ld      a, %s", rh[r]); ins(g, "%s %s", negate ? "sbc     a," : "adc     a,", hi); ins(g, "ld      %s, a", rh[r]);
                vdrop();
                return 1;
            }
        }
        a = top(1); b = top(0);
    }
    s = pair_hl(g, 1, 0);
    if (s < 0) return 0;
    if (negate) { ins(g, "or      a"); ins(g, "sbc     hl, %s", rn[s]); }
    else ins(g, "add     hl, %s", rn[s]);
    vdrop();
    return 1;
}

static int v_logic(G *g, const char *op, Prim p)
{
    Item *a, *b;
    int r, s;
    if (!fill(g, 2)) return 0;
    a = top(1); b = top(0);
    if (a->kind == IT_COND || b->kind == IT_COND) return 0;
    if (is_numc(a) && !is_numc(b)) { Item t = *a; *a = *b; *b = t; }
    if (is_numc(b)) {
        int m = cnum(b) & 0xFFFF, k;
        r = own_any(g, 1);
        if (r < 0) return 0;
        vdrop();
        for (k = 0; k < 2; k++) {
            int byte = k ? (m >> 8) & 255 : m & 255;
            const char *rr = k ? rh[r] : rl[r];
            if (p == P_AND && byte == 255) continue;
            if (p != P_AND && byte == 0) continue;
            if (p == P_AND && byte == 0) { ins(g, "ld      %s, 0", rr); continue; }
            if (p == P_OR && byte == 255) { ins(g, "ld      %s, 0FFh", rr); continue; }
            ins(g, "ld      a, %s", rr);
            ins(g, "%-7s %d", op, byte);
            ins(g, "ld      %s, a", rr);
        }
        return 1;
    }
    s = pair_hl(g, 1, 0);
    if (s < 0) return 0;
    ins(g, "ld      a, l"); ins(g, "%-7s %s", op, rl[s]); ins(g, "ld      l, a");
    ins(g, "ld      a, h"); ins(g, "%-7s %s", op, rh[s]); ins(g, "ld      h, a");
    vdrop();
    return 1;
}

/* x y OR / AND followed by IF: only the truth of the result is needed, so no 16-bit
 * value is built. The result is a condition (nz = true).
 *   OR  of two registers:            ld a,xh / or xl / or yh / or yl
 *   OR  of a register and a flag:    A = flag ? FFh : 0, then or xh / or xl
 *   AND of a register and a flag:    A = flag ? FFh : 0; false if 0, else test x
 * (AND of two plain values is not the truth of both: 1 2 AND is 0.) */
/* Is the second item at IR op i (an OR or AND) certainly a flag, -1 or 0? Follows the stack
 * from the start of the straight code that ends at i: comparisons, 0 and -1, and AND OR XOR
 * INVERT of flags give flags; stack shuffles move them; anything else gives an unknown value. */
static int below_is_flag(Def *d, int i)
{
    signed char st[64];
    int n = 0, j, b;
    for (b = i - 1; b >= 0; b--) {
        IrOp op = d->code.a[b].op;
        if (op != I_LIT && op != I_PRIM && op != I_LOOPI && op != I_RFETCH) break;
    }
    for (j = b + 1; j < i; j++) {
        Ir *x = &d->code.a[j];
#define POP() (n > 0 ? st[--n] : 0)
#define PUSH(f) do { if (n >= 64) return 0; st[n++] = (signed char)(f); } while (0)
        if (x->op == I_LIT) { PUSH(!x->v.sym && (cell_of(x->v.n) == 0 || cell_of(x->v.n) == -1)); continue; }
        if (x->op != I_PRIM) { PUSH(0); continue; }                /* I, R@ */
        switch (x->a) {
        case P_EQ: case P_NE: case P_LT: case P_GT: case P_ULT: case P_UGT:
        case P_DZEQ: case P_DZLT: case P_WITHIN: {
            int k, m = prim_info[x->a].in;
            for (k = 0; k < m; k++) (void)POP();
            PUSH(1); break;
        }
        case P_ZEQ: case P_ZNE: case P_ZLT: case P_ZGT: (void)POP(); PUSH(1); break;
        case P_AND: case P_OR: case P_XOR: { int u = POP(), v = POP(); PUSH(u && v); break; }
        case P_INVERT: { int u = POP(); PUSH(u); break; }
        case P_DUP: { int u = POP(); PUSH(u); PUSH(u); break; }
        case P_DROP: (void)POP(); break;
        case P_SWAP: { int u = POP(), v = POP(); PUSH(u); PUSH(v); break; }
        case P_OVER: { int u = POP(), v = POP(); PUSH(v); PUSH(u); PUSH(v); break; }
        case P_NIP: { int u = POP(); (void)POP(); PUSH(u); break; }
        case P_TUCK: { int u = POP(), v = POP(); PUSH(u); PUSH(v); PUSH(u); break; }
        case P_ROT: { int u = POP(), v = POP(), w = POP(); PUSH(v); PUSH(u); PUSH(w); break; }
        case P_MROT: { int u = POP(), v = POP(), w = POP(); PUSH(u); PUSH(w); PUSH(v); break; }
        case P_TWODUP: { int u = POP(), v = POP(); PUSH(v); PUSH(u); PUSH(v); PUSH(u); break; }
        case P_TWODROP: (void)POP(); (void)POP(); break;
        default: {
            int k, m = prim_info[x->a].in, o = prim_info[x->a].out;
            if (m < 0 || o < 0) return 0;
            for (k = 0; k < m; k++) (void)POP();
            for (k = 0; k < o; k++) PUSH(0);
        }
        }
#undef POP
#undef PUSH
    }
    return n >= 2 && st[n - 2];
}

static void to_label(G *g, int L);
static int skip_ops;                        /* defined with the IR walk below */

/* c1 c2 OR IF / c1 c2 AND IF with c2 a condition in the flags and c1 a flag (-1 or 0) in a
 * register: no byte is built from c2. A takes c1's low byte (ld leaves the flags), the stack
 * goes to the branch target's layout (push, pop, ld and ex leave A and the flags too), then
 * OR: c2 true jumps over the test of A; AND: c2 false jumps to the target. Consumes the
 * 0BRANCH (skip_ops). */
static int v_flag_branch(G *g, Def *d, int i, Prim p)
{
    Item *a, *b;
    int L = d->code.a[i + 1].a;
    const char *cc;
    if (!fill(g, 2)) return 0;
    a = top(1); b = top(0);
    if (b->kind != IT_COND || a->kind != IT_REG || !below_is_flag(d, i)) return 0;
    cc = b->cc;
    ins(g, "ld      a, %s", rl[a->r]);
    vdrop(); vdrop();
    to_label(g, L);
    if (p == P_OR) {
        int k = newlab(g);
        ins(g, "jp      %s, %s__k%d", cc, g->wl, k);
        ins(g, "or      a");
        ins(g, "jp      z, %s__%d", g->wl, L);
        klabel(g, k);
    } else {
        ins(g, "jp      %s, %s__%d", inv_cc(cc), g->wl, L);
        ins(g, "or      a");
        ins(g, "jp      z, %s__%d", g->wl, L);
    }
    skip_ops = 1;
    return 1;
}

static int v_logic_test(G *g, Prim p)
{
    Item *a, *b;
    int r;
    if (!fill(g, 2)) return 0;
    a = top(1); b = top(0);
    if (a->kind != IT_REG) return 0;
    r = a->r;
    if (b->kind == IT_COND) {
        const char *cc = b->cc;
        if (!strcmp(cc, "c")) ins(g, "sbc     a, a");
        else if (!strcmp(cc, "nc")) { ins(g, "ccf"); ins(g, "sbc     a, a"); }
        else {
            int k = newlab(g);
            ins(g, "ld      a, 0");
            ins(g, "%s %s, %s__k%d", jr_cc(cc) ? "jr     " : "jp     ", inv_cc(cc), g->wl, k);
            ins(g, "dec     a");
            klabel(g, k);
        }
        if (p == P_OR) { ins(g, "or      %s", rh[r]); ins(g, "or      %s", rl[r]); }
        else {
            int k = newlab(g);
            ins(g, "or      a");
            ins(g, "jr      z, %s__k%d", g->wl, k);
            ins(g, "ld      a, %s", rh[r]); ins(g, "or      %s", rl[r]);
            klabel(g, k);
        }
    } else if (p == P_OR && b->kind == IT_REG) {
        ins(g, "ld      a, %s", rh[r]); ins(g, "or      %s", rl[r]);
        ins(g, "or      %s", rh[b->r]); ins(g, "or      %s", rl[b->r]);
    } else return 0;
    vdrop(); vdrop();
    vpush_cond("nz");
    return 1;
}

/* Z flag = (item at depth 0) == 0, item consumed */
static int v_test_zero(G *g)
{
    Item *t;
    if (!fill(g, 1)) return 0;
    t = top(0);
    if (t->kind != IT_REG) return 0;
    ins(g, "ld      a, %s", rh[t->r]);
    ins(g, "or      %s", rl[t->r]);
    vdrop();
    return 1;
}

static int v_compare(G *g, Prim p)
{
    Item *a, *b;
    int s;
    if (p == P_ZEQ || p == P_ZNE || p == P_ZLT) {
        if (!fill(g, 1)) return 0;
        if (top(0)->kind == IT_COND) {
            if (p == P_ZLT) return 0;
            if (p == P_ZEQ) top(0)->cc = inv_cc(top(0)->cc);
            return 1;
        }
        if (p == P_ZLT) {
            if (top(0)->kind != IT_REG) return 0;
            ins(g, "bit     7, %s", rh[top(0)->r]);
            vdrop();
            vpush_cond("nz");
            return 1;
        }
        if (!v_test_zero(g)) return 0;
        vpush_cond(p == P_ZEQ ? "z" : "nz");
        return 1;
    }
    if (!fill(g, 2)) return 0;
    a = top(1); b = top(0);
    if (a->kind == IT_COND || b->kind == IT_COND) return 0;
    if (p == P_EQ || p == P_NE) {
        if (is_numc(a) && !is_numc(b)) { Item t = *a; *a = *b; *b = t; }
        if (is_numc(b) && a->kind == IT_REG) {
            int n = cnum(b) & 0xFFFF, r = a->r;
            if (n == 0) { vdrop(); if (!v_test_zero(g)) return 0; }
            else {
                int k = newlab(g);
                ins(g, "ld      a, %s", rl[r]);
                cp_byte(g, n);
                ins(g, "jr      nz, %s__k%d", g->wl, k);
                ins(g, "ld      a, %s", rh[r]);
                cp_byte(g, n >> 8);
                klabel(g, k);
                vdrop(); vdrop();
            }
            vpush_cond(p == P_EQ ? "z" : "nz");
            return 1;
        }
        s = pair_hl(g, 1, 0);
        if (s < 0) return 0;
        ins(g, "or      a"); ins(g, "sbc     hl, %s", rn[s]);
        vdrop(); vdrop();
        vpush_cond(p == P_EQ ? "z" : "nz");
        return 1;
    }
    /* x < n, x > n, n < x, n > x with a number n: compare the bytes in A, no register
     * changes. Unsigned: carry = x < n. Signed: x < n when S <> V; "jp po / xor 80h" moves
     * that into S (cond m). x > n is not x < n+1. */
    if ((is_numc(b) && a->kind == IT_REG) || (is_numc(a) && b->kind == IT_REG)) {
        int sgn = p == P_LT || p == P_GT, xb = is_numc(a), r = xb ? b->r : a->r;
        int n = xb ? cnum(a) : cnum(b);
        int greater = (p == P_GT || p == P_UGT) != xb;   /* the test is x > n */
        if (greater) {
            if (sgn ? n == 32767 : (n & 0xFFFF) == 0xFFFF) {    /* never true */
                vdrop(); vdrop(); vpush_const(val_num(0)); return 1;
            }
            n = n + 1;
        }
        n &= 0xFFFF;
        if (n & 255) {
            ins(g, "ld      a, %s", rl[r]); ins(g, "sub     %d", n & 255);
            ins(g, "ld      a, %s", rh[r]); ins(g, "sbc     a, %d", n >> 8);
        } else { ins(g, "ld      a, %s", rh[r]); ins(g, "sub     %d", n >> 8); }   /* sub: A = difference for xor */
        if (sgn) {
            int k = newlab(g);
            ins(g, "jp      po, %s__k%d", g->wl, k);
            ins(g, "xor     80h");
            klabel(g, k);
        }
        vdrop(); vdrop();
        vpush_cond(sgn ? (greater ? "p" : "m") : (greater ? "nc" : "c"));
        return 1;
    }
    /* two registers: the same byte compare, a - b in A; no register changes, so shared
     * copies (2DUP >) need no moves */
    if (a->kind == IT_REG && b->kind == IT_REG) {
        int sgn = p == P_LT || p == P_GT;
        Item *x = (p == P_GT || p == P_UGT) ? b : a, *y = x == a ? b : a;    /* test x < y */
        ins(g, "ld      a, %s", rl[x->r]); ins(g, "sub     %s", rl[y->r]);
        ins(g, "ld      a, %s", rh[x->r]); ins(g, "sbc     a, %s", rh[y->r]);
        if (sgn) {
            int k = newlab(g);
            ins(g, "jp      po, %s__k%d", g->wl, k);
            ins(g, "xor     80h");
            klabel(g, k);
        }
        vdrop(); vdrop();
        vpush_cond(sgn ? "m" : "c");
        return 1;
    }
    /* a < b: HL = a (depth da), s = b (depth db), carry when less */
    {
        int da = 1, db = 0;
        Item *bb;
        if (p == P_GT || p == P_UGT) { da = 0; db = 1; }
        bb = top(db);
        if (p == P_LT || p == P_GT) {
            int flip_const = is_numc(bb);
            if (flip_const) bb->v.n = cell_of(bb->v.n ^ 0x8000);   /* flipped at compile time */
            s = pair_hl(g, da, db);
            if (s < 0) { if (flip_const && top(db)->kind == IT_CONST) top(db)->v.n = cell_of(top(db)->v.n ^ 0x8000); return 0; }
            if (!flip_const && !own(g, db, s)) return 0;
            s = top(db)->r;
            ins(g, "ld      a, h"); ins(g, "xor     80h"); ins(g, "ld      h, a");
            if (!flip_const) { ins(g, "ld      a, %s", rh[s]); ins(g, "xor     80h"); ins(g, "ld      %s, a", rh[s]); }
        } else {
            s = pair_hl(g, da, db);
            if (s < 0) return 0;
        }
    }
    ins(g, "or      a"); ins(g, "sbc     hl, %s", rn[s]);
    vdrop(); vdrop();
    vpush_cond("c");
    return 1;
}

static int v_fetch(G *g, int byte)
{
    Item *t;
    int r;
    if (!fill(g, 1)) return 0;
    t = top(0);
    if (t->kind == IT_COND) return 0;
    if (t->kind == IT_CONST) {
        Value a;
        r = get_free(g, 0, 1);
        if (r < 0) return 0;
        a = top(0)->v;
        vdrop();
        if (byte) {
            ins(g, "ld      a, (%s)", val_expr(g, a));
            ins(g, "ld      %s, a", rl[r]);
            ins(g, "ld      %s, 0", rh[r]);
        } else ins(g, "ld      %s, (%s)", rn[r], val_expr(g, a));
        vpush_reg(r);
        return 1;
    }
    if (byte) {
        r = own_any(g, 0);
        if (r < 0) return 0;
        if (r == R_HL) ins(g, "ld      l, (hl)");
        else { ins(g, "ld      a, (%s)", rn[r]); ins(g, "ld      %s, a", rl[r]); }
        ins(g, "ld      %s, 0", rh[r]);
        return 1;
    }
    if (!own(g, 0, R_HL)) return 0;
    ins(g, "ld      a, (hl)"); ins(g, "inc     hl"); ins(g, "ld      h, (hl)"); ins(g, "ld      l, a");
    return 1;
}

/* ( x addr -- ) */
static int v_store(G *g, int byte)
{
    Item *x, *a;
    if (!fill(g, 2)) return 0;
    x = top(1); a = top(0);
    if (x->kind == IT_COND || a->kind == IT_COND) return 0;
    if (a->kind == IT_CONST) {
        const char *ad = val_expr(g, a->v);
        char adb[128];
        strcpy(adb, ad);
        if (byte) {
            if (x->kind == IT_CONST && x->v.sym) return 0;
            if (x->kind == IT_CONST) ins(g, "ld      a, %d", x->v.n & 255);
            else ins(g, "ld      a, %s", rl[x->r]);
            ins(g, "ld      (%s), a", adb);
        } else {
            if (x->kind == IT_CONST) {
                int f = get_free(g, 0, 2);
                if (f < 0) return 0;
                x = top(1);
                ins(g, "ld      %s, %s", rn[f], val_expr(g, x->v));
                ins(g, "ld      (%s), %s", adb, rn[f]);
            } else ins(g, "ld      (%s), %s", adb, rn[x->r]);
        }
        vdrop(); vdrop();
        return 1;
    }
    /* address in a register */
    if (byte) {
        if (x->kind == IT_CONST && x->v.sym) return 0;
        if (0) {
        } else if (a->r == R_HL) {
            if (x->kind == IT_CONST) ins(g, "ld      (hl), %d", x->v.n & 255);
            else ins(g, "ld      (hl), %s", rl[x->r]);
        } else {
            if (x->kind == IT_CONST) ins(g, "ld      a, %d", x->v.n & 255);
            else ins(g, "ld      a, %s", rl[x->r]);
            ins(g, "ld      (%s), a", rn[a->r]);
        }
        vdrop(); vdrop();
        return 1;
    }
    {
        int r = pair_hl(g, 0, 1);
        if (r < 0) return 0;
        ins(g, "ld      (hl), %s", rl[r]);
        ins(g, "inc     hl");
        ins(g, "ld      (hl), %s", rh[r]);
    }
    vdrop(); vdrop();
    return 1;
}

/* ( n addr -- ) with a constant address */
static int v_plus_store(G *g)
{
    Item *n, *a;
    const char *ad;
    char adb[128];
    if (!fill(g, 2)) return 0;
    n = top(1); a = top(0);
    if (a->kind != IT_CONST || n->kind == IT_COND) return 0;
    ad = val_expr(g, a->v);
    strcpy(adb, ad);
    if (is_numc(n) && cnum(n) >= -3 && cnum(n) <= 3) {
        int k = cnum(n), f;
        f = get_free(g, 0, 2);
        if (f < 0) return 0;
        vdrop(); vdrop();
        ins(g, "ld      %s, (%s)", rn[f], adb);
        inc_dec(g, f, k);
        ins(g, "ld      (%s), %s", adb, rn[f]);
        return 1;
    }
    if (n->kind == IT_REG && n->r == R_HL && refs(R_HL) == 1) {
        int f = free_reg(1 << R_HL);
        if (f < 0) return 0;
        ins(g, "ld      %s, (%s)", rn[f], adb);
        ins(g, "add     hl, %s", rn[f]);
        ins(g, "ld      (%s), hl", adb);
        vdrop(); vdrop();
        return 1;
    }
    if (n->kind == IT_REG && !refs(R_HL)) {
        int s = n->r;
        ins(g, "ld      hl, (%s)", adb);
        ins(g, "add     hl, %s", rn[s]);
        ins(g, "ld      (%s), hl", adb);
        vdrop(); vdrop();
        return 1;
    }
    return 0;
}

static int v_emit(G *g)
{
    Item *t;
    if (!fill(g, 1)) return 0;
    t = top(0);
    if (t->kind == IT_COND) return 0;
    if (t->kind == IT_CONST) {
        if (t->v.sym) return 0;
        ins(g, "ld      a, %d", t->v.n & 255);
    } else ins(g, "ld      a, %s", rl[t->r]);
    ins(g, "call    rt_emit");
    vdrop();
    return 1;
}

/* ( addr len -- ): rt_type takes DE = addr, BC = len and keeps HL */
static int v_type(G *g)
{
    int i;
    if (!fill(g, 2)) return 0;
    if (top(0)->kind == IT_COND || top(1)->kind == IT_COND) return 0;
    for (;;) {                                  /* no other item may live in DE / BC */
        int busy = 0;
        for (i = 0; i < nvs - 2; i++)
            if (vs[i].kind == IT_REG && (vs[i].r == R_DE || vs[i].r == R_BC)) busy = 1;
        if (!busy) break;
        spill_bottom(g);
    }
    if (top(0)->kind == IT_REG && top(0)->r == R_DE && top(1)->kind == IT_REG && top(1)->r == R_BC) {
        ins(g, "push    de"); ins(g, "ld      d, b"); ins(g, "ld      e, c"); ins(g, "pop     bc");
    } else {
        if (top(1)->kind == IT_REG && top(1)->r == R_BC) {   /* addr first, out of BC */
            if (!to_reg(g, 1, R_DE)) return 0;
            if (!to_reg(g, 0, R_BC)) return 0;
        } else {
            if (!to_reg(g, 0, R_BC)) return 0;
            if (!to_reg(g, 1, R_DE)) return 0;
        }
    }
    if (top(0)->r != R_BC || top(1)->r != R_DE) return 0;
    ins(g, "call    rt_type");
    vdrop(); vdrop();
    return 1;
}

/* Store the item on top into a return-stack cell. */
static int v_cell_store(G *g, int kind, int k)
{
    Item *t;
    if (!fill(g, 1)) return 0;
    t = top(0);
    if (t->kind == IT_COND) return 0;
    if (t->kind == IT_CONST) {
        int f = get_free(g, 0, 1);
        if (f < 0) return 0;
        t = top(0);
        ins(g, "ld      %s, %s", rn[f], val_expr(g, t->v));
        cell_st(g, rn[f], kind, k);
    } else cell_st(g, rn[t->r], kind, k);
    vdrop();
    return 1;
}

static int v_cell_load(G *g, int kind, int k)
{
    int r;
    materialize(g);
    r = get_free(g, 0, 0);
    if (r < 0 || nvs >= VS_MAX - 1) return 0;
    cell_ld(g, rn[r], kind, k);
    vpush_reg(r);
    return 1;
}

static int v_stackop(G *g, Prim p)
{
    Item a, b, c;
    int need = p == P_DUP || p == P_DROP ? 1 : p == P_ROT || p == P_MROT ? 3 : p == P_TWODUP || p == P_TWODROP || p == P_SWAP || p == P_OVER || p == P_TUCK || p == P_NIP ? 2 : 0;
    if (!need) return 0;
    materialize(g);
    if (p == P_DROP || p == P_TWODROP || p == P_NIP) {
        int n = p == P_TWODROP ? 2 : 1, i;
        for (i = 0; i < n; i++) {
            if (p == P_NIP) {
                if (nvs >= 2) { vs[nvs - 2] = vs[nvs - 1]; vdrop(); continue; }
                if (nvs == 1) {
                    int f = free_reg(0);
                    if (f >= 0) ins(g, "pop     %s", rn[f]); else { ins(g, "inc     sp"); ins(g, "inc     sp"); }
                    continue;
                }
                if (!fill(g, 2)) return 0;
                vs[nvs - 2] = vs[nvs - 1]; vdrop();
                continue;
            }
            if (nvs) { vdrop(); continue; }
            {
                int f = free_reg(0);
                if (f >= 0) ins(g, "pop     %s", rn[f]); else { ins(g, "inc     sp"); ins(g, "inc     sp"); }
            }
        }
        return 1;
    }
    if (!fill(g, need)) return 0;
    if (nvs + 2 > VS_MAX) return 0;
    switch (p) {
    case P_DUP: vs[nvs] = vs[nvs - 1]; nvs++; break;
    case P_SWAP: a = vs[nvs - 1]; vs[nvs - 1] = vs[nvs - 2]; vs[nvs - 2] = a; break;
    case P_OVER: vs[nvs] = vs[nvs - 2]; nvs++; break;
    case P_TUCK: a = vs[nvs - 2]; b = vs[nvs - 1]; vs[nvs - 2] = b; vs[nvs - 1] = a; vs[nvs] = b; nvs++; break;
    case P_ROT: a = vs[nvs - 3]; b = vs[nvs - 2]; c = vs[nvs - 1]; vs[nvs - 3] = b; vs[nvs - 2] = c; vs[nvs - 1] = a; break;
    case P_MROT: a = vs[nvs - 3]; b = vs[nvs - 2]; c = vs[nvs - 1]; vs[nvs - 3] = c; vs[nvs - 2] = a; vs[nvs - 1] = b; break;
    case P_TWODUP: vs[nvs] = vs[nvs - 2]; vs[nvs + 1] = vs[nvs - 1]; nvs += 2; break;
    default: return 0;
    }
    return 1;
}

static int v_unary(G *g, Prim p)
{
    int r, k;
    if (!fill(g, 1)) return 0;
    if (top(0)->kind == IT_COND) {
        if (p == P_INVERT) { top(0)->cc = inv_cc(top(0)->cc); return 1; }
        materialize(g);
    }
    switch (p) {
    case P_INC: case P_DEC: case P_INC2: case P_DEC2: case P_CELLPLUS: case P_CHARPLUS:
        if (top(0)->kind == IT_CONST) {
            top(0)->v.n = cell_of(top(0)->v.n + (p == P_INC || p == P_CHARPLUS ? 1 : p == P_DEC ? -1 : p == P_DEC2 ? -2 : 2));
            return 1;
        }
        r = own_any(g, 0);
        if (r < 0) return 0;
        inc_dec(g, r, p == P_INC || p == P_CHARPLUS ? 1 : p == P_DEC ? -1 : p == P_DEC2 ? -2 : 2);
        return 1;
    case P_CHARS: case P_ALIGNED: return 1;
    case P_TWOSTAR: case P_CELLS:
        if (!own(g, 0, R_HL)) return 0;
        ins(g, "add     hl, hl");
        return 1;
    case P_TWOSLASH:
        r = own_any(g, 0);
        if (r < 0) return 0;
        ins(g, "sra     %s", rh[r]); ins(g, "rr      %s", rl[r]);
        return 1;
    case P_NEGATE:
        r = own_any(g, 0);
        if (r < 0) return 0;
        ins(g, "xor     a"); ins(g, "sub     %s", rl[r]); ins(g, "ld      %s, a", rl[r]);
        ins(g, "sbc     a, a"); ins(g, "sub     %s", rh[r]); ins(g, "ld      %s, a", rh[r]);
        return 1;
    case P_INVERT:
        r = own_any(g, 0);
        if (r < 0) return 0;
        ins(g, "ld      a, %s", rl[r]); ins(g, "cpl"); ins(g, "ld      %s, a", rl[r]);
        ins(g, "ld      a, %s", rh[r]); ins(g, "cpl"); ins(g, "ld      %s, a", rh[r]);
        return 1;
    case P_ABS:
        r = own_any(g, 0);
        if (r < 0) return 0;
        k = newlab(g);
        ins(g, "bit     7, %s", rh[r]); ins(g, "jr      z, %s__k%d", g->wl, k);
        ins(g, "xor     a"); ins(g, "sub     %s", rl[r]); ins(g, "ld      %s, a", rl[r]);
        ins(g, "sbc     a, a"); ins(g, "sub     %s", rh[r]); ins(g, "ld      %s, a", rh[r]);
        klabel(g, k);
        return 1;
    default:
        return 0;
    }
}

/* n * c with a constant c, without rt_mul. c = m * 2^t with m odd: HL = x, a free register
   holds x, then for each bit of m below its top one: add hl,hl, plus add hl,rr when the bit is
   set; then t more doublings (8 of them as ld h,l / ld l,0). Returns the size in bytes, or 0
   when rt_mul is better: more than 3 additions, more than 16 bytes, or, with --size, more than
   the 6 bytes of the call. A power of two needs no copy. */
static int star_bytes(int c, int size)
{
    int t = 0, m, shifts = 0, adds = 0, bytes;
    c &= 0xFFFF;
    if (c < 2) return 0;
    while (!(c & 1)) { c >>= 1; t++; }
    for (m = c; m > 1; m >>= 1) { shifts++; if (m & 1) adds++; }
    if (adds > 3) return 0;
    bytes = (c > 1 ? 2 : 0) + shifts + adds + (t >= 8 ? 3 + t - 8 : t);
    if (bytes > (size ? 6 : 16)) return 0;
    return bytes;
}

/* n / 2^k, n MOD 2^k, n 2^k /MOD for k = 1..8 take the fast path below; not with --size */
static int div_fast(int c, int size)
{
    int k;
    c &= 0xFFFF;
    for (k = 1; k <= 8; k++) if (c == 1 << k) return !size;
    return 0;
}

static int v_star(G *g)
{
    int n, t = 0, m, b, r = -1;
    if (!fill(g, 2)) return 0;
    if (is_numc(top(1)) && !is_numc(top(0))) { Item it = vs[nvs - 1]; vs[nvs - 1] = vs[nvs - 2]; vs[nvs - 2] = it; }
    if (!is_numc(top(0)) || top(1)->kind == IT_COND) return 0;
    n = cnum(top(0)) & 0xFFFF;
    if (!star_bytes(n, g->p->opt_size)) return 0;
    while (!(n & 1)) { n >>= 1; t++; }
    if (!own(g, 1, R_HL)) return 0;
    if (n > 1) {
        r = get_free(g, 1 << R_HL, 2);
        if (r < 0) return 0;
        ins(g, "ld      %s, h", rh[r]); ins(g, "ld      %s, l", rl[r]);
    }
    vdrop();
    for (b = 15; b >= 0 && !(n >> b & 1); b--) ;
    for (m = b - 1; m >= 0; m--) {
        ins(g, "add     hl, hl");
        if (n >> m & 1) ins(g, "add     hl, %s", rn[r]);
    }
    if (t >= 8) { ins(g, "ld      h, l"); ins(g, "ld      l, 0"); t -= 8; }
    while (t--) ins(g, "add     hl, hl");
    return 1;
}

/* n / 2^k, n MOD 2^k and n 2^k /MOD for k = 1..8, without rt_sdiv. Division is symmetric
   (rounds toward zero), so a negative n gets 2^k-1 added before the arithmetic shift, and its
   remainder, when not zero, is the masked low bits minus 2^k. */
static void div_pow2_quot(G *g, int r, int k)
{
    int m = (1 << k) - 1, j = newlab(g);
    ins(g, "bit     7, %s", rh[r]); ins(g, "jr      z, %s__k%d", g->wl, j);
    ins(g, "ld      a, %s", rl[r]); ins(g, "add     a, %d", m); ins(g, "ld      %s, a", rl[r]);
    ins(g, "jr      nc, %s__k%d", g->wl, j); ins(g, "inc     %s", rh[r]);
    klabel(g, j);
    if (k == 8) {
        ins(g, "ld      %s, %s", rl[r], rh[r]);
        ins(g, "ld      a, %s", rh[r]); ins(g, "rla"); ins(g, "sbc     a, a"); ins(g, "ld      %s, a", rh[r]);
    } else while (k--) { ins(g, "sra     %s", rh[r]); ins(g, "rr      %s", rl[r]); }
}

static void div_pow2_rem(G *g, int r, int k)
{
    int z = newlab(g), e = newlab(g);
    ins(g, "ld      a, %s", rl[r]);
    if (k == 8) ins(g, "or      a");
    else { ins(g, "and     %d", (1 << k) - 1); ins(g, "ld      %s, a", rl[r]); }
    ins(g, "jr      z, %s__k%d", g->wl, z);
    ins(g, "bit     7, %s", rh[r]); ins(g, "jr      z, %s__k%d", g->wl, z);
    if (k < 8) { ins(g, "sub     %d", 1 << k); ins(g, "ld      %s, a", rl[r]); }
    ins(g, "ld      %s, 0FFh", rh[r]); ins(g, "jr      %s__k%d", g->wl, e);
    klabel(g, z);
    ins(g, "ld      %s, 0", rh[r]);
    klabel(g, e);
}

static int v_div(G *g, Prim p)
{
    int n, k, r, q = -1;
    if (!fill(g, 2) || !is_numc(top(0)) || top(1)->kind == IT_COND) return 0;
    n = cnum(top(0)) & 0xFFFF;
    if (!div_fast(n, g->p->opt_size)) return 0;     /* --size: 20 to 50 bytes instead of about 7 */
    for (k = 1; (1 << k) != n; k++) ;
    r = own_any(g, 1);
    if (r < 0) return 0;
    if (p == P_SLMOD) {
        q = get_free(g, 1 << r, 2);
        if (q < 0) return 0;
        r = top(1)->r;                  /* spilling may have moved the stack */
    }
    vdrop();
    if (p == P_SLASH) { div_pow2_quot(g, r, k); return 1; }
    if (p == P_MOD) { div_pow2_rem(g, r, k); return 1; }
    ins(g, "ld      %s, %s", rh[q], rh[r]); ins(g, "ld      %s, %s", rl[q], rl[r]);
    div_pow2_quot(g, q, k);
    div_pow2_rem(g, r, k);
    vpush_reg(q);
    return 1;
}

/* Generic code for these calls rt_sdiv, which changes BC: with BC holding a loop index
 * or a >R value, bc_safe_op() promised the fast path would take them. */
static void bc_generic_check(G *g, Prim p)
{
    Loc l = { NULL, 0, 0 };
    (void)g;
    if (bc_reserved() && (p == P_SLASH || p == P_MOD || p == P_SLMOD))
        diag_fatal(l, "internal: z80 generic multiply or divide with BC reserved");
}

static int v_prim(G *g, Prim p)
{
    /* a pending flag can only be consumed by these; everything else needs a value */
    if (p != P_ZEQ && p != P_ZNE && p != P_INVERT && p != P_DROP) materialize(g);
    /* constant operands (after inlining): fold */
    if (nvs >= 1 && top(0)->kind == IT_CONST) {
        Value r;
        if (nvs >= 2 && top(1)->kind == IT_CONST && fold2(p, top(1)->v, top(0)->v, &r)) {
            vdrop(); vdrop(); vpush_const(r); return 1;
        }
        if (fold1(p, top(0)->v, &r)) { vdrop(); vpush_const(r); return 1; }
    }
    switch (p) {
    case P_DUP: case P_DROP: case P_SWAP: case P_OVER: case P_NIP: case P_TUCK: case P_ROT:
    case P_MROT: case P_TWODUP: case P_TWODROP:
        return v_stackop(g, p);
    case P_PLUS: return v_add(g, 0);
    case P_MINUS: return v_add(g, 1);
    case P_AND: return v_logic(g, "and", p);
    case P_OR: return v_logic(g, "or", p);
    case P_XOR: return v_logic(g, "xor", p);
    case P_STAR: return v_star(g);
    case P_SLASH: case P_MOD: case P_SLMOD: return v_div(g, p);
    case P_EQ: case P_NE: case P_LT: case P_GT: case P_ULT: case P_UGT: case P_ZEQ: case P_ZNE: case P_ZLT:
        return v_compare(g, p);
    case P_DZEQ:
        materialize(g);
        if (!fill(g, 2) || top(0)->kind != IT_REG || top(1)->kind != IT_REG) return 0;
        ins(g, "ld      a, %s", rh[top(0)->r]); ins(g, "or      %s", rl[top(0)->r]);
        ins(g, "or      %s", rh[top(1)->r]); ins(g, "or      %s", rl[top(1)->r]);
        vdrop(); vdrop();
        vpush_cond("z");
        return 1;
    case P_INC: case P_DEC: case P_INC2: case P_DEC2: case P_CELLPLUS: case P_CHARPLUS: case P_CHARS:
    case P_ALIGNED: case P_TWOSTAR: case P_CELLS: case P_TWOSLASH: case P_NEGATE: case P_INVERT: case P_ABS:
        return v_unary(g, p);
    case P_FETCH: return v_fetch(g, 0);
    case P_CFETCH: return v_fetch(g, 1);
    case P_STORE: return v_store(g, 0);
    case P_CSTORE: return v_store(g, 1);
    case P_PSTORE: return v_plus_store(g);
    case P_EMIT: return v_emit(g);
    case P_TYPE: return v_type(g);
    case P_CR: case P_SPACE: case P_PAGE:
        materialize(g);
        ins(g, "ld      a, %s", p == P_CR ? "0Ah" : p == P_SPACE ? "' '" : "0Ch");
        ins(g, "call    rt_emit");
        return 1;
    case P_PAD: case P_TIB:
        materialize(g);
        if (nvs >= VS_MAX - 1) return 0;
        vpush_const(val_num(p == P_PAD ? g->p->plat->pad : g->p->plat->tib));
        return 1;
    case P_BASE:
        materialize(g);
        if (nvs >= VS_MAX - 1) return 0;
        vpush_const(val_addr(sym_rt(g->p, "rt_base"), 0));
        return 1;
    default:
        return 0;
    }
}

/* ---------------------------------------------------------------- words */

static void source_comment(G *g, Loc loc)
{
    char line[200];
    if (!g->p->comments) return;
    if (!loc.file || (loc.file == g->last_file && loc.line == g->last_line)) return;
    g->last_file = loc.file;
    g->last_line = loc.line;
    if (src_line(loc.file, loc.line, line, sizeof line)) {
        char *c;
        for (c = line; *c; c++) if ((unsigned char)*c < 32) *c = ' ';
        buf_printf(g->out, "; %d  %s\n", loc.line, line);
    }
}

/* ---- --comments code: the Forth words behind each code snippet ----
 * Each IR op contributes the source text of its token (with the argument of a parsing
 * word, and any words folded into it). Consecutive ops on one line merge into one span.
 * The spans are printed as a comment above the next code the back end emits, so words
 * that produce no code by themselves (a literal waiting in the virtual stack) are shown
 * with the code that finally uses them. */
typedef struct { const char *file; int line, s, e; } Span;   /* columns: 1-based, e exclusive */
static VEC(Span) pend;
static Span last_note;                      /* the last single span printed */

static int tok_end(const char *t, int c)        /* c: 0-based start; returns 0-based end */
{
    int n = (int)strlen(t);
    while (c < n && t[c] != ' ' && t[c] != '\t') c++;
    return c;
}

static int skip_ws(const char *t, int c)
{
    while (t[c] == ' ' || t[c] == '\t') c++;
    return c;
}

/* end of the token at 0-based column c, including what a parsing word consumes */
static int word_end(const char *t, int c)
{
    static const char *next_tok[] = { "'", "[']", "TO", "+TO", "IS", "ACTION-OF", "[CHAR]", "CHAR",
                                      "POSTPONE", "[COMPILE]", NULL };
    static const char *quoted[] = { ".\"", "S\"", "C\"", "ABORT\"", NULL };
    int e = tok_end(t, c), i;
    char w[16];
    if (e - c >= (int)sizeof w) return e;
    for (i = 0; i < e - c; i++) w[i] = (char)toupper((unsigned char)t[c + i]);
    w[e - c] = 0;
    for (i = 0; quoted[i]; i++)
        if (!strcmp(w, quoted[i])) {
            const char *q = strchr(t + e + (t[e] ? 1 : 0), '"');
            return q ? (int)(q - t) + 1 : (int)strlen(t);
        }
    for (i = 0; next_tok[i]; i++)
        if (!strcmp(w, next_tok[i]) && t[e]) return tok_end(t, skip_ws(t, e));
    return e;
}

static void code_note(G *g, Ir *x)
{
    char t[256];
    int s0, e0, last;
    Span *sp;
    if (g->p->comments < 2 || !x->loc.file || x->loc.col < 1 || x->op == I_NOP) return;
    if (!src_line_raw(x->loc.file, x->loc.line, t, sizeof t) || x->loc.col > (int)strlen(t)) return;
    s0 = x->loc.col;
    last = x->ecol > x->loc.col ? x->ecol : x->loc.col;
    if (last > (int)strlen(t)) last = (int)strlen(t);
    e0 = word_end(t, last - 1) + 1;
    sp = pend.n ? &pend.a[pend.n - 1] : NULL;
    if (sp && sp->file == x->loc.file && sp->line == x->loc.line && s0 >= sp->s) {
        if (e0 > sp->e) sp->e = e0;
        return;
    }
    {
        Span n;
        n.file = x->loc.file; n.line = x->loc.line; n.s = s0; n.e = e0;
        VEC_PUSH(pend, n);
    }
}

/* print the pending Forth spans as one comment line */
static void code_note_flush(Buf *out)
{
    int i, first = 1;
    if (!pend.n) return;
    if (pend.n == 1) {                      /* same words as the comment just above: no repeat */
        Span *a = &pend.a[0];
        if (a->file == last_note.file && a->line == last_note.line && a->s == last_note.s && a->e == last_note.e) {
            pend.n = 0;
            return;
        }
        last_note = *a;
    } else last_note.file = NULL;
    {   /* test runners (Sharp-PC-G850VS/tools/runex.py) read "; @word" as a test directive: never start the text with @word */
        char t[256];
        Span *sp = &pend.a[0];
        int at = src_line_raw(sp->file, sp->line, t, sizeof t) && sp->s - 1 < (int)strlen(t)
                 && t[sp->s - 1] == '@' && (isalnum((unsigned char)t[sp->s]) || t[sp->s] == '_');
        buf_puts(out, at ? ";;      " : ";       ");
    }
    for (i = 0; i < pend.n; i++) {
        char t[256];
        Span *sp = &pend.a[i];
        int k;
        if (!src_line_raw(sp->file, sp->line, t, sizeof t)) continue;
        if (sp->e - 1 > (int)strlen(t)) sp->e = (int)strlen(t) + 1;
        if (!first) buf_puts(out, "  |  ");
        first = 0;
        for (k = sp->s - 1; k < sp->e - 1; k++) buf_putc(out, (unsigned char)t[k] < 32 ? ' ' : t[k]);
    }
    buf_putc(out, '\n');
    pend.n = 0;
}

static const char *base_name(const char *path)
{
    const char *s = path, *p;
    for (p = path; *p; p++) if (*p == '/' || *p == '\\') s = p + 1;
    return s;
}

#define MARK_EXIT "\001EXIT"
#define MARK_TAIL "\001TAIL "

static void to_label(G *g, int L);

/* Move the top item into BC (loop index, >R value); other items in BC move away first. */
static void to_bc(G *g)
{
    Item *t;
    int i, others = 0;
    materialize(g);
    if (!fill(g, 1)) { flush(g); }
    for (i = 0; i < nvs - 1; i++) if (vs[i].kind == IT_REG && vs[i].r == R_BC) others = 1;
    if (others) {
        int f = get_free(g, 1 << R_BC, 2);
        if (f < 0) { flush(g); }            /* everything in HL and memory now */
        else {
            ins(g, "ld      %s, b", rh[f]); ins(g, "ld      %s, c", rl[f]);
            for (i = 0; i < nvs - 1; i++) if (vs[i].kind == IT_REG && vs[i].r == R_BC) vs[i].r = f;
        }
    }
    t = top(0);
    if (t->kind == IT_CONST) ins(g, "ld      bc, %s", val_expr(g, t->v));
    else if (t->r != R_BC) { ins(g, "ld      b, %s", rh[t->r]); ins(g, "ld      c, %s", rl[t->r]); }
    vdrop();
}

/* Push a copy of BC (I, R@, R>) on the virtual stack. */
static void copy_from_bc(G *g)
{
    int f;
    materialize(g);
    f = get_free(g, 0, 0);
    if (f < 0 || nvs >= VS_MAX - 1) { flush(g); ins(g, "push    hl"); ins(g, "ld      h, b"); ins(g, "ld      l, c"); return; }
    ins(g, "ld      %s, b", rh[f]); ins(g, "ld      %s, c", rl[f]);
    vpush_reg(f);
}

/* DO / ?DO of a loop that does not read I: BC = limit - index, counted down to 0.
 * Returns 0 (nothing emitted) when the operands do not allow it. */
static int gen_countdown_do(G *g, Ir *x, LoopInfo *li)
{
    Item *lim = top(1), *idx = top(0);
    int i, others = 0;
    if (lim->kind == IT_CONST && idx->kind == IT_CONST && x->b && !((lim->v.n - idx->v.n) & 0xFFFF))
        return 0;                                   /* ?DO that never runs: the general code */
    /* move items below the two operands out of BC */
    for (i = 0; i < nvs - 2; i++) if (vs[i].kind == IT_REG && vs[i].r == R_BC) others = 1;
    if (others) {
        int f = get_free(g, (1 << R_BC) | (lim->kind == IT_REG ? 1 << lim->r : 0) | (idx->kind == IT_REG ? 1 << idx->r : 0), 3);
        lim = top(1); idx = top(0);                 /* spilling shifts the items */
        for (others = 0, i = 0; i < nvs - 2; i++) if (vs[i].kind == IT_REG && vs[i].r == R_BC) others = 1;
        if (others) {
            if (f < 0) return 0;
            ins(g, "ld      %s, b", rh[f]); ins(g, "ld      %s, c", rl[f]);
            for (i = 0; i < nvs - 2; i++) if (vs[i].kind == IT_REG && vs[i].r == R_BC) vs[i].r = f;
        }
    }
    if (lim->kind == IT_CONST && idx->kind == IT_CONST) {
        int n = (lim->v.n - idx->v.n) & 0xFFFF;
        vdrop(); vdrop();
        if (n >= 1 && n <= 256) { li->b_only = 1; ins(g, "ld      b, %d", n & 255); }
        else ins(g, "ld      bc, %d", n);
        reserved |= 1 << R_BC;
        return 1;
    }
    /* BC = lim - idx, byte by byte (each source byte is read before it is overwritten) */
    if (idx->kind == IT_CONST && !(idx->v.n & 0xFFFF)) {          /* from 0: the count is the limit */
        if (lim->r != R_BC) { ins(g, "ld      b, %s", rh[lim->r]); ins(g, "ld      c, %s", rl[lim->r]); }
    } else {
    if (lim->kind == IT_CONST) ins(g, "ld      a, %d", lim->v.n & 255); else ins(g, "ld      a, %s", rl[lim->r]);
    if (idx->kind == IT_CONST) ins(g, "sub     %d", idx->v.n & 255); else ins(g, "sub     %s", rl[idx->r]);
    ins(g, "ld      c, a");
    if (lim->kind == IT_CONST) ins(g, "ld      a, %d", (lim->v.n >> 8) & 255);
    else ins(g, "ld      a, %s", lim->r == R_BC ? "b" : rh[lim->r]);
    if (idx->kind == IT_CONST) ins(g, "sbc     a, %d", (idx->v.n >> 8) & 255);
    else ins(g, "sbc     a, %s", rh[idx->r]);
    ins(g, "ld      b, a");
    }
    vdrop(); vdrop();
    reserved |= 1 << R_BC;
    if (x->b) { to_label(g, x->c); ins(g, "ld      a, b"); ins(g, "or      c"); ins(g, "jp      z, %s__%d", g->wl, x->c); }
    return 1;
}

static int skip_ops;                        /* IR ops after the current one that gen_ir consumed */

/* CALL w ; EXIT can become a jump: not with a return-stack frame to free, and in a C_KEEP
 * word only when the return address is on top then (w leaves the depth unchanged). */
static int tail_ok(G *g, Def *d, int i)
{
    Word *w;
    if (i + 1 >= d->code.n || d->code.a[i].op != I_CALL || d->code.a[i + 1].op != I_EXIT) return 0;
    if (g->cls == C_RSTACK) return 0;
    w = d->code.a[i].w;
    if (g->cls == C_KEEP) return stack_effect_known(w) && w->fx_net == 0;
    return 1;
}

/* ---- stack layouts at labels ----
 * Every label has one layout, fixed by whichever reaches it first (falling into it or a
 * branch to it): k = 0 (the whole stack in memory, HL free), k = 1 (TOS in HL) or k = 2
 * (TOS in HL, the next item in DE), the rest in memory. A first path with nothing in
 * registers keeps k = 0. Loop starts in lay_zero (the body never uses the items that were
 * on the stack when the loop began, and makes no call) use k = 0, so that the loop has
 * all registers: the item in HL is pushed once before the loop instead of being moved
 * around on every iteration. Every other path is made to match before it reaches the label. The moves
 * use ld / ex / push / pop only, so the flags of a conditional branch survive.
 * Labels in lay_force1 always use k = 1: the loop labels of +LOOP, and loop starts
 * whose body calls a word (k = 2 would cost a push and pop of DE on every iteration). */
typedef struct { int set, k; } Layout;
static Layout *lay;
static char *lay_force1;
static char *lay_loop;                      /* loop starts (reached again by a backward branch) */
static char *lay_zero;                      /* loop starts whose body leaves the stack below alone: k = 0 */
static char *lay_one;                       /* loop starts whose body uses only the TOS below: k = 1 */
static int dead;                            /* the code here cannot be reached by falling through */

static void conform_k(G *g, int k)
{
    Loc l = { NULL, 0, 0 };
    materialize(g);
    while (nvs > k) spill_bottom(g);
    if (!fill(g, k)) diag_fatal(l, "internal: z80 layout fill");
    if (k >= 2 && !to_reg(g, 1, R_DE)) diag_fatal(l, "internal: z80 layout DE");
    if (k >= 1 && !to_reg(g, 0, R_HL)) diag_fatal(l, "internal: z80 layout HL");
    if ((k >= 1 && (top(0)->kind != IT_REG || top(0)->r != R_HL))
        || (k >= 2 && (top(1)->kind != IT_REG || top(1)->r != R_DE)))
        diag_fatal(l, "internal: z80 layout mismatch");
}

/* Make the virtual stack match label L (fixing its layout if this is the first path). */
static void to_label(G *g, int L)
{
    if (!lay[L].set) {
        materialize(g);
        lay[L].set = 1;
        lay[L].k = lay_force1[L] || lay_one[L] ? 1 : lay_zero[L] ? 0 : (lay_loop[L] || nvs >= 2) ? 2 : nvs;
    }
    conform_k(g, lay[L].k);
}

/* Falling into label L after an unconditional jump: take its layout as it is. */
static void adopt_label(int L)
{
    if (!lay[L].set) { lay[L].set = 1; lay[L].k = 1; }
    nvs = 0;
    if (lay[L].k >= 2) vpush_reg(R_DE);
    if (lay[L].k >= 1) vpush_reg(R_HL);
}

/* C@ followed by a byte test: the byte goes to A and is compared there, the result stays
 * in the flags. Handles  C@ n = / <> / < / > / U< / U>  (0 <= n <= 255),  C@ 0= / 0<>,
 * and C@ IF. Returns 1 when done (skip_ops set). */
static int v_cfetch_test(G *g, Def *d, int i)
{
    Ir *n1 = i + 1 < d->code.n ? &d->code.a[i + 1] : NULL, *n2 = i + 2 < d->code.n ? &d->code.a[i + 2] : NULL;
    const char *cc = NULL, *ins_cmp = NULL;
    int k = 0, used = 0;
    Item *t;
    if (!n1) return 0;
    if (n1->op == I_LIT && !n1->v.sym && n2 && n2->op == I_PRIM) {
        k = cell_of(n1->v.n);
        if (k >= 0 && k <= 255) {
            used = 2;
            switch (n2->a) {
            case P_EQ: cc = "z"; ins_cmp = "cp"; break;
            case P_NE: cc = "nz"; ins_cmp = "cp"; break;
            case P_LT: case P_ULT: cc = "c"; ins_cmp = "cp"; break;            /* both 0..255 */
            case P_GT: case P_UGT: if (k < 255) { cc = "nc"; ins_cmp = "cp"; k++; } break;
            default: break;
            }
        }
    } else if (n1->op == I_PRIM && (n1->a == P_ZEQ || n1->a == P_ZNE)) {
        used = 1; cc = n1->a == P_ZEQ ? "z" : "nz"; ins_cmp = "or";
    } else if (n1->op == I_0BRANCH) {
        used = 0; cc = "nz"; ins_cmp = "or";
    }
    if (!cc) return 0;
    materialize(g);
    if (!fill(g, 1)) return 0;
    t = top(0);
    if (t->kind == IT_CONST) ins(g, "ld      a, (%s)", val_expr(g, t->v));
    else ins(g, "ld      a, (%s)", rn[t->r]);
    vdrop();
    if (!strcmp(ins_cmp, "or")) ins(g, "or      a"); else cp_byte(g, k);
    vpush_cond(cc);
    skip_ops = used;
    return 1;
}

/* Strength reduction of DO loops. At position j (an I_LOOPI), is I used as an address
 * base + I*scale, with a constant base: "base I [CELLS|2*] +" or "I [CELLS|2*] base +"?
 * Returns 0 if not; else 1 (base after I) or 2 (base before I), with the base, the scale and
 * the number of ops after j that the pattern uses. */
static int ptr_use(Def *d, int j, Value *base, int *scale, int *used)
{
    Ir *c = d->code.a;
    int n = d->code.n, k = j + 1, s = 1;
    if (k < n && c[k].op == I_PRIM && (c[k].a == P_CELLS || c[k].a == P_TWOSTAR)) { s = 2; k++; }
    if (k + 1 < n && c[k].op == I_LIT && c[k + 1].op == I_PRIM && c[k + 1].a == P_PLUS) {
        if (base) *base = c[k].v;
        if (scale) *scale = s;
        if (used) *used = k + 1 - j;
        return 1;
    }
    if (j > 0 && c[j - 1].op == I_LIT && k < n && c[k].op == I_PRIM && c[k].a == P_PLUS) {
        if (base) *base = c[j - 1].v;
        if (scale) *scale = s;
        if (used) *used = k - j;
        return 2;
    }
    return 0;
}

/* The loop at i (index in BC, I read) can run on base + I*scale when every I has that form,
 * with the same base and scale. */
static void ptr_loop(Def *d, int i, LoopInfo *li)
{
    int id = d->code.a[i].a, j, uses = 0;
    for (j = i + 1; j < d->code.n; j++) {
        Ir *x = &d->code.a[j];
        Value b; int s, u;
        if (x->op == I_LOOP && x->a == id) break;
        if (x->op != I_LOOPI || x->a != id) continue;
        if (!ptr_use(d, j, &b, &s, &u)) return;
        if (uses && (s != li->scale || b.n != li->base.n || b.sym != li->base.sym)) return;
        li->base = b; li->scale = s;
        uses++;
    }
    li->ptr = uses > 0;
}

/* A primitive on the virtual stack, or its generic code. */
static void v_or_gen(G *g, Prim p, Loc loc)
{
    if (!v_prim(g, p)) {
        bc_generic_check(g, p);
        flush(g);
        gen_prim(g, p, loc);
        nvs = 0;
        vpush_reg(R_HL);
    }
}

static void gen_ir(G *g, Def *d, int i)
{
    Ir *x = &d->code.a[i];
    skip_ops = 0;
    switch (x->op) {
    case I_LIT:
        materialize(g);
        if (nvs >= VS_MAX - 1) spill_bottom(g);
        vpush_const(x->v);
        break;
    case I_SLIT:
        materialize(g);
        while (nvs >= VS_MAX - 2) spill_bottom(g);
        vpush_const(x->v);
        vpush_const(val_num(x->b));
        break;
    case I_PRIM:
        if (x->a == P_CFETCH && v_cfetch_test(g, d, i)) break;
        if ((x->a == P_OR || x->a == P_AND) && i + 1 < d->code.n && d->code.a[i + 1].op == I_0BRANCH
            && (v_flag_branch(g, d, i, (Prim)x->a) || v_logic_test(g, (Prim)x->a))) break;
        if (x->a == P_ZEQ && i + 1 < d->code.n && d->code.a[i + 1].op == I_0BRANCH && nvs && top(0)->kind == IT_COND) {
            top(0)->cc = inv_cc(top(0)->cc);
            break;
        }
        if (!v_prim(g, (Prim)x->a)) {
            bc_generic_check(g, (Prim)x->a);
            flush(g);
            gen_prim(g, (Prim)x->a, x->loc);
            nvs = 0;
            vpush_reg(R_HL);
        }
        break;
    case I_CALL:
        flush(g);
        if (tail_ok(g, d, i)) {
            buf_printf(g->out, MARK_TAIL "%s\n", word_label(g, x->w));
            dead = 1;
        } else ins(g, "call    %s", word_label(g, x->w));
        nvs = 0;
        vpush_reg(R_HL);
        break;
    case I_LABEL:
        if (dead) adopt_label(x->a); else to_label(g, x->a);
        dead = 0;
        lab(g, "%s__%d", g->wl, x->a);
        break;
    case I_BRANCH:
        to_label(g, x->a);
        ins(g, "jp      %s__%d", g->wl, x->a);
        dead = 1;
        break;
    case I_0BRANCH: {
        const char *cc = "z";
        if (!fill(g, 1)) { flush(g); }
        if (top(0)->kind == IT_COND) { cc = inv_cc(top(0)->cc); vdrop(); }
        else if (top(0)->kind == IT_CONST) {
            int zero = !top(0)->v.sym && !top(0)->v.n;
            vdrop();
            if (zero) { to_label(g, x->a); ins(g, "jp      %s__%d", g->wl, x->a); dead = 1; }
            break;
        } else if (!v_test_zero(g)) { flush(g); v_test_zero(g); }
        to_label(g, x->a);
        ins(g, "jp      %s, %s__%d", cc, g->wl, x->a);
        break;
    }
    case I_DO: {
        LoopInfo *li = &loops[x->a];
        Item *lim, *idx;
        int jump = 0;
        li->lim_const = 0;
        materialize(g);
        if (li->ptr) {                          /* limit index -> base+limit*s base+index*s */
            int k;
            for (k = 0; k < 2; k++) {
                if (li->scale == 2) v_or_gen(g, P_TWOSTAR, x->loc);
                if (nvs >= VS_MAX - 1) spill_bottom(g);
                vpush_const(li->base);
                v_or_gen(g, P_PLUS, x->loc);
                v_or_gen(g, P_SWAP, x->loc);
            }
        }
        if (!fill(g, 2) || (x->b && !(li->ptr && li->in_bc) && top(0)->kind == IT_CONST && top(0)->v.sym)
            || (x->b && !(li->ptr && li->in_bc) && top(1)->kind == IT_CONST && top(1)->v.sym)
            || (x->b && top(0)->kind == IT_CONST && top(1)->kind == IT_CONST && top(0)->v.sym != top(1)->v.sym)) {
            li->in_bc = li->countdown = 0;
            flush(g);
            ins(g, "pop     de");
            if (x->b) { ins(g, "or      a"); ins(g, "sbc     hl, de"); ins(g, "add     hl, de"); }
            cell_st(g, "hl", CELL_IDX, x->a);
            cell_st(g, "de", CELL_LIM, x->a);
            ins(g, "pop     hl");
            if (x->b) { to_label(g, x->c); ins(g, "jp      z, %s__%d", g->wl, x->c); }
            break;
        }
        lim = top(1); idx = top(0);
        if (li->countdown && !(lim->kind == IT_CONST && lim->v.sym) && !(idx->kind == IT_CONST && idx->v.sym)
            && (lim->kind != IT_CONST || idx->kind != IT_CONST || is_numc(lim))) {
            if (gen_countdown_do(g, x, li)) break;
        }
        li->countdown = 0;
        lim = top(1); idx = top(0);                 /* the attempt may have spilled items */
        if (x->b) {                                     /* ?DO: Z = (index == limit) */
            if (lim->kind == IT_CONST && idx->kind == IT_CONST) {   /* numbers, or addresses in one area */
                if (((lim->v.n - idx->v.n) & 0xFFFF) == 0) {
                    vdrop(); vdrop();
                    to_label(g, x->c);
                    ins(g, "jp      %s__%d", g->wl, x->c);
                    dead = 1;
                    break;
                }
            } else {
                Item *rg = lim->kind == IT_REG ? lim : idx, *o = rg == lim ? idx : lim;
                int k = newlab(g);
                jump = 1;
                if (o->kind == IT_CONST && !o->v.sym && (o->v.n & 0xFFFF) == 0) {
                    ins(g, "ld      a, %s", rh[rg->r]);
                    ins(g, "or      %s", rl[rg->r]);
                } else {
                    ins(g, "ld      a, %s", rl[rg->r]);
                    if (o->kind == IT_REG) ins(g, "cp      %s", rl[o->r]);
                    else if (o->v.sym) ins(g, "cp      (%s) & 255", val_expr(g, o->v));
                    else cp_byte(g, o->v.n);
                    ins(g, "jr      nz, %s__k%d", g->wl, k);
                    ins(g, "ld      a, %s", rh[rg->r]);
                    if (o->kind == IT_REG) ins(g, "cp      %s", rh[o->r]);
                    else if (o->v.sym) ins(g, "cp      (%s) >> 8", val_expr(g, o->v));
                    else cp_byte(g, o->v.n >> 8);
                    klabel(g, k);
                }
            }
        }
        if (is_numc(lim) || (li->ptr && li->in_bc && lim->kind == IT_CONST)) { li->lim_const = 1; li->lim = lim->v; }
        if (li->in_bc) {
            /* the index goes to BC; other items using BC move away first */
            Item *t = top(0);
            int i2, others = 0;
            for (i2 = 0; i2 < nvs - 1; i2++) if (vs[i2].kind == IT_REG && vs[i2].r == R_BC) others = 1;
            if (others) {
                int f = get_free(g, 1 << R_BC, 2);
                if (f < 0) { li->in_bc = 0; goto memory_index; }
                ins(g, "ld      %s, b", rh[f]); ins(g, "ld      %s, c", rl[f]);
                for (i2 = 0; i2 < nvs - 1; i2++) if (vs[i2].kind == IT_REG && vs[i2].r == R_BC) vs[i2].r = f;
                t = top(0);
            }
            if (t->kind == IT_CONST) ins(g, "ld      bc, %s", val_expr(g, t->v));
            else if (t->r != R_BC) { ins(g, "ld      b, %s", rh[t->r]); ins(g, "ld      c, %s", rl[t->r]); }
            vdrop();
        } else {
memory_index:
            if (!v_cell_store(g, CELL_IDX, x->a)) { flush(g); ins(g, "; internal: DO"); break; }
        }
        if (li->lim_const) vdrop();
        else if (!v_cell_store(g, CELL_LIM, x->a)) { flush(g); break; }
        if (li->in_bc) reserved |= 1 << R_BC;
        if (jump) { to_label(g, x->c); ins(g, "jp      z, %s__%d", g->wl, x->c); }
        break;
    }
    case I_LOOP: {
        LoopInfo *li = &loops[x->a];
        to_label(g, x->b);                  /* the loop code below uses only A and BC */
        if (li->countdown) {
            if (li->b_only) ins(g, "dec     b");
            else { ins(g, "dec     bc"); ins(g, "ld      a, b"); ins(g, "or      c"); }
            ins(g, "jp      nz, %s__%d", g->wl, x->b);
            reserved &= ~(1 << R_BC);
            break;
        }
        if (li->in_bc) {
            ins(g, "inc     bc");
            if (li->ptr && li->scale == 2) ins(g, "inc     bc");
            if (li->lim_const && li->lim.sym) {     /* an address: its bytes as assembler expressions */
                const char *e = val_expr(g, li->lim);
                ins(g, "ld      a, c"); ins(g, "cp      (%s) & 255", e); ins(g, "jp      nz, %s__%d", g->wl, x->b);
                e = val_expr(g, li->lim);
                ins(g, "ld      a, b"); ins(g, "cp      (%s) >> 8", e); ins(g, "jp      nz, %s__%d", g->wl, x->b);
            } else if (li->lim_const) {
                int n = li->lim.n & 0xFFFF;
                ins(g, "ld      a, c"); cp_byte(g, n); ins(g, "jp      nz, %s__%d", g->wl, x->b);
                ins(g, "ld      a, b"); cp_byte(g, n >> 8); ins(g, "jp      nz, %s__%d", g->wl, x->b);
            } else if (g->cls == C_RSTACK) {
                int o = cell_off(g, CELL_LIM, x->a);
                ins(g, "ld      ix, (rt_rp)");
                ins(g, "ld      a, (ix+%d)", o); ins(g, "cp      c"); ins(g, "jp      nz, %s__%d", g->wl, x->b);
                ins(g, "ld      a, (ix+%d)", o + 1); ins(g, "cp      b"); ins(g, "jp      nz, %s__%d", g->wl, x->b);
            } else {
                const char *ln = cell_name(g, CELL_LIM, x->a);
                ins(g, "ld      a, (%s)", ln); ins(g, "cp      c"); ins(g, "jp      nz, %s__%d", g->wl, x->b);
                ins(g, "ld      a, (%s+1)", ln); ins(g, "cp      b"); ins(g, "jp      nz, %s__%d", g->wl, x->b);
            }
            reserved &= ~(1 << R_BC);
            break;
        }
        cell_ld(g, "bc", CELL_IDX, x->a);
        ins(g, "inc     bc");
        if (li->ptr && li->scale == 2) ins(g, "inc     bc");
        cell_st(g, "bc", CELL_IDX, x->a);
        if (li->lim_const) {
            int n = li->lim.n & 0xFFFF;
            ins(g, "ld      a, c"); cp_byte(g, n); ins(g, "jp      nz, %s__%d", g->wl, x->b);
            ins(g, "ld      a, b"); cp_byte(g, n >> 8); ins(g, "jp      nz, %s__%d", g->wl, x->b);
        } else if (g->cls == C_RSTACK) {
            int o = cell_off(g, CELL_LIM, x->a);
            ins(g, "ld      ix, (rt_rp)");
            ins(g, "ld      a, (ix+%d)", o); ins(g, "cp      c"); ins(g, "jp      nz, %s__%d", g->wl, x->b);
            ins(g, "ld      a, (ix+%d)", o + 1); ins(g, "cp      b"); ins(g, "jp      nz, %s__%d", g->wl, x->b);
        } else {
            const char *ln = cell_name(g, CELL_LIM, x->a);
            ins(g, "ld      a, (%s)", ln); ins(g, "cp      c"); ins(g, "jp      nz, %s__%d", g->wl, x->b);
            ins(g, "ld      a, (%s+1)", ln); ins(g, "cp      b"); ins(g, "jp      nz, %s__%d", g->wl, x->b);
        }
        break;
    }
    case I_PLOOP: {
        LoopInfo *li = &loops[x->a];
        flush(g);
        ins(g, "ex      de, hl");                                       /* DE = step, TOS at (SP) */
        cell_ld(g, "hl", CELL_IDX, x->a);
        if (li->lim_const) ins(g, "ld      bc, %s", val_expr(g, li->lim)); else cell_ld(g, "bc", CELL_LIM, x->a);
        ins(g, "or      a"); ins(g, "sbc     hl, bc");                  /* index - limit */
        ins(g, "ld      a, h"); ins(g, "xor     80h"); ins(g, "ld      h, a");   /* biased; CF = 0 */
        ins(g, "adc     hl, de");                                       /* V: the boundary was crossed */
        ins(g, "push    af");
        ins(g, "add     hl, bc");
        ins(g, "ld      a, h"); ins(g, "xor     80h"); ins(g, "ld      h, a");   /* new index */
        cell_st(g, "hl", CELL_IDX, x->a);
        ins(g, "pop     af"); ins(g, "pop     hl");
        ins(g, "jp      po, %s__%d", g->wl, x->b);
        break;
    }
    case I_LEAVE: to_label(g, x->c); ins(g, "jp      %s__%d", g->wl, x->c); dead = 1; break;
    case I_UNLOOP: case I_NOP: break;
    case I_LOOPI: {
        int used = 0;
        if (loops[x->a].ptr) {                  /* base I CELLS +  or  I CELLS base +: the pointer itself */
            int pre = ptr_use(d, i, NULL, NULL, &used);
            if (pre == 2) vdrop();              /* "base I ...": the base, pushed by the LIT just before */
        }
        if (loops[x->a].in_bc) copy_from_bc(g);
        else if (!v_cell_load(g, CELL_IDX, x->a)) { flush(g); ins(g, "push    hl"); cell_ld(g, "hl", CELL_IDX, x->a); }
        skip_ops = used;
        break;
    }
    case I_RPUSH:
        if (rbc && rbc[i]) { to_bc(g); reserved |= 1 << R_BC; break; }
        if (!v_cell_store(g, CELL_SLOT, x->a)) { flush(g); cell_st(g, "hl", CELL_SLOT, x->a); ins(g, "pop     hl"); }
        break;
    case I_RPOP: case I_RFETCH:
        if (rbc && rbc[i]) {
            copy_from_bc(g);
            if (rbc[i] == 2) reserved &= ~(1 << R_BC);
            break;
        }
        if (!v_cell_load(g, CELL_SLOT, x->a)) { flush(g); ins(g, "push    hl"); cell_ld(g, "hl", CELL_SLOT, x->a); }
        break;
    case I_EXIT:
        flush(g);
        buf_puts(g->out, MARK_EXIT "\n");
        dead = 1;
        break;
    case I_BREAK:
        materialize(g);
        {   /* the machine's BREAK test (platform.c) */
            const char *const *l;
            for (l = g->p->plat->brk; *l; l++) { buf_puts(g->out, *l); buf_putc(g->out, '\n'); }
        }
        break;
    default:
        diag_error(x->loc, "internal: IR op %s in compiled code", ir_opname(x->op));
        break;
    }
}

/* ---------------------------------------------------------------- word assembly */

static int has_sp(const char *t)
{
    const char *p = t;
    while ((p = strstr(p, "sp")) != NULL) {
        int before = p > t && (isalnum((unsigned char)p[-1]) || p[-1] == '_');
        int after = isalnum((unsigned char)p[2]) || p[2] == '_';
        if (!before && !after) return 1;
        p += 2;
    }
    return 0;
}

/* The routines that take their operands off the data stack themselves (the --size floating-
 * point stubs, fop2.asm and fop_*.asm): a word that calls one uses SP, so it cannot be a leaf,
 * whose return address would be taken as an operand. */
static int rt_pops(const char *t)
{
    static const char *r[] = { "rt_fplus", "rt_fminus", "rt_fstar", "rt_fslash", "rt_ftrunc", "rt_floor",
                               "rt_fround", "rt_dtof", "rt_ftod" };
    size_t i;
    if (strncmp(t, "call", 4)) return 0;
    t += 4;
    while (*t == ' ' || *t == '\t') t++;
    for (i = 0; i < sizeof r / sizeof *r; i++) {
        size_t n = strlen(r[i]);
        if (!strncmp(t, r[i], n) && !(isalnum((unsigned char)t[n]) || t[n] == '_')) return 1;
    }
    return 0;
}

/* Does the body use the data stack (SP) or call Forth words? */
static void scan_body(const char *body, int *uses_sp, int *calls)
{
    const char *p = body;
    *uses_sp = *calls = 0;
    while (*p) {
        const char *e = strchr(p, '\n');
        char line[256];
        size_t n = e ? (size_t)(e - p) : strlen(p);
        if (n >= sizeof line) n = sizeof line - 1;
        memcpy(line, p, n);
        line[n] = 0;
        if (line[0] == ' ') {
            const char *t = line;
            while (*t == ' ') t++;
            if (!strncmp(t, "push", 4) || !strncmp(t, "pop", 3) || has_sp(t) || rt_pops(t)) *uses_sp = 1;
            if (!strncmp(t, "call    w_", 10) || strstr(t, "rt_exec_de") || strstr(t, "rt_catch")) *calls = 1;
            if (!strncmp(t, "call", 4) && strstr(t, "w_")) *calls = 1;
        }
        p = e ? e + 1 : p + n;
    }
}

/* Expand the EXIT / TAIL markers for the chosen class. */
static void expand_body(G *g, const char *body, Buf *out)
{
    const char *p = body;
    Buf *saved = g->out;
    g->out = out;
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        if (!strncmp(p, MARK_EXIT, strlen(MARK_EXIT))) epilogue(g);
        else if (!strncmp(p, MARK_TAIL, strlen(MARK_TAIL))) {
            char t[200];
            size_t k = n - strlen(MARK_TAIL);
            memcpy(t, p + strlen(MARK_TAIL), k);
            t[k] = 0;
            if (g->cls == C_LEAF || g->cls == C_KEEP) ins(g, "jp      %s", t);
            else if (g->cls == C_IX) { ins(g, "push    ix"); ins(g, "jp      %s", t); }
            else { ins(g, "call    %s", t); epilogue(g); }
        } else {
            size_t i;
            for (i = 0; i < n; i++) buf_putc(out, p[i]);
            buf_putc(out, '\n');
        }
        p = e ? e + 1 : p + n;
    }
    g->out = saved;
}

/* ---------------------------------------------------------------- asm peephole */

typedef VEC(char *) Lines;

static void split_lines(const char *s, Lines *ls)
{
    while (*s) {
        const char *e = strchr(s, '\n');
        size_t n = e ? (size_t)(e - s) : strlen(s);
        VEC_PUSH(*ls, xstrndup(s, n));
        s = e ? e + 1 : s + n;
    }
}

static int is_code(const char *l) { return l[0] == ' '; }
static const char *op_of(const char *l) { while (*l == ' ') l++; return l; }

static void set_line(Lines *ls, int i, const char *t)
{
    free(ls->a[i]);
    ls->a[i] = xstrdup(t);
}

static void kill_line(Lines *ls, int i) { ls->a[i][0] = 0; }

static int next_code(Lines *ls, int i)
{
    for (i++; i < ls->n; i++) {
        if (!ls->a[i][0] || ls->a[i][0] == ';') continue;
        return i;
    }
    return -1;
}

/* An upper bound on the size in bytes of one instruction line (4 is the Z80 maximum). */
static int max_size(const char *op)
{
    static const char *r8 = "abcdehl";
    int ix = strstr(op, "ix") != NULL || strstr(op, "iy") != NULL;
    const char *args = op;
    while (*args && *args != ' ') args++;
    while (*args == ' ') args++;
    if (!strncmp(op, "push", 4) || !strncmp(op, "pop", 3) || !strncmp(op, "ex ", 3)) return ix ? 2 : 1;
    if (!strncmp(op, "inc", 3) || !strncmp(op, "dec", 3)) return strstr(op, "(ix") || strstr(op, "(iy") ? 3 : ix ? 2 : 1;
    if (!strncmp(op, "jr", 2) || !strncmp(op, "djnz", 4)) return 2;
    if (!strncmp(op, "call", 4) || !strncmp(op, "jp", 2)) return strchr(op, '(') ? (ix ? 2 : 1) : 3;
    if (!strncmp(op, "ret", 3) || !strncmp(op, "cpl", 3) || !strncmp(op, "nop", 3)) return 1;
    if (!strncmp(op, "ld ", 3) && !ix && strlen(args) == 4 && args[1] == ',' && args[2] == ' '
        && strchr(r8, args[0]) && strchr(r8, args[3])) return 1;            /* ld r, r' */
    return 4;
}

/* dec b / jp nz, L  ->  djnz L, when L is certainly within the -126 bytes djnz can reach.
   The Z flag is not needed after the loop: its exit label is also reached by LEAVE and ?DO. */
static void use_djnz(Lines *ls)
{
    int i, j, k;
    for (i = 0; i < ls->n; i++) {
        const char *jp, *target;
        int bytes = 0;
        size_t n;
        if (!is_code(ls->a[i]) || strcmp(op_of(ls->a[i]), "dec     b")) continue;
        j = next_code(ls, i);
        while (j >= 0 && is_code(ls->a[j]) && op_of(ls->a[j])[0] == ';') j = next_code(ls, j);
        if (j < 0 || ls->a[j][0] != ' ') continue;
        jp = op_of(ls->a[j]);
        if (strncmp(jp, "jp      nz, ", 12)) continue;
        target = jp + 12;
        n = strcspn(target, " ;");
        for (k = i - 1; k >= 0 && bytes <= 126; k--) {
            const char *l = ls->a[k];
            if (!l[0]) continue;
            if (is_code(l)) { if (op_of(l)[0] != ';') bytes += max_size(op_of(l)); continue; }
            if (!strncmp(l, target, n) && l[n] == ':') break;
        }
        if (k < 0 || bytes > 126) continue;
        {
            char *nl = xmalloc(n + 20);
            sprintf(nl, "        djnz    %.*s", (int)n, target);
            free(ls->a[i]);
            ls->a[i] = nl;
            kill_line(ls, j);
        }
    }
}

/* --size: jp L / jp cc, L -> jr when L is a label of this word certainly within reach.
   jr exists only for nz, z, nc and c. Sizes are upper bounds, and converting a jp only
   shrinks the code, so a jump found in reach stays in reach. */
static void use_jr(Lines *ls)
{
    int i, k;
    for (i = 0; i < ls->n; i++) {
        const char *op, *target, *cc = "";
        char ccbuf[4] = "";
        int bytes, found = 0;
        size_t n;
        if (!is_code(ls->a[i])) continue;
        op = op_of(ls->a[i]);
        if (strncmp(op, "jp      ", 8) || strchr(op, '(')) continue;
        target = op + 8;
        if (strchr(target, ',')) {
            n = strcspn(target, ",");
            if (n > 2) continue;
            memcpy(ccbuf, target, n); ccbuf[n] = 0;
            if (strcmp(ccbuf, "nz") && strcmp(ccbuf, "z") && strcmp(ccbuf, "nc") && strcmp(ccbuf, "c")) continue;
            cc = ccbuf;
            target += n + 1;
            while (*target == ' ') target++;
        }
        n = strcspn(target, " ;");
        /* backward: from L to the jump, plus the 2 bytes of the jr itself */
        for (k = i - 1, bytes = 2; k >= 0 && bytes <= 128; k--) {
            const char *l = ls->a[k];
            if (!l[0]) continue;
            if (is_code(l)) { if (op_of(l)[0] != ';') bytes += max_size(op_of(l)); continue; }
            if (!strncmp(l, target, n) && l[n] == ':') { found = bytes <= 128; break; }
        }
        /* forward: the code between the jump and L */
        if (!found)
            for (k = i + 1, bytes = 0; k < ls->n && bytes <= 127; k++) {
                const char *l = ls->a[k];
                if (!l[0]) continue;
                if (is_code(l)) { if (op_of(l)[0] != ';') bytes += max_size(op_of(l)); continue; }
                if (!strncmp(l, target, n) && l[n] == ':') { found = bytes <= 127; break; }
            }
        if (found) {
            char *nl = xmalloc(n + 32);
            if (*cc) sprintf(nl, "        jr      %s, %.*s", cc, (int)n, target);
            else sprintf(nl, "        jr      %.*s", (int)n, target);
            free(ls->a[i]);
            ls->a[i] = nl;
        }
    }
}

static void peephole_asm(Lines *ls)
{
    int changed = 1, i, pass = 0;
    while (changed && pass++ < 20) {
        changed = 0;
        for (i = 0; i < ls->n; i++) {
            const char *a, *b;
            int j;
            if (!is_code(ls->a[i])) continue;
            j = next_code(ls, i);
            if (j < 0) break;
            a = op_of(ls->a[i]);
            b = ls->a[j];
            /* jp L / L: */
            if (!strncmp(a, "jp      ", 8) && !strchr(a + 8, ',') && b[0] != ' ') {
                size_t n = strlen(a + 8);
                if (!strncmp(b, a + 8, n) && b[n] == ':') { kill_line(ls, i); changed = 1; continue; }
            }
            if (!is_code(b)) continue;
            b = op_of(b);
            /* jp cc, L / ret / L:  ->  ret !cc */
            if (!strncmp(a, "jp      ", 8) && strchr(a + 8, ',') && !strcmp(b, "ret")) {
                int k = next_code(ls, j);
                const char *cc = a + 8, *lab = strchr(a + 8, ',') + 2;
                size_t cn = (size_t)(strchr(a + 8, ',') - cc), ln = strlen(lab);
                if (k >= 0 && ls->a[k][0] != ' ' && !strncmp(ls->a[k], lab, ln) && ls->a[k][ln] == ':' && cn <= 2) {
                    static const char *pairs[][2] = { {"z","nz"}, {"nz","z"}, {"c","nc"}, {"nc","c"},
                                                      {"p","m"}, {"m","p"}, {"pe","po"}, {"po","pe"} };
                    int q;
                    for (q = 0; q < 8; q++)
                        if (strlen(pairs[q][0]) == cn && !strncmp(cc, pairs[q][0], cn)) {
                            char t[40];
                            sprintf(t, "        ret     %s", pairs[q][1]);
                            set_line(ls, i, t);
                            kill_line(ls, j);
                            changed = 1;
                            break;
                        }
                    if (changed) continue;
                }
            }
            if (!strncmp(a, "push    ", 8) && !strncmp(b, "pop     ", 8)) {
                const char *x = a + 8, *y = b + 8;
                if (!strcmp(x, y)) { kill_line(ls, i); kill_line(ls, j); changed = 1; continue; }
                if (strlen(x) == 2 && strlen(y) == 2 && strcmp(x, "ix") && strcmp(y, "ix") && strcmp(x, "af") && strcmp(y, "af")) {
                    char t1[32], t2[32];
                    sprintf(t1, "        ld      %c, %c", y[0], x[0]);
                    sprintf(t2, "        ld      %c, %c", y[1], x[1]);
                    set_line(ls, i, t1);
                    set_line(ls, j, t2);
                    changed = 1;
                    continue;
                }
            }
            if (!strncmp(a, "ld      (", 9) && !strncmp(b, "ld      ", 8)) {
                /* ld (X), rr / ld rr, (X) -> drop the reload */
                const char *comma = strrchr(a, ',');
                if (comma && comma[1] == ' ') {
                    char want[160];
                    size_t xl = (size_t)(comma - (a + 8));
                    if (xl < 100) {
                        sprintf(want, "ld      %s, %.*s", comma + 2, (int)xl, a + 8);
                        if (!strcmp(b, want) && strlen(comma + 2) == 2) { kill_line(ls, j); changed = 1; continue; }
                    }
                }
            }
            if (!strncmp(a, "ld      ", 8) && !strncmp(b, "ld      ", 8) && strlen(a) == 12 && strlen(b) == 12) {
                /* ld p1,q1 / ld p2,q2 / ld q1,p1 / ld q2,p2: the last two change nothing */
                int k2 = next_code(ls, j), k3 = k2 >= 0 ? next_code(ls, k2) : -1;
                if (k3 >= 0 && is_code(ls->a[k2]) && is_code(ls->a[k3])) {
                    const char *c2 = op_of(ls->a[k2]), *c3 = op_of(ls->a[k3]);
                    char p1 = a[8], q1 = a[11], p2 = b[8], q2 = b[11];
                    if (strlen(c2) == 12 && strlen(c3) == 12 && !strncmp(c2, "ld      ", 8) && !strncmp(c3, "ld      ", 8)
                        && a[9] == ',' && b[9] == ',' && p1 != q2 && p2 != q1 && p1 != p2
                        && c2[8] == q1 && c2[11] == p1 && c3[8] == q2 && c3[11] == p2
                        && strchr("bcdehla", p1) && strchr("bcdehla", q1) && strchr("bcdehla", p2) && strchr("bcdehla", q2)) {
                        kill_line(ls, k2); kill_line(ls, k3); changed = 1; continue;
                    }
                }
            }
            if (!strcmp(a, "ex      de, hl") && !strcmp(b, "ex      de, hl")) {
                kill_line(ls, i); kill_line(ls, j); changed = 1; continue;
            }
        }
    }
}

/* ---------------------------------------------------------------- redundant loads
 * A forward dataflow over the final lines of one word: what HL, DE and BC are known to hold,
 * a constant (ld rr, n) or the value of a memory cell (ld rr, (X) or ld (X), rr). Then
 *     ld rr, (X)  when rr already holds (X)            -> removed
 *     ld rr, (X)  when another pair holds (X)          -> ld r, q / ld r', q' (8 T-states, 2 bytes)
 *     ld rr, n    when rr already holds n              -> removed
 * Facts go through labels when every jump to the label agrees. A memory fact is kept only
 * for X a plain label of a cell of 2 bytes or more (a VARIABLE, VALUE or CREATE area, or a
 * static cell of the word): two of them never overlap. Every call, every store through a
 * pointer or to another address, and every instruction not known here forgets them. */

enum { RL_BC, RL_DE, RL_HL, RL_N };
typedef struct { char k[48], m[48]; } RFact;              /* the constant, the memory cell ("" unknown) */
typedef struct { int top; RFact r[RL_N]; } RState;

static G *rl_g;

static int rl_pair(const char *s)
{
    if (!strcmp(s, "bc")) return RL_BC;
    if (!strcmp(s, "de")) return RL_DE;
    if (!strcmp(s, "hl")) return RL_HL;
    return -1;
}

static int rl_reg8(const char *s)       /* the pair that an 8-bit register is half of */
{
    if (strlen(s) != 1) return -1;
    switch (s[0]) {
    case 'b': case 'c': return RL_BC;
    case 'd': case 'e': return RL_DE;
    case 'h': case 'l': return RL_HL;
    default: return -1;
    }
}

static int rl_ident(const char *s)
{
    if (!(isalpha((unsigned char)*s) || *s == '_')) return 0;
    for (; *s; s++) if (!(isalnum((unsigned char)*s) || *s == '_')) return 0;
    return 1;
}

/* Is X the plain label of a cell of 2 bytes or more that nothing else overlaps? */
static int rl_cell(const char *x)
{
    G *g = rl_g;
    size_t n = strlen(g->wl);
    int i, found = 0;
    if (!rl_ident(x)) return 0;
    if (!strncmp(x, g->wl, n) && x[n] == '_' && x[n + 1] == '_') {   /* static cells: defw */
        const char *s = x + n + 2;
        if (!strcmp(s, "ret")) return 1;
        if ((*s == 'i' || *s == 'l' || *s == 'r') && s[1]) {
            for (s++; *s; s++) if (!isdigit((unsigned char)*s)) return 0;
            return 1;
        }
        return 0;
    }
    for (i = 0; i < g->an->areas.n; i++) {
        DataArea *d = &g->an->areas.a[i];
        if (!d->owner || d->owner->kind == W_DEFER || !d->owner->label || strcmp(d->owner->label, x)) continue;
        if (found || !d->reachable || d->end - d->start < 2) return 0;
        found = 1;
    }
    return found;
}

static void rl_forget_mem(RState *s)
{
    int r;
    for (r = 0; r < RL_N; r++) s->r[r].m[0] = 0;
}

static void rl_forget_cell(RState *s, const char *x)
{
    int r;
    for (r = 0; r < RL_N; r++) if (!strcmp(s->r[r].m, x)) s->r[r].m[0] = 0;
}

static void rl_kill(RState *s, int r) { s->r[r].k[0] = s->r[r].m[0] = 0; }

/* r now holds: the constant t (kind 'k', nothing else known) or the cell t (kind 'm'; with
 * keep, the constant it held stays known: ld (X), rr) */
static void rl_set(RState *s, int r, char kind, const char *t, int keep)
{
    char *d = kind == 'k' ? s->r[r].k : s->r[r].m;
    if (!keep) rl_kill(s, r);
    if (strlen(t) >= sizeof s->r[r].k) { d[0] = 0; return; }
    strcpy(d, t);
}

static void rl_clear(RState *s) { memset(s, 0, sizeof *s); }

static void rl_meet(RState *a, const RState *b)       /* a = a ∩ b */
{
    int r;
    if (b->top) return;
    if (a->top) { *a = *b; return; }
    for (r = 0; r < RL_N; r++) {
        if (strcmp(a->r[r].k, b->r[r].k)) a->r[r].k[0] = 0;
        if (strcmp(a->r[r].m, b->r[r].m)) a->r[r].m[0] = 0;
    }
}

static int rl_same(const RState *a, const RState *b)
{
    int r;
    if (a->top != b->top) return 0;
    if (a->top) return 1;
    for (r = 0; r < RL_N; r++)
        if (strcmp(a->r[r].k, b->r[r].k) || strcmp(a->r[r].m, b->r[r].m)) return 0;
    return 1;
}

/* Split a code line into mnemonic and up to two operands, without its comment. */
static int rl_parse(const char *line, char *m, char *a1, char *a2)
{
    char t[200];
    const char *p = op_of(line);
    size_t i, n = 0;
    int q = 0;
    char *c;
    for (i = 0; p[i] && n < sizeof t - 1; i++) {
        if (p[i] == '\'') q = !q;
        if (p[i] == ';' && !q) break;
        t[n++] = p[i];
    }
    while (n && t[n - 1] == ' ') n--;
    t[n] = 0;
    *m = *a1 = *a2 = 0;
    if (!t[0]) return 0;
    c = t;
    i = strcspn(c, " ");
    if (i > 15) return 0;
    memcpy(m, c, i); m[i] = 0;
    c += i;
    while (*c == ' ') c++;
    if (*c) {
        char *comma = NULL, *s;
        q = 0;
        for (s = c; *s; s++) { if (*s == '\'') q = !q; if (*s == ',' && !q) { comma = s; break; } }
        if (comma) {
            *comma = 0;
            strcpy(a2, comma + 1 + (comma[1] == ' '));
        }
        strcpy(a1, c);
        n = strlen(a1);
        while (n && a1[n - 1] == ' ') a1[--n] = 0;
    }
    return 1;
}

static int rl_in(const char *m, const char *const *list)
{
    for (; *list; list++) if (!strcmp(m, *list)) return 1;
    return 0;
}

/* The effect of one instruction on the state. Returns 0: falls through, 1: a jump that may
 * fall through (cc), 2: never falls through. *target: the label it may jump to, or "". */
static int rl_step(RState *s, const char *line, char *target)
{
    static const char *const nothing[] = { "cp", "bit", "out", "rla", "rra", "rlca", "rrca", "cpl", "neg", "daa",
                                           "scf", "ccf", "nop", "di", "ei", "push", NULL };
    static const char *const acc[] = { "sub", "and", "or", "xor", NULL };
    static const char *const shifts[] = { "rl", "rr", "rlc", "rrc", "sla", "sra", "srl", "sll", "set", "res", NULL };
    char m[16], a1[100], a2[100];
    int r;
    *target = 0;
    if (s->top) return 0;
    if (!rl_parse(line, m, a1, a2)) return 0;
    if (!strcmp(m, "ld")) {
        if (a1[0] == '(') {                                     /* a store */
            char x[100];
            size_t n = strlen(a1);
            if (n < 3 || a1[n - 1] != ')') { rl_clear(s); return 0; }
            memcpy(x, a1 + 1, n - 2); x[n - 2] = 0;
            if (!rl_cell(x)) { rl_forget_mem(s); return 0; }
            rl_forget_cell(s, x);
            if ((r = rl_pair(a2)) >= 0) rl_set(s, r, 'm', x, 1);
            return 0;
        }
        if ((r = rl_pair(a1)) >= 0) {
            size_t n = strlen(a2);
            if (a2[0] == '(') {
                char x[100];
                if (n < 3 || a2[n - 1] != ')') { rl_kill(s, r); return 0; }
                memcpy(x, a2 + 1, n - 2); x[n - 2] = 0;
                if (rl_cell(x)) rl_set(s, r, 'm', x, 0); else rl_kill(s, r);
            } else if (rl_pair(a2) >= 0 || !strcmp(a2, "sp") || a2[0] == 'i') rl_kill(s, r);
            else rl_set(s, r, 'k', a2, 0);
            return 0;
        }
        if ((r = rl_reg8(a1)) >= 0) { rl_kill(s, r); return 0; }
        if (!strcmp(a1, "a") || !strcmp(a1, "sp") || !strcmp(a1, "ix") || !strcmp(a1, "iy") || !strcmp(a1, "i")
            || !strcmp(a1, "r") || !strncmp(a1, "ix", 2) || !strncmp(a1, "iy", 2)) return 0;
        rl_clear(s);
        return 0;
    }
    if (rl_in(m, nothing)) return 0;
    if (rl_in(m, acc)) return 0;                                /* A and the flags only */
    if (!strcmp(m, "pop")) {
        if ((r = rl_pair(a1)) >= 0) rl_kill(s, r);
        else if (strcmp(a1, "af") && strcmp(a1, "ix") && strcmp(a1, "iy")) rl_clear(s);
        return 0;
    }
    if (!strcmp(m, "ex")) {
        if (!strcmp(a1, "de") && !strcmp(a2, "hl")) { RFact t = s->r[RL_DE]; s->r[RL_DE] = s->r[RL_HL]; s->r[RL_HL] = t; }
        else if (!strcmp(a1, "(sp)") && !strcmp(a2, "hl")) rl_kill(s, RL_HL);
        else if (!strcmp(a1, "af")) ;
        else if (!strcmp(a1, "(sp)") && (!strcmp(a2, "ix") || !strcmp(a2, "iy"))) ;
        else rl_clear(s);
        return 0;
    }
    if (!strcmp(m, "exx")) { rl_kill(s, RL_BC); rl_kill(s, RL_DE); rl_kill(s, RL_HL); return 0; }
    if (!strcmp(m, "inc") || !strcmp(m, "dec") || rl_in(m, shifts)) {
        const char *x = rl_in(m, shifts) && a2[0] ? a2 : a1;
        if (x[0] == '(') rl_forget_mem(s);
        else if ((r = rl_pair(x)) >= 0 || (r = rl_reg8(x)) >= 0) rl_kill(s, r);
        else if (strcmp(x, "a") && strcmp(x, "sp") && strncmp(x, "ix", 2) && strncmp(x, "iy", 2)) rl_clear(s);
        return 0;
    }
    if (!strcmp(m, "add") || !strcmp(m, "adc") || !strcmp(m, "sbc")) {
        if (a2[0] && (r = rl_pair(a1)) >= 0) rl_kill(s, r);
        return 0;                                               /* else A, IX, IY */
    }
    if (!strcmp(m, "in")) {
        if ((r = rl_reg8(a1)) >= 0) rl_kill(s, r);
        return 0;
    }
    if (!strcmp(m, "ldi") || !strcmp(m, "ldir") || !strcmp(m, "ldd") || !strcmp(m, "lddr")
        || !strcmp(m, "ini") || !strcmp(m, "inir") || !strcmp(m, "ind") || !strcmp(m, "indr")) {
        rl_clear(s);
        return 0;
    }
    if (!strcmp(m, "cpi") || !strcmp(m, "cpir") || !strcmp(m, "cpd") || !strcmp(m, "cpdr")
        || !strcmp(m, "outi") || !strcmp(m, "otir") || !strcmp(m, "outd") || !strcmp(m, "otdr")) {
        rl_kill(s, RL_BC); rl_kill(s, RL_HL);
        return 0;
    }
    if (!strcmp(m, "djnz")) { rl_kill(s, RL_BC); strcpy(target, a1); return 1; }
    if (!strcmp(m, "jp") || !strcmp(m, "jr")) {
        if (a1[0] == '(') return 2;
        if (a2[0]) { strcpy(target, a2); return 1; }
        strcpy(target, a1);
        return 2;
    }
    if (!strcmp(m, "ret")) return a1[0] ? 1 : 2;
    if (!strcmp(m, "reti") || !strcmp(m, "retn") || !strcmp(m, "halt")) return 2;
    rl_clear(s);                                                /* call, rst, anything else */
    return 0;
}

static int rl_label(const char *l, char *name)           /* "name:" line -> 1 */
{
    size_t n;
    if (!l[0] || l[0] == ' ' || l[0] == ';') return 0;
    n = strcspn(l, ":");
    if (!l[n] || n >= 100) return 0;
    memcpy(name, l, n); name[n] = 0;
    return 1;
}

static void redundant_loads(G *g, Lines *ls)
{
    VEC(char *) labs = { 0 };
    RState *in;                 /* per label: the state at the label */
    char *open;                 /* per label: reached only by the jumps of this word */
    RState s;
    int i, k, pass, changed;
    size_t wn = strlen(g->wl);
    char name[100], target[100];
    rl_g = g;
    for (i = 0; i < ls->n; i++)
        if (rl_label(ls->a[i], name)) VEC_PUSH(labs, xstrdup(name));
    if (!labs.n) return;
    in = xcalloc((size_t)labs.n, sizeof *in);
    open = xcalloc((size_t)labs.n, 1);
    /* a label can carry facts only when it is local to the word and only jumps use it */
    for (k = 0; k < labs.n; k++) {
        open[k] = !strncmp(labs.a[k], g->wl, wn) && labs.a[k][wn] == '_' && labs.a[k][wn + 1] == '_';
        in[k].top = 1;
    }
    for (i = 0; i < ls->n; i++) {
        char m[16], a1[100], a2[100];
        const char *l = ls->a[i];
        if (!is_code(l) || op_of(l)[0] == ';' || !rl_parse(l, m, a1, a2)) continue;
        for (k = 0; k < labs.n; k++) {
            if (!open[k]) continue;
            if ((!strcmp(m, "jp") || !strcmp(m, "jr") || !strcmp(m, "djnz"))
                && (!strcmp(a2[0] ? a2 : a1, labs.a[k]))) continue;
            if (strstr(a1, labs.a[k]) || strstr(a2, labs.a[k])) {
                const char *p = strstr(a1, labs.a[k]) ? strstr(a1, labs.a[k]) : strstr(a2, labs.a[k]);
                size_t n = strlen(labs.a[k]);
                if (!(isalnum((unsigned char)p[n]) || p[n] == '_')) open[k] = 0;
            }
        }
    }
    for (k = 0; k < labs.n; k++) if (!open[k]) { in[k].top = 0; rl_clear(&in[k]); }
    /* iterate to a fixed point: in[L] = meet of the fall-through and the jumps to L */
    for (pass = 0, changed = 1; changed && pass < 50; pass++) {
        RState *acc = xcalloc((size_t)labs.n, sizeof *acc);
        int lab_i = 0, live = 0;
        changed = 0;
        for (k = 0; k < labs.n; k++) acc[k].top = 1;
        rl_clear(&s);
        for (i = 0; i < ls->n; i++) {
            const char *l = ls->a[i];
            if (rl_label(l, name)) {
                k = lab_i++;
                if (open[k]) { if (live) rl_meet(&acc[k], &s); s = in[k]; }
                else rl_clear(&s);
                live = 1;
                continue;
            }
            if (!is_code(l) || op_of(l)[0] == ';' || !l[0]) continue;
            if (!live) { rl_clear(&s); live = 1; }      /* dead code after a jump: nothing known */
            {
                int f = rl_step(&s, l, target);
                if (target[0])
                    for (k = 0; k < labs.n; k++)
                        if (open[k] && !strcmp(labs.a[k], target)) rl_meet(&acc[k], &s);
                if (f == 2) live = 0;
            }
        }
        for (k = 0; k < labs.n; k++)
            if (open[k] && !rl_same(&acc[k], &in[k])) { in[k] = acc[k]; changed = 1; }
        free(acc);
    }
    /* rewrite, with the states of the fixed point (an unreached label knows nothing) */
    {
        int lab_i = 0;
        rl_clear(&s);
        for (i = 0; i < ls->n; i++) {
            const char *l = ls->a[i];
            char m[16], a1[100], a2[100];
            if (rl_label(l, name)) {
                k = lab_i++;
                s = in[k];
                if (s.top || changed) rl_clear(&s);
                continue;
            }
            if (!is_code(l) || op_of(l)[0] == ';' || !l[0]) continue;
            if (!strncmp(op_of(l), "ld", 2) && rl_parse(l, m, a1, a2) && !strcmp(m, "ld")) {
                int r = rl_pair(a1), q;
                size_t n = strlen(a2);
                if (r >= 0 && a2[0] == '(' && n >= 3 && a2[n - 1] == ')') {
                    char x[100];
                    memcpy(x, a2 + 1, n - 2); x[n - 2] = 0;
                    if (rl_cell(x)) {
                        if (!strcmp(s.r[r].m, x)) { kill_line(ls, i); continue; }
                        for (q = 0; q < RL_N; q++)
                            if (q != r && !strcmp(s.r[q].m, x)) {
                                static const char *hi = "bdh", *lo = "cel";
                                char t[64];
                                sprintf(t, "        ld      %c, %c\n        ld      %c, %c", hi[r], hi[q], lo[r], lo[q]);
                                set_line(ls, i, t);
                                break;
                            }
                        if (q < RL_N) { s.r[r] = s.r[q]; continue; }
                    }
                } else if (r >= 0 && a2[0] != '(' && rl_pair(a2) < 0 && s.r[r].k[0] && !strcmp(s.r[r].k, a2)) {
                    kill_line(ls, i);
                    continue;
                }
            }
            if (rl_step(&s, ls->a[i], target) == 2) rl_clear(&s);
        }
    }
    for (k = 0; k < labs.n; k++) free(labs.a[k]);
    free(labs.a);
    free(in);
    free(open);
}

/* Can the index of the DO loop starting at i live in BC? Only for innermost loops
 * whose body calls nothing and uses only operations that leave BC alone. */
static int bc_safe_prim(int p)
{
            switch (p) {
            case P_DUP: case P_DROP: case P_SWAP: case P_OVER: case P_NIP: case P_TUCK: case P_TWODUP:
            case P_ROT: case P_MROT:
            case P_TWODROP: case P_PLUS: case P_MINUS: case P_AND: case P_OR: case P_XOR: case P_EQ:
            case P_NE: case P_LT: case P_GT: case P_ULT: case P_UGT: case P_ZEQ: case P_ZNE: case P_ZLT:
            case P_ZGT: case P_INC: case P_DEC: case P_INC2: case P_DEC2: case P_TWOSTAR: case P_TWOSLASH:
            case P_NEGATE: case P_INVERT: case P_ABS: case P_CELLS: case P_CELLPLUS: case P_CHARPLUS:
            case P_CHARS: case P_ALIGNED: case P_FETCH: case P_CFETCH: case P_STORE: case P_CSTORE:
            case P_PSTORE: case P_EMIT: case P_CR: case P_SPACE: case P_PAGE: case P_MAX: case P_MIN:
            case P_UMAX: case P_UMIN: case P_ON: case P_OFF: case P_COUNT: case P_STOD: case P_DZEQ:
            case P_DZLT: case P_XFETCH: case P_YFETCH: case P_XSTORE: case P_YSTORE: case P_ATXY:
            case P_PICK: case P_DEPTH: case P_PAD: case P_TIB: case P_BASE: case P_FABS: case P_FNEGATE:
            case P_QDUP: case P_TWOFETCH: case P_TWOSTORE: case P_TWOOVER: case P_WITHIN:
            case P_LSHIFT: case P_RSHIFT:   /* rt_lshift, rt_rshift: A, E and HL only */
            case P_STAR:                    /* rt_mul between push bc and pop bc */
                return 1;
            default:
                return 0;
            }
}

static int opt_size_g;          /* --size, for the analyses that need to know the code chosen */

/* The op at j leaves BC alone: a BC-safe primitive, or a multiplication or division by a
 * literal that its fast path handles in HL and DE (v_star, v_div), without rt_mul or rt_sdiv. */
static int bc_safe_op(Def *d, int j)
{
    Ir *x = &d->code.a[j], *l = j > 0 ? &d->code.a[j - 1] : NULL;
    if (bc_safe_prim(x->a)) return 1;
    if (!l || l->op != I_LIT || l->v.sym) return 0;
    if (x->a == P_STAR) return star_bytes(cell_of(l->v.n), opt_size_g) > 0;
    if (x->a == P_SLASH || x->a == P_MOD || x->a == P_SLMOD) return div_fast(cell_of(l->v.n), opt_size_g);
    return 0;
}

static int bc_loop_ok(Def *d, int i)
{
    int id = d->code.a[i].a, j;
    for (j = i + 1; j < d->code.n; j++) {
        Ir *x = &d->code.a[j];
        switch (x->op) {
        case I_LOOP: if (x->a == id) return 1; return 0;
        case I_PLOOP: case I_DO: case I_CALL: return 0;
        case I_PRIM: if (!bc_safe_op(d, j)) return 0; break;
        default: break;
        }
    }
    return 0;
}

/* The loop at i (already known to fit in BC) never reads its index: count down instead. */
static int loop_uses_i(Def *d, int i)
{
    int id = d->code.a[i].a, j;
    for (j = i + 1; j < d->code.n; j++) {
        Ir *x = &d->code.a[j];
        if (x->op == I_LOOP && x->a == id) return 0;
        if (x->op == I_LOOPI && x->a == id) return 1;
    }
    return 1;
}

/* >R values in BC: a >R whose value is used (R@, R>) only by BC-safe code with no calls
 * and no loops, outside any loop that keeps its index in BC. Marks rbc[]. */
static void choose_rslots(Def *d)
{
    int i, j, busy_until = -1;
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        int end = -1, ok = 1, s;
        if (x->op != I_RPUSH || i <= busy_until) continue;
        s = x->a;
        for (j = i + 1; j < d->code.n; j++) {        /* last use before the slot is pushed again */
            Ir *y = &d->code.a[j];
            if (y->op == I_RPUSH && y->a == s) break;
            if ((y->op == I_RPOP || y->op == I_RFETCH) && y->a == s) end = j;
        }
        if (end < 0) continue;
        if (d->rsplit && j < d->code.n) continue;   /* pushed again later: with R> in several
                                                       branches, the uses cannot be told apart */
        for (j = i + 1; j < end && ok; j++) {
            Ir *y = &d->code.a[j];
            switch (y->op) {
            case I_DO: case I_LOOP: case I_PLOOP: case I_CALL: ok = 0; break;
            case I_PRIM: if (!bc_safe_op(d, j)) ok = 0; break;
            default: break;
            }
        }
        if (!ok) continue;
        /* not inside a loop whose index is in BC */
        for (j = i; j >= 0; j--) {
            Ir *y = &d->code.a[j];
            if (y->op == I_LOOP && j < i) break;
            if (y->op == I_DO) { if (loops[y->a].in_bc) ok = 0; break; }
        }
        if (!ok) continue;
        rbc[i] = 1;
        for (j = i + 1; j <= end; j++) {
            Ir *y = &d->code.a[j];
            if ((y->op == I_RPOP || y->op == I_RFETCH) && y->a == s) rbc[j] = 1;
        }
        rbc[end] = 2;
        busy_until = end;
    }
}

/* How deep below its starting point does the code from label position a to branch
 * position b reach on the data stack? Returns the lowest relative depth (0 = only the
 * TOS is used... -2 = the item under the TOS is consumed), or -99 if unknown. Forward
 * branches carry their depth to their label, so IF/ELSE paths are not counted twice. */
static int body_reach(Def *d, int a, int b)
{
    int *at = xcalloc((size_t)d->nlabels + 1, sizeof(int)), *seen = xcalloc((size_t)d->nlabels + 1, sizeof(int));
    int i, dep = 0, low = 0, live = 1, res;
    for (i = a + 1; i < b; i++) {
        Ir *x = &d->code.a[i];
        int in = 0, out = 0;
        if (x->op == I_LABEL) {
            if (seen[x->a] && (!live || at[x->a] < dep)) dep = at[x->a];
            live = 1;
            continue;
        }
        if (!live) continue;
        switch (x->op) {
        case I_LIT: case I_LOOPI: case I_RPOP: case I_RFETCH: out = 1; break;
        case I_SLIT: out = 2; break;
        case I_PRIM:
            if (prim_info[x->a].in < 0 || prim_info[x->a].out < 0) { low = -99; i = b; continue; }
            in = prim_info[x->a].in; out = prim_info[x->a].out;
            break;
        case I_RPUSH: case I_0BRANCH: case I_PLOOP: in = 1; break;
        case I_DO: in = 2; break;
        case I_CALL: low = -99; i = b; continue;
        default: break;
        }
        dep -= in;
        if (dep < low) low = dep;
        dep += out;
        if (x->op == I_0BRANCH || x->op == I_BRANCH || x->op == I_LEAVE) {
            int L = x->op == I_LEAVE ? x->c : x->a;
            if (!seen[L] || at[L] > dep) at[L] = dep;
            seen[L] = 1;
            if (x->op != I_0BRANCH) live = 0;
        }
    }
    res = low;
    free(at);
    free(seen);
    return res;
}

/* Which labels must use the one-cell layout (see lay_force1). */
static void setup_layouts(Def *d)
{
    int i, j, reach, *pos = xcalloc((size_t)d->nlabels + 1, sizeof(int));
    lay = xcalloc((size_t)d->nlabels + 1, sizeof(Layout));
    lay_force1 = xcalloc((size_t)d->nlabels + 1, 1);
    lay_loop = xcalloc((size_t)d->nlabels + 1, 1);
    lay_zero = xcalloc((size_t)d->nlabels + 1, 1);
    lay_one = xcalloc((size_t)d->nlabels + 1, 1);
    dead = 0;
    for (i = 0; i < d->code.n; i++) if (d->code.a[i].op == I_LABEL) pos[d->code.a[i].a] = i;
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        int L = -1;
        if (x->op == I_PLOOP) { lay_force1[x->b] = lay_force1[x->c] = 1; continue; }
        if (x->op == I_BRANCH || x->op == I_0BRANCH) L = x->a;
        else if (x->op == I_LOOP) L = x->b;
        if (L < 0 || pos[L] > i) continue;          /* forward branch */
        reach = body_reach(d, pos[L], i);
        if (reach <= -2) lay_loop[L] = 1;           /* the body uses the item under the TOS */
        if (reach >= 0) lay_zero[L] = 1;            /* ... or no item at all (calls give -99) */
        if (reach == -1) lay_one[L] = 1;            /* ... or only the TOS */
        for (j = pos[L]; j <= i; j++)               /* loop body: a call inside? */
            if (d->code.a[j].op == I_CALL || d->code.a[j].op == I_EXIT) { lay_force1[L] = 1; break; }
    }
    free(pos);
}

static int names_cell(const char *text, const char *name)
{
    size_t n = strlen(name);
    const char *p = text;
    while ((p = strstr(p, name)) != NULL) {
        if (!isalnum((unsigned char)p[n]) && p[n] != '_') return 1;
        p += n;
    }
    return 0;
}

/* Strength reduction of cell loops (a step of 2) is exact only for 1..32768 turns (or 0 with
 * ?DO): an address has 65536 values, so it comes back after 32768 steps of 2, where Forth's
 * index allows 65536 turns. A constant count is checked here; otherwise the loop is doubled,
 * with a test of the count before it:
 *     2DUP - 1- 32768 U< 0BRANCH S   DO ... LOOP BRANCH X   S: DO' ... LOOP'   X:
 * The first copy runs on the address, the second (loop numbers in noptr[]) on the index.
 * With --size the loop is not doubled: it runs on the index. */
static char *noptr;
static char *force_mem;                     /* per loop: keep the index in memory (chosen by gen_word) */

static int loop_end(Def *d, int i)
{
    int id = d->code.a[i].a, j;
    for (j = i + 1; j < d->code.n; j++)
        if (d->code.a[j].op == I_LOOP && d->code.a[j].a == id) return j;
    return -1;
}

static void guard_ptr_loops(Def *d, int size)
{
    VEC(Ir) out = { 0 };
    VEC(int) safe = { 0 };
    int i, k, n = d->code.n;
    Ir *c = d->code.a;
    for (i = 0; i < n; i++) {
        LoopInfo li = { 0 };
        int j, nlit;
        if (c[i].op != I_DO || !bc_loop_ok(d, i) || !loop_uses_i(d, i)) {
            VEC_PUSH(out, c[i]);
            continue;
        }
        ptr_loop(d, i, &li);
        if (!li.ptr || li.scale != 2 || (j = loop_end(d, i)) < 0) { VEC_PUSH(out, c[i]); continue; }
        nlit = i >= 2 && c[i - 1].op == I_LIT && !c[i - 1].v.sym && c[i - 2].op == I_LIT && !c[i - 2].v.sym;
        if (nlit) {                                 /* constant count: decided now */
            int cnt = (c[i - 2].v.n - c[i - 1].v.n) & 0xFFFF;
            if (!((cnt >= 1 && cnt <= 32768) || (cnt == 0 && c[i].b))) VEC_PUSH(safe, c[i].a);
            VEC_PUSH(out, c[i]);
            continue;
        }
        if (size) {                                 /* --size: one loop, on the index */
            VEC_PUSH(safe, c[i].a);
            VEC_PUSH(out, c[i]);
            continue;
        }
        {
            int S = d->nlabels++, X = c[i].c, id = c[i].a, id2 = d->nloops++;
            int *map = xcalloc((size_t)d->nlabels + 1, sizeof(int));
            Ir g = c[i];
            memset(&g.v, 0, sizeof g.v); g.w = NULL; g.a = g.b = g.c = 0;
            g.op = I_PRIM; g.a = P_TWODUP; VEC_PUSH(out, g);
            g.a = P_MINUS; VEC_PUSH(out, g);
            g.a = P_DEC; VEC_PUSH(out, g);
            g.op = I_LIT; g.a = 0; g.v = val_num(-32768); VEC_PUSH(out, g);
            g.op = I_PRIM; g.v = val_num(0); g.a = P_ULT; VEC_PUSH(out, g);
            g.op = I_0BRANCH; g.a = S; VEC_PUSH(out, g);
            for (k = i; k <= j; k++) VEC_PUSH(out, c[k]);          /* the address loop */
            g.op = I_BRANCH; g.a = X; VEC_PUSH(out, g);
            g.op = I_LABEL; g.a = S; VEC_PUSH(out, g);
            for (k = i; k <= j; k++)                                /* new labels inside the loop */
                if (c[k].op == I_LABEL) map[c[k].a] = d->nlabels++ + 1;
            for (k = i; k <= j; k++) {                             /* the index loop */
                Ir x = c[k];
#define ML(L) ((L) >= 0 && (L) < S && map[L] ? map[L] - 1 : (L))
                switch (x.op) {
                case I_LABEL: case I_BRANCH: case I_0BRANCH: x.a = ML(x.a); break;
                case I_LOOP: x.b = ML(x.b); x.c = ML(x.c); break;
                case I_DO: case I_LEAVE: x.c = ML(x.c); break;
                default: break;
                }
#undef ML
                if ((x.op == I_DO || x.op == I_LOOP || x.op == I_LEAVE || x.op == I_UNLOOP || x.op == I_LOOPI)
                    && x.a == id) x.a = id2;
                VEC_PUSH(out, x);
            }
            VEC_PUSH(safe, id2);
            free(map);
            i = j;
        }
    }
    free(d->code.a);
    d->code.a = out.a; d->code.n = out.n; d->code.cap = out.cap;
    free(d->labpos); d->labpos = NULL;
    noptr = xcalloc((size_t)d->nloops + 1, 1);
    for (k = 0; k < safe.n; k++) noptr[safe.a[k]] = 1;
    free(safe.a);
}

/* Generate the code of word w (its IR already guarded by guard_ptr_loops) into ls, and the
 * whole text into full. Can run several times for one word: gen_word tries loops both ways. */
static void gen_code(G *g, Word *w, Lines *ls, Buf *full)
{
    Def *d = w->def;
    Buf body = { 0 };
    int i, uses_sp, calls;
    g->klab = 0;
    g->frame = 2 + 2 * d->nslots + 4 * d->nloops;
    g->last_file = NULL;
    g->cls = w->recursive ? C_RSTACK : C_STATIC;
    if (stack_effect_known(w) && w->fx_net == 0 && w->fx_min >= -1 && !w->fx_peek && !w->fx_throw
        && !(w->recursive && g->frame > 2))
        g->cls = C_KEEP;
    loops = xcalloc((size_t)d->nloops + 1, sizeof(LoopInfo));
    reserved = 0;
    for (i = 0; i < d->code.n; i++)
        if (d->code.a[i].op == I_DO) {
            LoopInfo *li = &loops[d->code.a[i].a];
            li->in_bc = bc_loop_ok(d, i) && !force_mem[d->code.a[i].a];
            li->countdown = li->in_bc && !loop_uses_i(d, i);
            if (li->in_bc && !li->countdown && !noptr[d->code.a[i].a]) ptr_loop(d, i, li);
        }
    rbc = xcalloc((size_t)d->code.n + 1, 1);
    choose_rslots(d);
    setup_layouts(d);
    nvs = 0;
    vpush_reg(R_HL);
    g->out = &body;
    pend.n = 0;
    last_note.file = NULL;
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        Buf snip = { 0 };
        if (x->op != I_LABEL && x->op != I_EXIT && x->op != I_NOP) source_comment(g, x->loc);
        code_note(g, x);
        if (tail_ok(g, d, i)) code_note(g, &d->code.a[i + 1]);
        g->out = &snip;
        gen_ir(g, d, i);
        g->out = &body;
        {
            int k;
            for (k = 1; k <= skip_ops; k++) code_note(g, &d->code.a[i + k]);
        }
        if (snip.n) {                               /* code was emitted: the words behind it first */
            code_note_flush(&body);
            buf_puts(&body, snip.s);
        }
        buf_free(&snip);
        i += skip_ops;
        if (tail_ok(g, d, i)) i++;
    }
    if (pend.n) code_note_flush(&body);             /* words that produced no code at all */
    free(loops);
    loops = NULL;
    free(rbc);
    rbc = NULL;
    free(lay);
    free(lay_force1);
    free(lay_loop);
    lay_loop = NULL;
    free(lay_zero);
    lay_zero = NULL;
    free(lay_one);
    lay_one = NULL;
    lay = NULL;
    lay_force1 = NULL;
    if (!w->recursive && g->cls != C_KEEP) {
        scan_body(body.s ? body.s : "", &uses_sp, &calls);
        g->cls = calls ? C_STATIC : uses_sp ? C_IX : C_LEAF;
        /* a tail call needs no saved return address when it is the only call */
    }
    g->out = full;
    buf_printf(full, "\n; ---- %s", w->name);
    if (w->loc.file) buf_printf(full, "   (%s:%d)", base_name(w->loc.file), w->loc.line);
    buf_printf(full, "   [%s]\n", cls_name[g->cls]);
    lab(g, "%s", g->wl);
    prologue(g);
    expand_body(g, body.s ? body.s : "", full);
    split_lines(full->s, ls);
    peephole_asm(ls);
    redundant_loads(g, ls);
    use_djnz(ls);
    if (g->p->opt_size) use_jr(ls);
    buf_free(&body);
}

/* T-states of one instruction, roughly (taken jumps; a call counts only its own 17). Used to
 * compare two versions of a loop body, so only the difference between them matters. */
static int tstates(const char *l)
{
    char m[8] = "", a[40] = "";
    while (*l == ' ' || *l == '\t') l++;
    if (!*l || *l == ';' || strchr(l, ':')) return 0;      /* empty, comment, label */
    sscanf(l, "%7s %39[^;\n]", m, a);
    if (!strcmp(m, "push")) return strstr(a, "ix") ? 15 : 11;
    if (!strcmp(m, "pop")) return strstr(a, "ix") ? 14 : 10;
    if (!strcmp(m, "ex")) return strstr(a, "(sp)") ? 19 : 4;
    if (!strcmp(m, "exx")) return 4;
    if (!strcmp(m, "call")) return 17;
    if (!strcmp(m, "ret")) return 10;
    if (!strcmp(m, "jp")) return strstr(a, "(") ? 4 : 10;
    if (!strcmp(m, "jr")) return 12;
    if (!strcmp(m, "djnz")) return 13;
    if (!strcmp(m, "inc") || !strcmp(m, "dec")) {
        if (strstr(a, "(hl)")) return 11;
        if (strstr(a, "(ix")) return 23;
        return strlen(a) == 2 ? 6 : 4;                      /* a pair, or one register */
    }
    if (!strcmp(m, "add") || !strcmp(m, "adc") || !strcmp(m, "sbc")) {
        if (!strncmp(a, "hl", 2) || !strncmp(a, "ix", 2)) return !strcmp(m, "add") ? 11 : 15;
    }
    if (!strcmp(m, "add") || !strcmp(m, "adc") || !strcmp(m, "sub") || !strcmp(m, "sbc") || !strcmp(m, "and")
        || !strcmp(m, "or") || !strcmp(m, "xor") || !strcmp(m, "cp")) {
        const char *o = strrchr(a, ',') ? strrchr(a, ',') + 1 : a;
        while (*o == ' ') o++;
        if (strstr(o, "(ix")) return 19;
        if (*o == '(' && !strncmp(o, "(hl)", 4)) return 7;
        return strlen(o) == 1 ? 4 : 7;                     /* a register, or a number */
    }
    if (!strcmp(m, "ld")) {
        char *c = strchr(a, ',');
        const char *dst = a, *src = c ? c + 1 : "";
        int dl = c ? (int)(c - a) : 0;
        while (*src == ' ') src++;
        if (strstr(a, "(ix")) return 19;
        if (dl == 2 && strcmp(src, "a") && *src != '(' && strlen(src) > 2) return 10;     /* rr, nn */
        if (dl == 2 && *src == '(') return strncmp(dst, "hl", 2) ? 20 : 16;               /* rr, (nn) */
        if (*dst == '(' && strncmp(dst, "(hl)", 4) && strncmp(dst, "(de)", 4) && strncmp(dst, "(bc)", 4))
            return strlen(src) == 2 ? (strcmp(src, "hl") ? 20 : 16) : 13;                /* (nn), rr / a */
        if (*src == '(' && strncmp(src, "(hl)", 4) && strncmp(src, "(de)", 4) && strncmp(src, "(bc)", 4))
            return 13;                                                                   /* a, (nn) */
        if (*src == '(' || *dst == '(') return 7;
        if (dl == 2 && strlen(src) == 2) return 6;                                       /* sp, hl */
        return strlen(src) == 1 ? 4 : 7;
    }
    if (!strcmp(m, "bit") || !strcmp(m, "set") || !strcmp(m, "res") || !strcmp(m, "rl") || !strcmp(m, "rr")
        || !strcmp(m, "sla") || !strcmp(m, "sra") || !strcmp(m, "srl") || !strcmp(m, "rlc") || !strcmp(m, "rrc"))
        return strstr(a, "(hl)") ? 15 : 8;
    if (!strcmp(m, "in") || !strcmp(m, "out")) return 11;
    return 4;                                               /* cpl, rla, scf, ccf, neg (8), ... */
}

/* T-states of one turn of the loop whose top label is WL__top: the lines from that label to
 * the last jump back to it. */
static long loop_cost(Lines *ls, const char *wl, int top)
{
    char lab[160], ref[170];
    int i, from = -1, to = -1;
    long t = 0;
    snprintf(lab, sizeof lab, "%s__%d:", wl, top);
    snprintf(ref, sizeof ref, "%s__%d", wl, top);
    for (i = 0; i < ls->n; i++) {
        const char *l = ls->a[i];
        if (from < 0) { if (!strncmp(l, lab, strlen(lab))) from = i; continue; }
        if (l[0] == ' ' || l[0] == '\t') {
            const char *r = strstr(l, ref);
            if (r && !isalnum((unsigned char)r[strlen(ref)]) && r[strlen(ref)] != '_') to = i;
        }
    }
    if (from < 0 || to < 0) return 0;
    for (i = from; i <= to; i++) t += tstates(ls->a[i]);
    return t;
}

static void free_lines(Lines *ls)
{
    int i;
    for (i = 0; i < ls->n; i++) free(ls->a[i]);
    free(ls->a);
    ls->a = NULL; ls->n = ls->cap = 0;
}

/* One turn of the loop whose index may go to BC, generated with the current choices. */
static long trial_cost(G *g, Word *w, int top)
{
    Lines ls = { 0 };
    Buf full = { 0 };
    long c;
    Buf *keep = g->out;
    gen_code(g, w, &ls, &full);
    g->out = keep;
    c = loop_cost(&ls, g->wl, top);
    free_lines(&ls);
    buf_free(&full);
    return c;
}

static void gen_word(G *g, Word *w)
{
    Def *d = w->def;
    Buf full = { 0 };
    Lines ls = { 0 };
    int i, j;
    g->w = w;
    guard_ptr_loops(d, g->p->opt_size);
    g->wl = word_label(g, w);
    /* A loop index in BC saves the memory accesses of LOOP and I, but leaves only HL and DE for
     * the stack: a body that needs a third register then pushes and pops on every turn. Each
     * loop that could keep its index in BC is generated both ways, and keeps the cheaper. */
    force_mem = xcalloc((size_t)d->nloops + 1, 1);
    for (i = 0; i < d->code.n; i++) {
        int id, top = -1;
        long in_bc, in_mem;
        if (d->code.a[i].op != I_DO || !bc_loop_ok(d, i)) continue;
        id = d->code.a[i].a;
        for (j = i + 1; j < d->code.n; j++)
            if (d->code.a[j].op == I_LOOP && d->code.a[j].a == id) { top = d->code.a[j].b; break; }
        if (top < 0) continue;
        in_bc = trial_cost(g, w, top);
        force_mem[id] = 1;
        in_mem = trial_cost(g, w, top);
        /* the estimate counts both sides of an IF and ignores how often each runs: memory only
           when it is clearly cheaper (2 %), otherwise BC, which saves the cells */
        if (in_mem * 100 > in_bc * 98) force_mem[id] = 0;
    }
    gen_code(g, w, &ls, &full);
    free(force_mem);
    force_mem = NULL;
    free(noptr);
    noptr = NULL;
    for (i = 0; i < ls.n; i++) {
        if (ls.a[i][0]) { buf_puts(&g->o, ls.a[i]); buf_putc(&g->o, '\n'); }
        free(ls.a[i]);
    }
    free(ls.a);
    g->out = &g->o;
    /* static cells that the code uses */
    if (g->cls != C_RSTACK) {
        const char *t = full.s ? full.s : "";
        if (g->cls == C_STATIC) buf_printf(&g->vars, "%s__ret: defw 0\n", g->wl);
        for (i = 0; i < d->nslots; i++)
            if (names_cell(t, cell_name(g, CELL_SLOT, i))) buf_printf(&g->vars, "%s: defw 0\n", cell_name(g, CELL_SLOT, i));
        for (i = 0; i < d->nloops; i++) {
            if (names_cell(t, cell_name(g, CELL_IDX, i))) buf_printf(&g->vars, "%s: defw 0\n", cell_name(g, CELL_IDX, i));
            if (names_cell(t, cell_name(g, CELL_LIM, i))) buf_printf(&g->vars, "%s: defw 0\n", cell_name(g, CELL_LIM, i));
        }
    }
    buf_free(&full);
}

/* ---------------------------------------------------------------- data */

static void emit_bytes(G *g, const unsigned char *b, int n)
{
    int i;
    for (i = 0; i < n; i += 8) {
        int j;
        buf_puts(&g->o, "        defb    ");
        for (j = i; j < n && j < i + 8; j++) buf_printf(&g->o, "%s%d", j > i ? ", " : "", b[j]);
        buf_putc(&g->o, '\n');
    }
}

static void gen_data(G *g)
{
    Program *p = g->p;
    int i;
    for (i = 0; i < g->an->areas.n; i++) {
        DataArea *d = &g->an->areas.a[i];
        int o, run;
        if (!d->reachable || (d->end <= d->start && !d->owner)) continue;
        lab(g, "%s", area_label(g, d));
        o = d->start;
        run = o;
        while (o < d->end) {
            if (p->dreloc[o]) {
                Value v;
                if (o > run) emit_bytes(g, p->dmem + run, o - run);
                v.sym = p->dreloc[o];
                v.n = cell_of(p->dmem[o] | (p->dmem[o + 1] << 8));
                ins(g, "defw    %s", val_expr(g, v));
                o += 2;
                run = o;
            } else o++;
        }
        if (o > run) emit_bytes(g, p->dmem + run, o - run);
    }
}

static void gen_strings(G *g)
{
    int i;
    for (i = 0; i < g->p->syms.n; i++) {
        Sym *s = g->p->syms.a[i];
        int j, inq = 0, col = 0;
        if (s->kind != SYM_STR || !s->used) continue;
        buf_printf(&g->o, "%s:", str_label(g, s));
        if (!s->len) { buf_puts(&g->o, "\n"); continue; }
        buf_puts(&g->o, " defm    ");
        for (j = 0; j < s->len; j++) {
            int c = s->bytes[j];
            if (c >= 32 && c < 127 && c != '"' && c != '\\') {
                if (!inq) { if (col) buf_puts(&g->o, ", "); buf_putc(&g->o, '"'); inq = 1; }
                buf_putc(&g->o, (char)c);
            } else {
                if (inq) { buf_putc(&g->o, '"'); inq = 0; }
                buf_printf(&g->o, "%s%d", col ? ", " : "", c);
            }
            col = 1;
        }
        if (inq) buf_putc(&g->o, '"');
        buf_putc(&g->o, '\n');
    }
}

/* ---------------------------------------------------------------- runtime library */

static int token_char(int c) { return isalnum(c) || c == '_'; }

typedef VEC(char *) NameList;

static void put_range(Buf *b, const char *s, size_t n) { while (n--) buf_putc(b, *s++); }

/* Add to set every rt_ identifier of the code in [s, e). Comments (from a ';' outside a string or
 * a character literal) are skipped, so that a comment naming a routine does not pull it in. */
static void scan_rt(const char *s, const char *e, NameList *set)
{
    int quote = 0, comment = 0;
    while (s < e) {
        int c = (unsigned char)*s;
        if (c == '\n') { quote = comment = 0; s++; continue; }
        if (comment) { s++; continue; }
        if (quote) { if (c == '"') quote = 0; s++; continue; }
        if (c == '"') { quote = 1; s++; continue; }
        if (c == '\'' && s + 2 < e && s[2] == '\'') { s += 3; continue; }      /* 'x', but not af' */
        if (c == ';') { comment = 1; s++; continue; }
        if (token_char(c)) {
            const char *t = s;
            while (t < e && token_char((unsigned char)*t)) t++;
            if (t - s > 3 && strncmp(s, "rt_", 3) == 0) {
                char *name = xstrndup(s, (size_t)(t - s));
                int i, have = 0;
                for (i = 0; i < set->n; i++) if (strcmp(set->a[i], name) == 0) { have = 1; break; }
                if (have) free(name); else VEC_PUSH(*set, name);
            }
            s = t;
            continue;
        }
        s++;
    }
}

/*
 * The runtime library is linked routine by routine, not module by module. Each module is cut into
 * pieces at its labels (rt_NAME: at the start of a line); the comment lines just above a label go
 * with it. A piece is included when the program, or an included piece, names its label. A piece
 * whose last instruction is not an unconditional ret, reti, retn, jp or jr (data, for example) may
 * run into the next piece of its module, which is then included too. A module's header, before its
 * first piece (comments and equ lines), is written when any of its pieces is.
 */
typedef struct {
    int mod;                    /* index in the module list */
    const char *start, *end;    /* the piece's text */
    const char *label;          /* its label, label_len characters */
    size_t label_len;
    int falls;                  /* execution may run into the next piece */
} Piece;
typedef VEC(Piece) PieceList;

static const char *line_end(const char *p) { const char *e = strchr(p, '\n'); return e ? e + 1 : p + strlen(p); }

/* the line at p holds only a comment (blanks before it) */
static int comment_line(const char *p)
{
    while (*p == ' ' || *p == '\t') p++;
    return *p == ';';
}

/* Whether the code of [s, e) can run off its end: its last instruction is not ret, reti, retn,
 * or a jp or jr without a condition. */
static int falls_through(const char *s, const char *e)
{
    char last[64] = "";
    const char *p = s;
    while (p < e) {
        const char *le = line_end(p), *q = p;
        char ins[64];
        size_t n = 0;
        if (le > e) le = e;
        if (strncmp(q, "rt_", 3) == 0) {            /* skip the label */
            while (q < le && *q != ':') q++;
            if (q < le) q++;
        }
        for (; q < le && *q != ';'; q++) {          /* the code: lower case, blanks collapsed */
            int ch = tolower((unsigned char)*q);
            if (ch == '\t' || ch == '\r' || ch == '\n') ch = ' ';
            if (ch == ' ' && (n == 0 || ins[n - 1] == ' ')) continue;
            if (n < sizeof ins - 1) ins[n++] = (char)ch;
        }
        while (n && ins[n - 1] == ' ') n--;
        ins[n] = 0;
        if (n) strcpy(last, ins);
        p = le;
    }
    if (!strcmp(last, "ret") || !strcmp(last, "reti") || !strcmp(last, "retn")) return 0;
    if ((!strncmp(last, "jp ", 3) || !strncmp(last, "jr ", 3)) && !strchr(last, ',')) return 0;
    return 1;
}

/* Cut module m into pieces; *body is where its first piece starts (the end of its header). */
static void cut_module(const EmbeddedFile *m, int mod, PieceList *pieces, const char **body)
{
    const char *p = m->text, *prev = NULL, *end = m->text + strlen(m->text);
    int first = pieces->n;
    *body = end;
    while (*p) {
        const char *t = p;
        if (strncmp(p, "rt_", 3) == 0) {
            while (token_char((unsigned char)*t)) t++;
            if (*t == ':') {
                Piece pc;
                const char *start = p;
                for (;;) {                          /* take the comment lines just above */
                    const char *q = start;
                    if (q == m->text) break;
                    q--;                            /* the '\n' ending the line above */
                    while (q > m->text && q[-1] != '\n') q--;
                    if (q == prev || !comment_line(q)) break;
                    start = q;
                }
                if (pieces->n > first) pieces->a[pieces->n - 1].end = start;
                else *body = start;
                pc.mod = mod; pc.start = start; pc.end = end;
                pc.label = p; pc.label_len = (size_t)(t - p); pc.falls = 1;
                VEC_PUSH(*pieces, pc);
                prev = p;
            }
        }
        p = line_end(p);
    }
}

static void gen_runtime(G *g)
{
    static const char *builtin[] = { "rt_exit", "rt_bsp", "rt_sp0", "rt_rp", "rt_bp", NULL };
    const Platform *pl = g->p->plat;
    NameList need = { 0 };
    VEC(const EmbeddedFile *) mods = { 0 };     /* the generic modules, then the machine's */
    PieceList pieces = { 0 };
    const char **body;
    char *in;
    int i, j, k;
    {
        const EmbeddedDir *shared = cpu_rt(pl->cpu), *own = platform_rt(pl);
        for (j = 0; j < shared->n; j++) VEC_PUSH(mods, &shared->files[j]);
        for (j = 0; j < own->n; j++) VEC_PUSH(mods, &own->files[j]);
    }
    body = xcalloc((size_t)mods.n + 1, sizeof *body);
    for (j = 0; j < mods.n; j++) cut_module(mods.a[j], j, &pieces, &body[j]);
    for (k = 0; k < pieces.n; k++) pieces.a[k].falls = falls_through(pieces.a[k].start, pieces.a[k].end);
    in = xcalloc((size_t)pieces.n + 1, 1);
    if (g->o.s) scan_rt(g->o.s, g->o.s + strlen(g->o.s), &need);
    for (i = 0; i < need.n; i++) {              /* need grows as pieces are taken */
        size_t n = strlen(need.a[i]);
        int is_builtin = 0, at = -1;
        for (j = 0; builtin[j]; j++) if (strcmp(builtin[j], need.a[i]) == 0) is_builtin = 1;
        if (is_builtin) continue;
        for (k = 0; k < pieces.n && at < 0; k++)
            if (pieces.a[k].label_len == n && strncmp(pieces.a[k].label, need.a[i], n) == 0) at = k;
        if (at < 0) {
            Loc l = { NULL, 0, 0 };
            diag_error(l, "no runtime module of target %s provides %s", pl->name, need.a[i]);
            continue;
        }
        for (k = at; k < pieces.n && !in[k]; k++) {     /* the piece, and those it runs into */
            in[k] = 1;
            scan_rt(pieces.a[k].start, pieces.a[k].end, &need);
            if (!pieces.a[k].falls || k + 1 >= pieces.n || pieces.a[k + 1].mod != pieces.a[k].mod) break;
        }
    }
    buf_puts(&g->o, "\n; ======== runtime library ========\n");
    for (j = 0; j < mods.n; j++) {
        int any = 0;
        for (k = 0; k < pieces.n; k++) if (pieces.a[k].mod == j && in[k]) any = 1;
        if (!any) continue;
        buf_printf(&g->o, "\n; ---- %s\n", mods.a[j]->name);
        put_range(&g->o, mods.a[j]->text, (size_t)(body[j] - mods.a[j]->text));
        for (k = 0; k < pieces.n; k++)
            if (pieces.a[k].mod == j && in[k]) put_range(&g->o, pieces.a[k].start, (size_t)(pieces.a[k].end - pieces.a[k].start));
    }
    for (i = 0; i < need.n; i++) free(need.a[i]);
    free(need.a);
    free(in);
    free(body);
    free(pieces.a);
    free(mods.a);
}

/* ---------------------------------------------------------------- program */

static int z80_generate(Program *p, Analysis *an, FILE *out)
{
    G g;
    int i;
    const char *const *l;
    Buf head = { 0 };
    memset(&g, 0, sizeof g);
    g.p = p;
    opt_size_g = p->opt_size;
    g.an = an;
    g.out = &g.o;

    for (i = 0; i < an->code.n; i++) {
        Def *d = an->code.a[i]->def;
        int j;
        for (j = 0; d && j < d->code.n; j++)
            if (d->code.a[j].op == I_PRIM && d->code.a[j].a == P_CATCH) g.catching = 1;
    }
    stack_effects(p, an);
    for (i = 0; i < an->code.n; i++) gen_word(&g, an->code.a[i]);
    buf_puts(&g.o, "\n; ======== data ========\n");
    gen_data(&g);
    gen_strings(&g);
    if (g.vars.n) {
        buf_puts(&g.o, "\n; ---- return addresses, >R cells and loop parameters\n");
        buf_puts(&g.o, g.vars.s);
    }
    gen_runtime(&g);

    buf_printf(&head, "; Generated by pkforth " PKFORTH_VERSION ". Assemble with: z88dk-z80asm -b file.asm\n");
    buf_printf(&head, "; Data stack: SP, top of stack in HL. Entry word: %s\n", p->entry->name);
    buf_printf(&head, "; Target: %s\n\n", p->plat->desc);
    if (p->plat->include) buf_printf(&head, "        include \"%s\"\n", p->plat->include);
    buf_printf(&head, "        org     %04Xh\n\n", p->org);
    buf_puts(&head, "; ======== start: set up the stacks, run the entry word, return ========\n");
    buf_puts(&head, "forth_start:\n");
    buf_puts(&head, "        ld      (rt_bsp), sp            ; BASIC / monitor stack\n");
    for (l = p->plat->start; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        ld      hl, 0\n");
    buf_puts(&head, "        push    hl                      ; a spare cell under the empty stack\n");
    buf_puts(&head, "        ld      (rt_sp0), sp\n");
    if (an->uses_rstack) {
        buf_printf(&head, "        ld      hl, %d\n", -p->dstack);
        buf_puts(&head, "        add     hl, sp\n");
        buf_puts(&head, "        ld      (rt_rp), hl             ; return stack below the data stack\n");
    }
    if (strstr(g.o.s, "rt_bp")) {       /* BASIC's numbers: the B-stack below the other stacks */
        buf_printf(&head, "        ld      hl, %d\n", -(p->dstack + (an->uses_rstack ? p->rstack : 0) + 8 * p->bstack + 8));
        buf_puts(&head, "        add     hl, sp\n");
        buf_printf(&head, "        ld      (rt_bp), hl             ; B-stack: %d numbers, rt_bp = the top one\n", p->bstack);
    }
    buf_printf(&head, "        call    %s\n", word_label(&g, p->entry));
    buf_puts(&head, "rt_exit:\n");
    buf_puts(&head, "        ld      sp, (rt_bsp)\n");
    for (l = p->plat->exit; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        ret\n");
    buf_puts(&head, "rt_bsp: defw    0\n");
    buf_puts(&head, "rt_sp0: defw    0\n");
    if (an->uses_rstack || strstr(g.o.s, "rt_rp")) buf_puts(&head, "rt_rp:  defw    0\n");
    if (strstr(g.o.s, "rt_bp")) buf_puts(&head, "rt_bp:  defw    0\n");

    fputs(head.s, out);
    fputs(g.o.s ? g.o.s : "", out);
    fputs("\nforth_end:\n", out);
    buf_free(&head);
    return g_errors ? 1 : 0;
}

const Target target_z80 = { "z80", z80_generate };
