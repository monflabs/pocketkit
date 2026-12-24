/* lh5801_gen.c - code generation for Sharp's LH5801 (the PC-1500's processor): 16-bit cells,
 * high byte first (the LH5801's own order for addresses on its stack and in its
 * instructions). The assembly uses the mnemonics of Sharp's manuals, in the syntax of TASM
 * with Jeff Birt's LH5801 table, which pkforth's own assembler (src/asm/lh5801asm.c) takes.
 *
 * Runtime model (the conventions of rt/lh5801/):
 *   Y      the top of the data stack (TOS)
 *   U      the rest of the data stack, growing UP: U points past the second item, whose high
 *          byte is at U-2 and low byte at U-1. A push is LDA YH / SIN U / LDA YL / SIN U, a
 *          pop DEC U / LDE U / STA YL / LDA (U) / STA YH. rt_sp0 holds U of the empty stack.
 *   S      the return stack: return addresses, and a frame for each word that has >R cells
 *          or DO loops, reserved below the return address. The LH5801 has no indexed
 *          addressing: a frame cell at offset d is reached through X = S + 1 + d.
 *   A, X   scratch: runtime routines may change them (rt_emit keeps X, Y and U).
 *
 * The code is plain: one snippet per IR op, most primitives being calls of runtime routines;
 * a peephole pass removes a push followed by a pop. Branches have no direction or size: the
 * assembler picks the forward or backward opcode, and a JMP when the target is far.
 */
#include "../version.h"
#include "../gen/gen.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

typedef struct {
    Gen b;
    Def *d;
    int frame;                  /* bytes of the word's frame on S */
} L;

#define ins(m, ...) gen_ins(&(m)->b, __VA_ARGS__)
#define lab(m, ...) gen_lab(&(m)->b, __VA_ARGS__)
#define val_expr(m, v) gen_val_expr(&(m)->b, v)

/* ---------------------------------------------------------------- helpers */

/* push and pop are written as %push and %pop, for the peephole pass, then expanded */
static void push_tos(L *m) { ins(m, "%%push"); }
static void pop_tos(L *m) { ins(m, "%%pop"); }
static void call(L *m, const char *rt) { ins(m, "SJP     %s", rt); }
static int newk(L *m) { return gen_newlab(&m->b); }
static void klabel(L *m, int k) { gen_klabel(&m->b, k); }

/* X = the address of the frame byte at offset off */
static void frame_x(L *m, int off) { ins(m, "LDX     S"); ins(m, "LDI     A,%d", 1 + off); ins(m, "ADR     X"); }
static int slot_off(int k) { return 2 * k; }
static int idx_off(L *m, int k) { return 2 * (m->d->nslots + 2 * k); }

/* R (X, Y or U) = the address e: TASM evaluates from left to right, without precedence, so
 * an expression other than a name is bracketed */
static void addr_halves(L *m, const char *r, const char *e)
{
    int simple = 1;
    const char *c;
    for (c = e; *c; c++) if (!isalnum((unsigned char)*c) && *c != '_') simple = 0;
    if (simple) { ins(m, "LDI     %sH,%s >> 8", r, e); ins(m, "LDI     %sL,%s & $FF", r, e); }
    else { ins(m, "LDI     %sH,(%s) >> 8", r, e); ins(m, "LDI     %sL,(%s) & $FF", r, e); }
}

/* Y = the cell at X */
static void y_from_x(L *m) { ins(m, "LIN     X"); ins(m, "STA     YH"); ins(m, "LDA     (X)"); ins(m, "STA     YL"); }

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

static void gen_prim(L *m, Prim p, Loc loc)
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
        diag_error(loc, "%s is not implemented in the LH5801 back end yet", prim_info[p].name);
        break;
    }
}

/* ---------------------------------------------------------------- IR ops */

static void prologue(L *m)
{
    if (!m->frame) return;
    ins(m, "LDX     S"); ins(m, "LDI     A,%d", 256 - m->frame); ins(m, "ADR     X"); ins(m, "DEC     XH"); ins(m, "STX     S");
}

static void epilogue(L *m)
{
    if (m->frame) { ins(m, "LDX     S"); ins(m, "LDI     A,%d", m->frame); ins(m, "ADR     X"); ins(m, "STX     S"); }
    ins(m, "RTN");
}

static void jump(L *m, const char *op, int lbl) { ins(m, "%-7s %s__%d", op, m->b.wl, lbl); }

/* returns the IR ops after i that it consumed */
static int gen_ir(L *m, Def *d, int i)
{
    Ir *x = &d->code.a[i];
    switch (x->op) {
    case I_LIT:
        push_tos(m);
        if (x->v.sym) {
            const char *e = val_expr(m, x->v);
            addr_halves(m, "Y", e);
        } else {
            int n = (int)(cell_of(x->v.n) & 0xFFFF);
            ins(m, "LDI     YH,%d", n >> 8); ins(m, "LDI     YL,%d", n & 0xFF);
        }
        break;
    case I_SLIT: {
        const char *e = val_expr(m, x->v);
        push_tos(m); addr_halves(m, "Y", e);
        push_tos(m); ins(m, "LDI     YH,%d", (x->b >> 8) & 0xFF); ins(m, "LDI     YL,%d", x->b & 0xFF);
        break;
    }
    case I_PRIM: gen_prim(m, (Prim)x->a, x->loc); break;
    case I_CALL:
        if (!m->frame && i + 1 < d->code.n && d->code.a[i + 1].op == I_EXIT) {
            ins(m, "JMP     %s", gen_word_label(&m->b, x->w));     /* tail call */
            return 1;
        }
        ins(m, "SJP     %s", gen_word_label(&m->b, x->w));
        break;
    case I_LABEL: lab(m, "%s__%d", m->b.wl, x->a); break;
    case I_BRANCH: jump(m, "BCH", x->a); break;
    case I_0BRANCH: {
        int k = newk(m);
        ins(m, "LDX     Y"); pop_tos(m);
        ins(m, "LDA     XL"); ins(m, "BZR     %s__k%d", m->b.wl, k); ins(m, "LDA     XH");
        klabel(m, k);
        jump(m, "BZS", x->a);
        break;
    }
    case I_DO:                                  /* ( limit index -- ); Z: index = limit */
        frame_x(m, idx_off(m, x->a)); call(m, "rt_do");
        if (x->b) jump(m, "BZS", x->c);         /* ?DO: nothing when index = limit */
        break;
    case I_LOOP: frame_x(m, idx_off(m, x->a)); call(m, "rt_loop"); jump(m, "BZR", x->b); break;
    case I_PLOOP: frame_x(m, idx_off(m, x->a)); call(m, "rt_ploop"); jump(m, "BZR", x->b); break;
    case I_LEAVE: jump(m, "BCH", x->c); break;
    case I_UNLOOP: case I_NOP: break;
    case I_LOOPI: frame_x(m, idx_off(m, x->a)); push_tos(m); y_from_x(m); break;
    case I_RPUSH:
        frame_x(m, slot_off(x->a)); ins(m, "LDA     YH"); ins(m, "SIN     X"); ins(m, "LDA     YL"); ins(m, "STA     (X)"); pop_tos(m);
        break;
    case I_RPOP: case I_RFETCH: frame_x(m, slot_off(x->a)); push_tos(m); y_from_x(m); break;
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

/* %push then %pop on consecutive code lines: nothing. Then the two are expanded. */
static void peephole(Lines *ls)
{
    int changed = 1, i, j;
    while (changed) {
        changed = 0;
        for (i = 0; i < ls->n; i++) {
            if (!is(ls->a[i], "%push")) continue;
            j = lines_next_code(ls, i);
            if (j >= 0 && is(ls->a[j], "%pop")) { line_kill(ls, i); line_kill(ls, j); changed = 1; }
        }
    }
}

static void put_line(Buf *o, const char *l)
{
    const char *op = line_is_code(l) ? line_op(l) : "";
    if (!strcmp(op, "%push")) buf_puts(o, "        LDA     YH\n        SIN     U\n        LDA     YL\n        SIN     U\n");
    else if (!strcmp(op, "%pop")) buf_puts(o, "        DEC     U\n        LDE     U\n        STA     YL\n        LDA     (U)\n        STA     YH\n");
    else { buf_puts(o, l); buf_putc(o, '\n'); }
}

/* ---------------------------------------------------------------- words */

static void gen_word(L *m, Word *w)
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
    m->frame = 2 * (d->nslots + 2 * d->nloops);
    if (m->frame > 254) diag_error(w->loc, "%s: too many >R cells and DO loops for the LH5801 (a frame of %d bytes, at most 254)", w->name, m->frame);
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
        if (ls.a[i][0]) put_line(&m->b.o, ls.a[i]);
    lines_free(&ls);
    buf_free(&body);
    buf_free(&full);
    m->b.out = &m->b.o;
}

/* ---------------------------------------------------------------- program */

static const char *line_end(const char *p) { const char *q = strchr(p, '\n'); return q ? q + 1 : p + strlen(p); }

/* the last instruction of [s, e) is not RTN, RTI, JMP, BCH or STX P */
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
            int ch = toupper((unsigned char)*q);
            if (ch == '\t' || ch == '\r' || ch == '\n') ch = ' ';
            if (ch == ' ' && (n == 0 || t[n - 1] == ' ')) continue;
            if (n < sizeof t - 1) t[n++] = (char)ch;
        }
        while (n && t[n - 1] == ' ') n--;
        t[n] = 0;
        if (n) strcpy(last, t);
        p = le;
    }
    if (!strncmp(last, "RTN", 3) || !strncmp(last, "RTI", 3) || !strncmp(last, "JMP", 3) || !strncmp(last, "BCH", 3)) return 0;
    if (!strcmp(last, "STX P")) return 0;
    return 1;
}

static const char *const lh_builtin[] = { "rt_exit", "rt_bsp", "rt_sp0", NULL };
static const AsmSyntax lh_syntax = { ".byte", ".word", ".byte", lh_builtin, falls_through, NULL, 32 };

static int lh5801_generate(Program *p, Analysis *an, Buf *out)
{
    L m;
    int i;
    const char *const *l;
    Buf head = { 0 };
    memset(&m, 0, sizeof m);
    m.b.p = p;
    m.b.an = an;
    m.b.syn = &lh_syntax;
    m.b.out = &m.b.o;
    for (i = 0; i < an->code.n; i++) gen_word(&m, an->code.a[i]);
    buf_puts(&m.b.o, "\n; ======== data ========\n");
    gen_data(&m.b);
    gen_strings(&m.b);
    gen_runtime(&m.b);

    buf_printf(&head, "; Generated by pkforth " PKFORTH_VERSION ". TASM syntax, with Jeff Birt's LH5801 table (TASM5801.TAB).\n");
    buf_printf(&head, "; LH5801: 16-bit cells. Data stack: TOS in Y, the rest at U (growing up). Return stack: S. Entry word: %s\n",
               p->entry->name);
    buf_printf(&head, "; Target: %s\n\n", p->plat->desc);
    if (p->plat->include) buf_printf(&head, "        include \"%s\"\n", p->plat->include);
    buf_printf(&head, "        .msfirst                        ; .word: the high byte first, as the LH5801 stores it\n");
    buf_printf(&head, "        .org    $%04X\n", p->org);
    if (p->plat->head) for (l = p->plat->head; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "\n");
    buf_puts(&head, "; ======== start: set up the stacks, run the entry word, return ========\n");
    buf_puts(&head, "forth_start:\n");
    buf_puts(&head, "        LDX     S                       ; the caller's stack\n");
    buf_puts(&head, "        LDA     XH\n        STA     (rt_bsp)\n        LDA     XL\n        STA     (rt_bsp+1)\n");
    for (l = p->plat->start; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        LDA     UH                      ; the empty data stack\n");
    buf_puts(&head, "        STA     (rt_sp0)\n        LDA     UL\n        STA     (rt_sp0+1)\n");
    buf_puts(&head, "        LDI     YH,0                    ; the cell under it, in Y\n        LDI     YL,0\n");
    buf_printf(&head, "        SJP     %s\n", gen_word_label(&m.b, p->entry));
    buf_puts(&head, "rt_exit:\n");
    buf_puts(&head, "        LDA     (rt_bsp)\n        STA     XH\n        LDA     (rt_bsp+1)\n        STA     XL\n        STX     S\n");
    for (l = p->plat->exit; *l; l++) buf_printf(&head, "%s\n", *l);
    buf_puts(&head, "        RTN\n");
    buf_puts(&head, "rt_bsp: .word   0\n");
    buf_puts(&head, "rt_sp0: .word   0\n");

    buf_puts(out, head.s);
    buf_puts(out, m.b.o.s ? m.b.o.s : "");
    buf_puts(out, "\nforth_end:\n");
    buf_free(&head);
    return g_errors ? 1 : 0;
}

const Target target_lh5801 = { "lh5801", lh5801_generate };
