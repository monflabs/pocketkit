/* compile.c - outer interpreter, dictionary, control flow and defining words.
 *
 * Code outside definitions is executed at compile time by eval.c. Code inside
 * definitions becomes IR (ir/ir.h). The return stack is modelled statically: every >R
 * cell gets a slot number, every DO loop a loop number, so back ends can keep them in
 * registers or fixed memory.
 */
#include "compile.h"
#include "../fmath.h"
#include "../platform.h"
#include "source.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

static const struct { const char *name; int imm; } special_info[S__COUNT] = {
#define SP(id, name, imm) { name, imm },
    SPECIAL_LIST
#undef SP
};

/* ---------------------------------------------------------------- dictionary */

static Word *word_new(Compiler *c, const char *name, WordKind kind)
{
    Program *p = c->p;
    Word *w = xcalloc(1, sizeof *w);
    unsigned h;
    w->name = xstrdup(name);
    w->kind = kind;
    w->id = p->words.n;
    w->loc = c->loc;
    w->from_prelude = c->in_prelude;
    VEC_PUSH(p->words, w);
    if (*name) {
        h = str_hash_ci(name) & 4095u;
        w->next_same = c->buckets[h];      /* chain: newest first, all names in the bucket */
        c->buckets[h] = w;
    }
    return w;
}

Word *dict_find(Compiler *c, const char *name)
{
    Word *w = c->buckets[str_hash_ci(name) & 4095u];
    for (; w; w = w->next_same)
        if (str_ieq(w->name, name) && !(w == c->cur && c->state && w->kind == W_COLON && c->cur == c->colon_word))
            return w;                       /* the word being defined is hidden until ; */
    return NULL;
}

void compiler_init(Compiler *c, Program *p)
{
    int i;
    memset(c, 0, sizeof *c);
    c->p = p;
    c->base = 10;
    p->dsym = sym_new(p, SYM_DATA);
    p->dsym->name = "forth_data";
    for (i = 0; i < P__COUNT; i++) {
        Word *w = word_new(c, prim_info[i].name, W_PRIM);
        w->prim = (Prim)i;
    }
    for (i = 0; i < S__COUNT; i++) {
        Word *w = word_new(c, special_info[i].name, W_SPECIAL);
        w->special = i;
        w->immediate = special_info[i].imm;
    }
    {   /* interpreter words that cannot exist in compiled code */
        static const char *unsup[] = { "INTERPRET", "REPL", "FIND", "FIND-WORD", "WORDS", "NUMBER",
            "PARSE", "PARSE-NAME", "PARSE-WORD", "WORD", "REFILL", "SOURCE", ">IN", "STATE", "QUIT",
            "FORGET", "MARKER", "ANEW", ":NONAME", "TEXT", "SKIPS", "NFA,", "CFA,", "CFA:,",
            "HIDE", "REVEAL", "LASTXT", "SEE", "DUMP", "?COMP", "?SYS", "FENCE", "CONTEXT",
            "CURRENT", "DEFINITIONS", "VOCABULARY", "FORTH", "UNUSED", "NAME>", ">NAME",
            "L>NAME", "NAME>STRING", "2,", NULL };
        for (i = 0; unsup[i]; i++) {
            Word *w = word_new(c, unsup[i], W_SPECIAL);
            w->special = S_UNSUPPORTED;
        }
    }
}

unsigned char *hram_at(Compiler *c, unsigned long a, int n)
{
    unsigned long base = a & ~0xFFFFUL;
    int i;
    if ((a & 0xFFFF) + (unsigned long)n > 0x10000) return NULL;
    for (i = 0; i < c->nhram; i++)
        if (c->hram[i].base == base) return &c->hram[i].mem[a - base];
    if (c->nhram == HRAM_BANKS) return NULL;
    c->hram[c->nhram].base = base;
    c->hram[c->nhram].mem = xcalloc(0x10000, 1);
    return &c->hram[c->nhram++].mem[a - base];
}

/* the memory that depends on the CPU, once it is selected (cpu_select) */
void compiler_start(Compiler *c)
{
    Program *p = c->p;
    p->dcap = 2 * cpu->data_max;            /* addresses past HERE can still be read */
    p->dmem = xcalloc((size_t)p->dcap + 8, 1);
    p->dreloc = xcalloc((size_t)p->dcap + 8, sizeof(Sym *));
}

/* ---------------------------------------------------------------- data space */

int data_here(Compiler *c) { return c->p->dsize; }

void data_allot(Compiler *c, int n)
{
    if (c->p->dsize + n < 0 || c->p->dsize + n > cpu->data_max) diag_fatal(c->loc, "data space overflow");
    c->p->dsize += n;
}

void data_comma(Compiler *c, Value v)
{
    eval_store(c, val_addr(c->p->dsym, c->p->dsize), v);
    data_allot(c, cell_bytes());
}

/* ALIGN: HERE to the CPU's alignment of cells (nothing on the Z80) */
void data_align(Compiler *c)
{
    int r = c->p->dsize % cpu->align;
    if (r) data_allot(c, cpu->align - r);
}

/* ---------------------------------------------------------------- emitting IR */

static Ir *emit(Compiler *c, IrOp op)
{
    if (!c->def) diag_fatal(c->loc, "internal: no definition");
    if (op == I_LABEL) c->unlooped = 0;     /* code after UNLOOP ... EXIT is dead until a label */
    {
        Ir *x = def_emit(c->def, op, c->loc);
        if (op == I_LABEL) c->dead = 0;
        else if (op == I_EXIT || op == I_BRANCH || op == I_LEAVE) c->dead = 1;
        return x;
    }
}

void compile_lit(Compiler *c, Value v) { emit(c, I_LIT)->v = v; }

/* The data address of a CREATE word or a VALUE: a literal tagged with the word, so that
 * callgraph.c keeps only that word's area (see mark_sym_at) */
static void compile_addr(Compiler *c, Word *w)
{
    Ir *x = emit(c, I_LIT);
    x->v = w->val;
    x->w = w;
}

static void emit_prim(Compiler *c, Prim p) { emit(c, I_PRIM)->a = p; }

static void rpush(Compiler *c)
{
    emit(c, I_RPUSH)->a = c->rdepth++;
    if (c->rdepth > c->def->nslots) c->def->nslots = c->rdepth;
}

static void rpop(Compiler *c, IrOp op)
{
    if (c->rdepth == 0)
        diag_error(c->loc, "return stack used across definitions (R> or R@ without >R here); not supported");
    else if (op == I_RPOP) emit(c, I_RPOP)->a = --c->rdepth;
    else emit(c, I_RFETCH)->a = c->rdepth - 1;
}

static void compile_prim(Compiler *c, Prim p)
{
    switch (p) {
    case P_TOR: rpush(c); break;
    case P_RFROM: rpop(c, I_RPOP); break;
    case P_RFETCH: rpop(c, I_RFETCH); break;
    case P_RDROP: rpop(c, I_RPOP); emit_prim(c, P_DROP); break;
    case P_DUPTOR: emit_prim(c, P_DUP); rpush(c); break;
    case P_TWOTOR: emit_prim(c, P_SWAP); rpush(c); rpush(c); break;
    case P_TWORFROM: rpop(c, I_RPOP); rpop(c, I_RPOP); emit_prim(c, P_SWAP); break;
    case P_TWORFETCH:
        if (c->rdepth < 2) { diag_error(c->loc, "2R@ needs two cells pushed in this definition"); break; }
        emit(c, I_RFETCH)->a = c->rdepth - 2;
        emit(c, I_RFETCH)->a = c->rdepth - 1;
        break;
    default: emit_prim(c, p); break;
    }
}

/* the execution token of a DEFER on the stack: the address of its action's cell, after its
 * jump ("jp xt"), or apart from it */
static void compile_defer_cell(Compiler *c)
{
    if (!cpu->defer_oplen) { emit_prim(c, P_DEFERCELL); return; }
    compile_lit(c, val_num(cpu->defer_oplen));
    emit_prim(c, P_PLUS);
}

/* Append a reference to w (its compilation semantics for a non-immediate word). */
void compile_ref(Compiler *c, Word *w)
{
    switch (w->kind) {
    case W_PRIM: compile_prim(c, w->prim); break;
    case W_COLON: emit(c, I_CALL)->w = w; break;
    case W_CONST: compile_lit(c, w->val); break;
    case W_2CONST: compile_lit(c, w->val); compile_lit(c, w->val2); break;
    case W_CREATE:
        compile_addr(c, w);
        if (w->does) emit(c, I_CALL)->w = w->does;
        break;
    case W_VALUE: compile_addr(c, w); emit_prim(c, P_FETCH); break;
    case W_2VALUE: compile_addr(c, w); emit_prim(c, P_TWOFETCH); break;
    case W_DEFER: emit(c, I_CALL)->w = w; break;
    case W_CODE: emit(c, I_CALL)->w = w; break;     /* not reached: a block has no name */
    case W_SPECIAL:
        if (w->special == S_UNSUPPORTED) diag_error(c->loc, "%s is an interpreter word: not available in compiled code", w->name);
        else if (w->special == S_ABORT) { compile_lit(c, val_num(-1)); emit_prim(c, P_THROW); }
        else if (w->special == S_DEFERSTORE || w->special == S_DEFERFETCH) {
            compile_defer_cell(c);
            emit_prim(c, w->special == S_DEFERSTORE ? P_STORE : P_FETCH);
        }
        else emit(c, I_SPECIAL)->a = w->special;     /* runs when the definition is executed (at compile time) */
        break;
    }
}

/* ---------------------------------------------------------------- helpers */

/* the word read by parse_name_word, parse_new_name and CHAR: valid until the next */
static Buf tokbuf;

/* "undefined word X", or "X is only available with --target g850" for a word of another
 * target's prelude */
static const struct { const char *name; Prim p; } bcd_alias[] = {
    { "F+", P_BPLUS }, { "F-", P_BMINUS }, { "F*", P_BSTAR }, { "F/", P_BSLASH }, { "F**", P_BPOW },
    { "FMOD", P_BMOD }, { "FNEGATE", P_BNEGATE }, { "FABS", P_BABS }, { "FLOOR", P_BINT },
    { "FSGN", P_BSGN }, { "FPI", P_BPI }, { "FSQRT", P_BSQR }, { "FSIN", P_BSIN }, { "FCOS", P_BCOS },
    { "FTAN", P_BTAN }, { "FASIN", P_BASN }, { "FACOS", P_BACS }, { "FATAN", P_BATN }, { "FLN", P_BLN },
    { "FLOG", P_BLOG }, { "FEXP", P_BEXP }, { "FALOG", P_BTEN }, { "FCUR", P_BCUR }, { "FSQU", P_BSQU },
    { "FCUB", P_BCUB }, { "FRCP", P_BRCP }, { "FFACT", P_BFACT }, { "FRND", P_BRND }, { "FDEG", P_BDEG },
    { "FDMS", P_BDMS }, { "FSINH", P_BHSN }, { "FCOSH", P_BHCS }, { "FTANH", P_BHTN },
    { "FASINH", P_BAHS }, { "FACOSH", P_BAHC }, { "FATANH", P_BAHT }, { "DEGREE", P_DEGREE },
    { "RADIAN", P_RADIAN }, { "GRAD", P_GRAD }, { "F=", P_BEQ }, { "F<>", P_BNE }, { "F<", P_BLT },
    { "F>", P_BGT }, { "F<=", P_BLE }, { "F>=", P_BGE }, { "F0=", P_BZEQ }, { "F0<", P_BZLT },
    { "S>F", P_STOB }, { "F>S", P_BTOS }, { "FDUP", P_BDUP }, { "FDROP", P_BDROP }, { "FSWAP", P_BSWAP },
    { "FOVER", P_BOVER }, { "F@", P_BLIT }, { "F!", P_BFSTORE }, { "FDEPTH", P_BDEPTH }, { NULL, P__COUNT }
};

static void undefined(Loc l, const char *what, const char *name)
{
    char buf[200];
    int i;
    /* the string words of lib/targets/<name>/bcd.fs, and the routines they call; the F words
     * that a target has no routine for are in Forth in its file */
    static const struct { const char *name, *routine; } bcd_only[] = {
        { "STR$", "rt_b_tostr" }, { "VAL", "rt_b_val" }, { "HEX$", "rt_b_hexs" }, { "DMS$", "rt_b_dmss" }, { NULL, NULL } };
    const char *routine = NULL;
    for (i = 0; bcd_only[i].name; i++) if (str_ieq(bcd_only[i].name, name)) routine = bcd_only[i].routine;
    for (i = 0; bcd_alias[i].name; i++) if (str_ieq(bcd_alias[i].name, name)) routine = "rt_b_add";
    if (routine) {
        diag_error(l, "%s is only available with --float bcd (%s)", name, platforms_providing(routine, buf, sizeof buf));
        return;
    }
    if (platforms_defining(name, buf, sizeof buf)) diag_error(l, "%s is only available with %s", name, buf);
    else if (what) diag_error(l, "%s: undefined word %s", what, name);
    else diag_error(l, "undefined word %s", name);
}

static Word *parse_name_word(Compiler *c, const char *what)
{
    Word *w;
    Loc l;
    if (!lex_word(&c->lx, &tokbuf, &l)) diag_fatal(c->loc, "%s: name expected", what);
    w = dict_find(c, tokbuf.s);
    if (!w) {
        undefined(l, what, tokbuf.s);
        diag_fatal(l, "cannot go on");
    }
    return w;
}

/* [DEFINED] and [UNDEFINED]: the word exists, and this target has it (a machine word that the
 * target's modules do not provide counts as undefined) */
static int word_defined(Compiler *c)
{
    Word *w;
    if (!lex_word(&c->lx, &tokbuf, NULL)) diag_fatal(c->loc, "[DEFINED]: name expected");
    w = dict_find(c, tokbuf.s);
    if (w && w->kind == W_PRIM && (prim_info[w->prim].flags & PF_MACHINE)
        && !platform_provides(c->p->plat, prim_needs(w->prim)))
        return 0;
    if (w && w->kind == W_PRIM && (prim_info[w->prim].flags & PF_SEGMENTS) && !cpu->segments) return 0;
    return w != NULL;
}

/* skip source up to the [THEN] (or, with at_else, the [ELSE]) that matches, nested [IF]s
 * included; comments are skipped whole, so a [THEN] in one does not count */
static int skip_cond(Compiler *c, int at_else)    /* 1 if it stopped at the [THEN] */
{
    Loc start = c->loc;
    int depth = 0;
    for (;;) {
        if (!lex_word(&c->lx, &tokbuf, NULL)) diag_fatal(start, "[IF] without [THEN]");
        if (str_ieq(tokbuf.s, "[IF]")) depth++;
        else if (str_ieq(tokbuf.s, "[ELSE]")) { if (!depth && at_else) return 0; }
        else if (str_ieq(tokbuf.s, "[THEN]")) { if (!depth) return 1; depth--; }
        else if (!strcmp(tokbuf.s, "\\")) lex_skip_line(&c->lx);
        else if (!strcmp(tokbuf.s, "(")) { Buf b = { 0 }; lex_parse(&c->lx, ')', &b); buf_free(&b); }
    }
}

/* CODE's line: Forth comments only. The first ( ) group that is not a ( F: ) or ( R: ) one is
 * the stack effect: *in and *out are its items before and after --, and 1 is returned; 0 if
 * there is none. */
static int code_effect(Compiler *c, const char *s, int *in, int *out)
{
    int found = 0;
    for (;;) {
        const char *e = NULL, *p;
        int n = 0, before = -1, words = 0;
        while (*s == ' ' || *s == '\t') s++;
        if (!*s) break;
        if (*s == '\\' && (s[1] == 0 || isspace((unsigned char)s[1]))) break;
        if (*s != '(' || !(s[1] == 0 || isspace((unsigned char)s[1])) || !(e = strchr(s, ')')))
            diag_fatal(c->loc, "CODE: only comments may follow it on its line; the assembly starts on the next line");
        for (p = s + 1; p < e;) {
            const char *w;
            while (p < e && isspace((unsigned char)*p)) p++;
            if (p >= e) break;
            for (w = p; p < e && !isspace((unsigned char)*p); p++) ;
            if (!words++ && (!strncmp(w, "F:", 2) || !strncmp(w, "R:", 2)) && p - w == 2) { n = -1; break; }
            if (p - w == 2 && w[0] == '-' && w[1] == '-') before = n; else n++;
        }
        if (n >= 0 && !found) {
            if (before < 0) diag_fatal(c->loc, "CODE: the stack effect ( before -- after ) has no --");
            *in = before; *out = n - before; found = 1;
        }
        s = e + 1;
    }
    return found;
}

/* CODE ... END-CODE: the lines between, as they are */
static int asm_ieq_ext(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    return !*a && !*b;
}

/* 1 if the last part of the path or URL ref has an extension; ext: that extension (".asm") */
static int has_ext(const char *ref, const char *ext)
{
    const char *base = ref, *p, *dot;
    for (p = ref; *p; p++)
        if (*p == '/' || *p == '\\') base = p + 1;
    dot = strrchr(base, '.');
    if (!dot || dot == base) return 0;
    return !ext || asm_ieq_ext(dot, ext);
}

/* INCLUDE ref: a path, relative to the including file unless absolute, or a URL (source.c);
 * then in the -I folders. A name without an extension is tried as it is, then with .fs. */
static void include(Compiler *c, const char *ref)
{
    const char *from = c->lx.src ? c->lx.src->name : NULL;
    int depth = 0, i, n = src_is_url(ref) || src_is_absolute(ref) ? 0 : c->incdirs.n;
    Buf tried = { 0 };
    Src *s;
    for (s = c->lx.src; s; s = s->prev) depth++;
    if (depth > 64) diag_fatal(c->loc, "INCLUDE %s: files included 64 deep: does a file include itself?", ref);
    if (has_ext(ref, ".asm"))
        diag_fatal(c->loc, "INCLUDE %s: INCLUDE takes Forth source; put assembly between CODE and END-CODE (5.b)", ref);
    for (i = -1; i < n; i++) {
        char *base, *cand[2];
        int k;
        if (i < 0) base = src_resolve(from, ref);
        else { Buf b = { 0 }; buf_printf(&b, "%s/%s", c->incdirs.a[i], ref); base = b.s; }
        cand[0] = base;
        cand[1] = NULL;
        if (!has_ext(base, NULL)) { Buf b = { 0 }; buf_printf(&b, "%s.fs", base); cand[1] = b.s; }
        for (k = 0; k < 2 && cand[k]; k++) {
            char *name, *text;
            int missing;
            const char *why;
            text = src_load(cand[k], &name, &missing, &why);
            if (text) {
                lex_push_text(&c->lx, name, text);
                free(text);
                free(name);
                free(cand[0]);
                free(cand[1]);
                buf_free(&tried);
                return;
            }
            if (!missing) diag_fatal(c->loc, "INCLUDE %s: %s", cand[k], why);
            buf_printf(&tried, "%s%s", tried.n ? ", " : "", cand[k]);
        }
        free(cand[0]);
        free(cand[1]);
    }
    diag_fatal(c->loc, "INCLUDE %s: not found (looked for %s)", ref, tried.s);
}

static void code_block(Compiler *c)
{
    Program *p = c->p;
    Buf line = { 0 }, text = { 0 };
    Loc at = c->loc;
    int in = 0, out = 0, has = 0, labels = 0;
    Word *w;
    if (c->state == 0 && c->def) diag_fatal(at, "CODE between [ and ]: put it in the definition, or outside definitions");
    lex_line(&c->lx, &line);                        /* the rest of CODE's line */
    has = code_effect(c, line.s, &in, &out);
    if (c->state && !has) diag_fatal(at, "CODE in a definition needs its stack effect on its line: CODE ( before -- after )");
    if (!c->state && has) diag_fatal(at, "CODE outside definitions is global code, with no stack effect: call it from a CODE block in a definition");
    for (;;) {
        if (lex_line_starts(&c->lx, "END-CODE")) break;
        if (!lex_line(&c->lx, &line)) diag_fatal(at, "CODE without END-CODE");
        if (line.s[0] && line.s[0] != ' ' && line.s[0] != '\t' && line.s[0] != ';' && line.s[0] != '*') labels = 1;
        buf_puts(&text, line.s);
        buf_putc(&text, '\n');
    }
    buf_free(&line);
    w = word_new(c, "", W_CODE);
    w->name = xstrdup("CODE");
    w->loc = at;
    w->code = text.s ? text.s : xstrdup("");
    w->code_in = in;
    w->code_out = out;
    w->code_labels = labels;
    w->code_global = !c->state;
    w->code_id = p->codes.n;
    VEC_PUSH(p->codes, w);
    if (c->state) emit(c, I_CALL)->w = w;
}

static char *parse_new_name(Compiler *c, const char *what)
{
    if (!lex_word(&c->lx, &tokbuf, NULL)) diag_fatal(c->loc, "%s: name expected", what);
    return tokbuf.s;
}

static void cf_push(Compiler *c, int kind, int label)
{
    CfEntry *e;
    if (c->ncf >= 128) diag_fatal(c->loc, "control structures nested too deeply");
    e = &c->cf[c->ncf++];
    memset(e, 0, sizeof *e);
    e->kind = kind;
    e->label = label;
    e->rdepth = e->rdepth0 = c->rdepth;
    e->dead = c->dead;
    e->loc = c->loc;
}

static CfEntry cf_pop(Compiler *c, int kind, const char *what)
{
    CfEntry e;
    if (c->ncf == 0 || c->cf[c->ncf - 1].kind != kind) {
        diag_error(c->loc, "%s: unbalanced control structure", what);
        memset(&e, 0, sizeof e);
        e.kind = kind;
        e.label = def_label(c->def);
        return e;
    }
    e = c->cf[--c->ncf];
    if (kind == CF_ORIG) {
        /* THEN, ELSE, REPEAT: the paths that meet must have the same >R depth; a path that
           ended with EXIT or a jump does not count */
        if (c->dead) c->rdepth = e.rdepth;
        else if (!e.dead && e.rdepth != c->rdepth)
            diag_error(c->loc, "%s: >R / R> not balanced on the paths that meet here", what);
        if (e.rdepth != e.rdepth0) c->def->rsplit = 1;
        return e;
    }
    if (e.rdepth != c->rdepth) diag_error(c->loc, "%s: >R / R> not balanced inside the control structure", what);
    return e;
}

static int innermost_loop(Compiler *c, int n, const char *what)
{
    int i;
    for (i = c->ncf - 1; i >= 0; i--)
        if (c->cf[i].kind == CF_DO && n-- == 0) return i;
    diag_error(c->loc, "%s outside a DO loop", what);
    return -1;
}

static void need_compiling(Compiler *c, const char *what)
{
    if (!c->state) diag_fatal(c->loc, "%s is only valid inside a definition", what);
}

static void emit_break(Compiler *c)
{
    if (c->p->brk_mode >= 1) emit(c, I_BREAK);
}

static void start_def(Compiler *c, Word *w)
{
    c->cur = w;
    c->def = w->def = def_new();
    c->state = 1;
    c->rdepth = 0;
}

static Value parse_string_value(Compiler *c, char delim, int *len)
{
    Buf b = { 0 };
    Sym *s;
    if (!lex_parse(&c->lx, delim, &b)) diag_error(c->loc, "missing closing %c", delim);
    if (b.n > 255) diag_error(c->loc, "string longer than 255 characters");
    s = sym_str(c->p, (unsigned char *)(b.s ? b.s : ""), (int)b.n);
    *len = (int)b.n;
    buf_free(&b);
    return val_addr(s, 0);
}

/* ---------------------------------------------------------------- compiler words */

/* ---------------------------------------------------------------- BASIC's numbers and variables */

/* A float literal of --float bcd, into BASIC's 8-byte BCD form: an optional sign, digits
 * with an optional point, then an optional exponent (E, e, D or d, an optional sign, digits
 * or none), as >FLOAT. As BASIC reads a number, the digits after the tenth are dropped (not
 * rounded), and a number below 1E-99 is 0. NULL, or why it is not a number. The form is the
 * machine's (Platform.basic). G850: the exponent in 3 digits (1000 + e when it is negative), then
 * the sign (8: negative), 4 bits each. PC-1500: the exponent, a signed byte, then the sign, 80h or
 * 0. Then the digits, two per byte. */
static const char *bcd_parse(const Platform *pl, const char *t, unsigned char out[8])
{
    char dig[64];
    int nd = 0, dp = -1, neg = 0, lz, e10, i, ex = 0, exneg = 0, any = 0, E;
    memset(out, 0, 8);
    if (*t == '-' || *t == '+') neg = *t++ == '-';
    for (; *t; t++) {
        if (isdigit((unsigned char)*t)) { if (nd < 60) dig[nd++] = (char)(*t - '0'); else if (dp < 0) return "too many digits"; any = 1; }
        else if (*t == '.' && dp < 0) dp = nd;
        else break;
    }
    if (!any) return "digits expected";
    if (dp < 0) dp = nd;
    if (*t == 'E' || *t == 'e' || *t == 'D' || *t == 'd') {
        t++;
        if (*t == '-' || *t == '+') exneg = *t++ == '-';
        for (; isdigit((unsigned char)*t); t++) if (ex < 1000) ex = ex * 10 + (*t - '0');
    }
    if (*t) return "not a number";
    for (lz = 0; lz < nd && !dig[lz]; lz++) ;
    if (lz == nd) return NULL;                          /* 0 */
    e10 = dp - lz - 1 + (exneg ? -ex : ex);
    if (e10 > 99) return "out of range (more than 9.999999999E99)";
    if (e10 < -99) return NULL;                         /* below 1E-99: 0, as BASIC */
    E = e10 < 0 ? 1000 + e10 : e10;
    if (pl->basic == BASIC_PC1500) {
        out[0] = (unsigned char)e10;
        out[1] = neg ? 0x80 : 0;
    } else {
        out[0] = (unsigned char)((E / 100) << 4 | (E / 10 % 10));
        out[1] = (unsigned char)((E % 10) << 4 | (neg ? 8 : 0));
    }
    for (i = 0; i < 10 && lz + i < nd; i++)
        out[2 + i / 2] |= (unsigned char)(dig[lz + i] << (i % 2 ? 0 : 4));
    return NULL;
}

/* A BASIC variable, as named after B@ B! DIM BERASE: A, A$ (fixed), AB, A1, AB$ (dynamic),
 * C() C(,) AB$() ... (arrays), and for DIM a string length: C$()*20 */
typedef struct {
    int fixed;          /* A-Z or A$-Z$: addr is its address */
    int addr;
    int str;            /* a string variable */
    int dims;           /* 0 scalar, 1 or 2 for an array */
    int len;            /* DIM ... *len, 0 = BASIC's default */
    int n0, n1;         /* BASIC's encoded name (dynamic and arrays) */
    char text[4];       /* the name as BASIC writes it, without the parentheses: "AB$" */
} BName;

static BName basic_name(Compiler *c, const char *what)
{
    static Buf tokb;                    /* the name read, valid until the next */
    const char *t, *tok;
    BName b;
    memset(&b, 0, sizeof b);
    if (!lex_word(&c->lx, &tokb, NULL)) diag_fatal(c->loc, "%s: the name of a BASIC variable expected", what);
    t = tok = tokb.s;
    if (!isalpha((unsigned char)*t)) goto bad;
    b.n0 = toupper((unsigned char)*t++);
    if (isalnum((unsigned char)*t)) b.n1 = toupper((unsigned char)*t++);
    if (*t == '$') { b.str = 1; t++; }
    if (*t == '(') {
        t++;
        b.dims = 1;
        if (*t == ',') { b.dims = 2; t++; }
        if (*t++ != ')') goto bad;
        if (*t == '*' && b.str && isdigit((unsigned char)t[1])) {
            b.len = atoi(t + 1);
            for (t++; isdigit((unsigned char)*t); t++) ;
            if (b.len < 1 || b.len > 255) diag_fatal(c->loc, "%s %s: a string length of 1 to 255", what, tok);
        }
    }
    if (*t) goto bad;
    {
        char *o = b.text;
        *o++ = (char)b.n0;
        if (b.n1) *o++ = (char)b.n1;
        if (b.str) *o++ = '$';
        *o = 0;
    }
    if (c->p->plat->basic == BASIC_PC1500) {
        if (b.len > 80) diag_fatal(c->loc, "%s %s: a string length of 1 to 80", what, tok);
        if (!b.n1 && !b.dims) {                 /* 26 numbers of 8 bytes, 26 strings of 16 */
            int n = b.n0 - 'A';
            b.fixed = 1;
            b.addr = !b.str ? 0x7900 + 8 * n : n < 4 ? 0x78C0 + 16 * n : n < 15 ? 0x7650 + 16 * (n - 4) : 0x7750 + 16 * (n - 15);
            return b;
        }
        /* its second byte: the letter, the digit - 20h or 0, + 20h for a string, + 80h for an array */
        if (isdigit(b.n1)) b.n1 -= 0x20;
        b.n1 += (b.str ? 0x20 : 0) + (b.dims ? 0x80 : 0);
        return b;
    }
    if (!b.n1 && !b.dims) {                     /* A-Z, A$-Z$: 8 bytes each from 78C8h down */
        b.fixed = 1;
        b.addr = 0x78C8 - 8 * (b.n0 - 'A');
        return b;
    }
    /* BASIC's encoding of the second byte: + 40h for a two-letter string, 20h for a one-letter
     * string (only arrays), + 80h for an array, modulo 256 */
    b.n1 = (b.n1 + (b.str ? (b.n1 ? 0x40 : 0x20) : 0) + (b.dims ? 0x80 : 0)) & 0xFF;
    return b;
bad:
    diag_fatal(c->loc, "%s %s: not a BASIC variable (A, A$, AB, AB$, C(), C(,), C$() ...)", what, tok);
    return b;
}

/* a primitive of a parsing word: b names the word for the errors of other targets (callgraph.c) */
static void emit_bprim(Compiler *c, Prim p, int word) { Ir *x = emit(c, I_PRIM); x->a = p; x->b = word; }
enum { BW_FETCH = 1, BW_STORE, BW_DIM, BW_ERASE };

/* DIM and BERASE: the name as text, for BASIC's handlers: length, characters, string length;
 * on the PC-1500 the encoded name and the type of the variable */
static Value bname_text(Compiler *c, const BName *b)
{
    unsigned char t[8];
    int n = (int)strlen(b->text);
    if (c->p->plat->basic == BASIC_PC1500) {
        t[0] = (unsigned char)b->n0;
        t[1] = (unsigned char)b->n1;
        t[2] = (unsigned char)(!b->str ? 0x88 : b->len ? b->len : 16);
        return val_addr(sym_str(c->p, t, 3), 0);
    }
    t[0] = (unsigned char)n;
    memcpy(t + 1, b->text, (size_t)n);
    t[n + 1] = (unsigned char)b->len;
    return val_addr(sym_str(c->p, t, n + 2), 0);
}

void special_run(Compiler *c, Special s, int compiling)
{
    Program *p = c->p;
    Word *w;
    Value v;
    int l, len, k;
    CfEntry e;
    Ir *x;

    switch (s) {
    case S_COLON:
        if (c->state) diag_fatal(c->loc, ": inside a definition");
        w = word_new(c, parse_new_name(c, ":"), W_COLON);
        c->latest = w;
        c->colon_word = w;
        c->ncf = 0; c->unlooped = 0; c->dead = 0;
        start_def(c, w);
        break;
    case S_SEMI:
        need_compiling(c, ";");
        if (c->ncf) diag_error(c->cf[c->ncf - 1].loc, "unterminated control structure");
        if (c->rdepth) diag_error(c->loc, ";: return stack not balanced (%d cells left by >R)", c->rdepth);
        emit(c, I_EXIT);
        c->state = 0;
        c->cur = c->colon_word = NULL;
        c->def = NULL;
        c->ncf = 0; c->unlooped = 0; c->dead = 0;
        break;
    case S_CONSTANT:
        w = word_new(c, parse_new_name(c, "CONSTANT"), W_CONST);
        w->val = ds_pop(c);
        c->latest = w;
        break;
    case S_TWOCONSTANT:
        w = word_new(c, parse_new_name(c, "2CONSTANT"), W_2CONST);
        w->val2 = ds_pop(c);
        w->val = ds_pop(c);
        c->latest = w;
        break;
    case S_VARIABLE: case S_TWOVARIABLE: case S_CREATE: case S_BUFFER:
        len = s == S_VARIABLE ? cell_bytes() : s == S_TWOVARIABLE ? 2 * cell_bytes() : 0;
        if (s == S_BUFFER) {
            ucell u = ucell_of(ds_pop(c).n);
            len = u > (ucell)cpu->data_max ? cpu->data_max + 1 : (int)u;      /* too large: overflow */
        }
        data_align(c);
        w = word_new(c, parse_new_name(c, special_info[s].name), W_CREATE);
        w->val = val_addr(p->dsym, data_here(c));
        data_allot(c, len);
        c->latest = c->last_created = w;
        break;
    case S_VALUE: case S_TWOVALUE:
        w = word_new(c, parse_new_name(c, "VALUE"), s == S_VALUE ? W_VALUE : W_2VALUE);
        data_align(c);
        w->val = val_addr(p->dsym, data_here(c));
        if (s == S_VALUE) data_comma(c, ds_pop(c));
        else { Value hi = ds_pop(c), lo = ds_pop(c); data_comma(c, hi); data_comma(c, lo); }
        c->latest = w;
        break;
    case S_DEFER:
        w = word_new(c, parse_new_name(c, "DEFER"), W_DEFER);
        data_align(c);
        w->val = val_addr(p->dsym, data_here(c));
        for (k = 0; k < cpu->defer_oplen; k++) {        /* the jump (Z80: jp), then its target */
            eval_cstore(c, val_addr(p->dsym, data_here(c)), cpu->defer_op[k]);
            data_allot(c, 1);
        }
        data_comma(c, val_addr(sym_word(p, dict_find(c, "UNDEF")), 0));
        c->latest = w;
        break;
    case S_DOES:
        need_compiling(c, "DOES>");
        if (c->cur != c->colon_word) diag_fatal(c->loc, "DOES> twice in one definition");
        w = word_new(c, "", W_COLON);
        {
            Buf b = { 0 };
            buf_printf(&b, "%s~does", c->colon_word->name);
            w->name = b.s;
        }
        emit(c, I_DOES)->w = w;
        emit(c, I_EXIT);
        if (c->ncf) diag_error(c->loc, "DOES> inside a control structure");
        start_def(c, w);
        break;
    case S_TO: case S_PLUSTO:
        w = parse_name_word(c, "TO");
        if (w->kind != W_VALUE && w->kind != W_2VALUE) diag_fatal(c->loc, "TO: %s is not a VALUE", w->name);
        if (s == S_PLUSTO && w->kind != W_VALUE) diag_fatal(c->loc, "+TO: %s is not a VALUE", w->name);
        if (c->state) {
            compile_addr(c, w);
            emit_prim(c, s == S_PLUSTO ? P_PSTORE : w->kind == W_VALUE ? P_STORE : P_TWOSTORE);
        } else {
            ds_push(c, w->val);
            eval_prim(c, s == S_PLUSTO ? P_PSTORE : w->kind == W_VALUE ? P_STORE : P_TWOSTORE);
        }
        break;
    case S_IS: case S_ACTIONOF:
        w = parse_name_word(c, special_info[s].name);
        if (w->kind != W_DEFER) diag_fatal(c->loc, "%s: %s is not a DEFER", special_info[s].name, w->name);
        v = w->val; v.n += cpu->defer_oplen;     /* the action cell, after the jump */
        if (c->state) { compile_lit(c, v); emit_prim(c, s == S_IS ? P_STORE : P_FETCH); }
        else { ds_push(c, v); eval_prim(c, s == S_IS ? P_STORE : P_FETCH); }
        break;
    case S_DEFERSTORE: case S_DEFERFETCH:     /* ( xt2 xt1 -- ) / ( xt1 -- xt2 ) */
        if (compiling) {
            compile_defer_cell(c); emit_prim(c, s == S_DEFERSTORE ? P_STORE : P_FETCH);
        } else {
            v = ds_pop(c);                        /* the xt of a DEFER: use its action cell */
            if (!v.sym || v.sym->kind != SYM_WORD || v.sym->word->kind != W_DEFER)
                diag_fatal(c->loc, "%s: not the execution token of a DEFER", special_info[s].name);
            v = v.sym->word->val; v.n += cpu->defer_oplen;     /* the action cell, after the jump */
            ds_push(c, v); eval_prim(c, s == S_DEFERSTORE ? P_STORE : P_FETCH);
        }
        break;
    case S_IF:
        need_compiling(c, "IF");
        l = def_label(c->def);
        emit(c, I_0BRANCH)->a = l;
        cf_push(c, CF_ORIG, l);
        break;
    case S_AHEAD:
        need_compiling(c, "AHEAD");
        l = def_label(c->def);
        emit(c, I_BRANCH)->a = l;
        cf_push(c, CF_ORIG, l);
        break;
    case S_ELSE: {
        int d1, dead1;
        need_compiling(c, "ELSE");
        if (c->ncf == 0 || c->cf[c->ncf - 1].kind != CF_ORIG) { cf_pop(c, CF_ORIG, "ELSE"); break; }
        e = c->cf[--c->ncf];                    /* the IF: its depth starts the ELSE part */
        d1 = c->rdepth; dead1 = c->dead;        /* where the IF part ends */
        l = def_label(c->def);
        emit(c, I_BRANCH)->a = l;
        emit(c, I_LABEL)->a = e.label;
        c->rdepth = e.rdepth;
        c->dead = e.dead;
        cf_push(c, CF_ORIG, l);
        c->cf[c->ncf - 1].rdepth = d1;          /* the path that jumps to THEN */
        c->cf[c->ncf - 1].rdepth0 = e.rdepth;
        c->cf[c->ncf - 1].dead = dead1;
        if (d1 != e.rdepth) c->def->rsplit = 1;
        break;
    }
    case S_THEN:
        need_compiling(c, "THEN");
        e = cf_pop(c, CF_ORIG, "THEN");
        emit(c, I_LABEL)->a = e.label;
        break;
    case S_BEGIN:
        need_compiling(c, "BEGIN");
        l = def_label(c->def);
        emit(c, I_LABEL)->a = l;
        cf_push(c, CF_DEST, l);
        break;
    case S_UNTIL: case S_AGAIN:
        need_compiling(c, special_info[s].name);
        e = cf_pop(c, CF_DEST, special_info[s].name);
        if (s == S_UNTIL) {
            /* the BREAK check goes on the backward path only: test the flag first */
            if (c->p->brk_mode >= 1) {
                int out = def_label(c->def);
                emit(c, I_PRIM)->a = P_ZEQ;
                emit(c, I_0BRANCH)->a = out;
                emit_break(c);
                emit(c, I_BRANCH)->a = e.label;
                emit(c, I_LABEL)->a = out;
            } else emit(c, I_0BRANCH)->a = e.label;
        } else {
            emit_break(c);
            emit(c, I_BRANCH)->a = e.label;
        }
        break;
    case S_WHILE:
        need_compiling(c, "WHILE");
        if (c->ncf == 0 || c->cf[c->ncf - 1].kind != CF_DEST) { diag_error(c->loc, "WHILE without BEGIN"); break; }
        l = def_label(c->def);
        emit(c, I_0BRANCH)->a = l;
        {   /* orig goes under dest */
            CfEntry dest = c->cf[--c->ncf];
            cf_push(c, CF_ORIG, l);
            c->cf[c->ncf++] = dest;
        }
        break;
    case S_REPEAT:
        need_compiling(c, "REPEAT");
        e = cf_pop(c, CF_DEST, "REPEAT");
        emit_break(c);
        emit(c, I_BRANCH)->a = e.label;
        e = cf_pop(c, CF_ORIG, "REPEAT");
        emit(c, I_LABEL)->a = e.label;
        break;
    case S_DO: case S_QDO: {
        int start, exitl, loop;
        need_compiling(c, "DO");
        loop = c->def->nloops++;
        start = def_label(c->def);
        exitl = def_label(c->def);
        x = emit(c, I_DO);
        x->a = loop; x->b = s == S_QDO; x->c = exitl;
        emit(c, I_LABEL)->a = start;
        cf_push(c, CF_DO, start);
        c->cf[c->ncf - 1].label2 = exitl;
        c->cf[c->ncf - 1].loop = loop;
        break;
    }
    case S_LOOP: case S_PLOOP:
        need_compiling(c, "LOOP");
        e = cf_pop(c, CF_DO, special_info[s].name);
        emit_break(c);                          /* LOOP jumps back: BREAK check */
        x = emit(c, s == S_LOOP ? I_LOOP : I_PLOOP);
        x->a = e.loop; x->b = e.label; x->c = e.label2;
        emit(c, I_LABEL)->a = e.label2;
        break;
    case S_LEAVE: case S_UNLOOP: {
        int i;
        need_compiling(c, special_info[s].name);
        i = innermost_loop(c, c->unlooped, special_info[s].name);
        if (i < 0) break;
        x = emit(c, s == S_LEAVE ? I_LEAVE : I_UNLOOP);
        x->a = c->cf[i].loop;
        x->c = c->cf[i].label2;
        if (s == S_UNLOOP) c->unlooped++;   /* I now means the enclosing loop's index */
        break;
    }
    case S_I: case S_J: case S_K: {
        int i;
        need_compiling(c, special_info[s].name);
        i = innermost_loop(c, s - S_I + c->unlooped, special_info[s].name);
        if (i >= 0) emit(c, I_LOOPI)->a = c->cf[i].loop;
        break;
    }
    case S_CASE:
        need_compiling(c, "CASE");
        cf_push(c, CF_CASE, def_label(c->def));
        break;
    case S_OF:
        need_compiling(c, "OF");
        l = def_label(c->def);
        emit_prim(c, P_OVER);
        emit_prim(c, P_EQ);
        emit(c, I_0BRANCH)->a = l;
        emit_prim(c, P_DROP);
        cf_push(c, CF_OF, l);
        break;
    case S_ENDOF: {
        int i;
        need_compiling(c, "ENDOF");
        e = cf_pop(c, CF_OF, "ENDOF");
        for (i = c->ncf - 1; i >= 0 && c->cf[i].kind != CF_CASE; i--) ;
        if (i < 0) { diag_error(c->loc, "ENDOF without CASE"); break; }
        emit(c, I_BRANCH)->a = c->cf[i].label;
        emit(c, I_LABEL)->a = e.label;
        break;
    }
    case S_ENDCASE:
        need_compiling(c, "ENDCASE");
        e = cf_pop(c, CF_CASE, "ENDCASE");
        emit_prim(c, P_DROP);
        emit(c, I_LABEL)->a = e.label;
        break;
    case S_EXIT:
        need_compiling(c, "EXIT");
        emit(c, I_EXIT);
        break;
    case S_RECURSE:
        need_compiling(c, "RECURSE");
        emit(c, I_CALL)->w = c->cur;
        break;
    case S_PAREN: { Buf b = { 0 }; lex_parse(&c->lx, ')', &b); buf_free(&b); break; }
    case S_BIF:                         /* flag -- ; on false, skip to the [ELSE] or the [THEN] */
        if (c->dsp <= 0)
            diag_fatal(c->loc, "[IF]: no flag (inside a definition, compute it between [ and ])");
        v = ds_pop(c);
        c->if_loc = c->loc;
        c->nifs++;
        if (!v.sym && !cell_of(v.n) && skip_cond(c, 1)) c->nifs--;   /* skipped up to its [THEN] */
        break;
    case S_BELSE:                       /* reached at the end of the true part */
        if (c->nifs <= 0) diag_fatal(c->loc, "[ELSE] without [IF]");
        skip_cond(c, 0);
        c->nifs--;
        break;
    case S_CODE: code_block(c); break;
    case S_ENDCODE: diag_fatal(c->loc, "END-CODE without CODE"); break;
    case S_BTHEN:
        if (c->nifs <= 0) diag_fatal(c->loc, "[THEN] without [IF]");
        c->nifs--;
        break;
    case S_BDEFINED: case S_BUNDEFINED: /* -- flag, in both states, for [IF] */
        k = word_defined(c);
        ds_push(c, val_num(k == (s == S_BDEFINED) ? -1 : 0));
        break;
    case S_BACKSLASH: lex_skip_line(&c->lx); break;
    case S_DOTPAREN: {
        Buf b = { 0 };
        lex_parse(&c->lx, ')', &b);
        fprintf(stderr, "%s", b.s ? b.s : "");
        buf_free(&b);
        break;
    }
    case S_DOTQ: case S_SQ: case S_CQ: case S_ABORTQ:
        v = parse_string_value(c, '"', &len);
        if (s == S_CQ) {                       /* counted string: length byte first */
            Sym *sym = v.sym;
            unsigned char *nb = xmalloc((size_t)len + 2);
            nb[0] = (unsigned char)len;
            memcpy(nb + 1, sym->bytes, (size_t)len + 1);
            free(sym->bytes);
            sym->bytes = nb;
            sym->len = len + 1;
        }
        if (c->state) {
            if (s == S_CQ) { compile_lit(c, v); break; }
            x = emit(c, I_SLIT);
            x->v = v; x->b = len;
            if (s == S_DOTQ) emit_prim(c, P_TYPE);
            if (s == S_ABORTQ) {             /* flag c-addr u -- ; if flag: THROW -2, and show the
                                                message when no CATCH is active (as Forth850) */
                int skip = def_label(c->def), quiet = def_label(c->def);
                emit_prim(c, P_ROT);
                emit(c, I_0BRANCH)->a = skip;
                emit_prim(c, P_CATCHING);
                x = emit(c, I_0BRANCH); x->a = quiet;
                emit_prim(c, P_TWODROP);
                compile_lit(c, val_num(-2));
                emit_prim(c, P_THROW);
                x = emit(c, I_LABEL); x->a = quiet;
                emit_prim(c, P_TYPE);
                compile_lit(c, val_num(-2));
                emit_prim(c, P_THROW);
                x = emit(c, I_LABEL); x->a = skip;
                emit_prim(c, P_TWODROP);
                /* the TYPE/THROW path never falls through; at "skip" the string is still there */
            }
        } else {
            if (s == S_DOTQ || s == S_ABORTQ) diag_error(c->loc, "%s is only valid inside a definition", special_info[s].name);
            ds_push(c, v);
            if (s != S_CQ) ds_push(c, val_num(len));
        }
        break;
    case S_CHAR: case S_BCHAR:
        if (!lex_word(&c->lx, &tokbuf, NULL)) diag_fatal(c->loc, "CHAR: character expected");
        v = val_num((unsigned char)tokbuf.s[0]);
        if (s == S_BCHAR) { need_compiling(c, "[CHAR]"); compile_lit(c, v); }
        else if (compiling) compile_lit(c, v);
        else ds_push(c, v);
        break;
    case S_TICK: case S_BTICK:
        w = parse_name_word(c, special_info[s].name);
        if (w->kind == W_SPECIAL) diag_fatal(c->loc, "' %s: compiler words have no execution token", w->name);
        if (w->kind == W_PRIM && !w->xt_taken) w->loc = c->loc;   /* errors about its xt point here */
        w->xt_taken = 1;
        v = val_addr(sym_word(p, w), 0);
        if (s == S_BTICK) { need_compiling(c, "[']"); compile_lit(c, v); }
        else ds_push(c, v);
        break;
    case S_LITERAL:
        need_compiling(c, "LITERAL");
        compile_lit(c, ds_pop(c));
        break;
    case S_TWOLITERAL: {
        Value hi, lo;
        need_compiling(c, "2LITERAL");
        hi = ds_pop(c); lo = ds_pop(c);
        compile_lit(c, lo); compile_lit(c, hi);
        break;
    }
    case S_SLITERAL: {
        Value u, a;
        need_compiling(c, "SLITERAL");
        u = ds_pop(c); a = ds_pop(c);
        {   /* the string is copied now, like S" (its source may change or be compile-time only) */
            int i, n = u.sym ? -1 : cell_of(u.n);
            unsigned char buf[256];
            if (n < 0 || n > 255) diag_fatal(c->loc, "SLITERAL: bad length");
            for (i = 0; i < n; i++) { Value ai = a; ai.n += i; if (!ai.sym) ai.n = cell_of(ai.n); buf[i] = (unsigned char)eval_cfetch(c, ai); }
            x = emit(c, I_SLIT);
            x->v = val_addr(sym_str(c->p, buf, n), 0); x->b = n;
        }
        break;
    }
    case S_LBRACKET: need_compiling(c, "["); c->state = 0; break;
    case S_RBRACKET:
        if (!c->def) diag_fatal(c->loc, "]: no definition to return to");
        c->state = 1;
        break;
    case S_IMMEDIATE:
        if (!c->latest) diag_fatal(c->loc, "IMMEDIATE: no word defined yet");
        c->latest->immediate = 1;
        break;
    case S_POSTPONE: {
        need_compiling(c, "POSTPONE");
        w = parse_name_word(c, "POSTPONE");
        if (w->kind == W_SPECIAL && w->immediate) { x = emit(c, I_SPECIAL); x->a = w->special; x->b = 1; }
        else if (w->immediate) emit(c, I_CALL)->w = w;
        else emit(c, I_COMPILE)->w = w;
        break;
    }
    case S_BCOMPILE:
        need_compiling(c, "[COMPILE]");
        w = parse_name_word(c, "[COMPILE]");
        if (w->kind == W_SPECIAL) { x = emit(c, I_SPECIAL); x->a = w->special; x->b = 1; }
        else compile_ref(c, w);
        break;
    case S_COMPILECOMMA:
        v = ds_pop(c);
        if (!v.sym || v.sym->kind != SYM_WORD) diag_fatal(c->loc, "COMPILE,: not an execution token");
        compile_ref(c, v.sym->word);
        break;
    case S_INCLUDE: {
        include(c, parse_new_name(c, "INCLUDE"));
        break;
    }
    case S_ABORT:
        if (compiling) { compile_lit(c, val_num(-1)); emit_prim(c, P_THROW); }
        else diag_fatal(c->loc, "ABORT at compile time");
        break;
    case S_TOBODY:          /* at compile time only: the data field of a CREATEd word */
        v = ds_pop(c);
        if (!v.sym || v.sym->kind != SYM_WORD || v.sym->word->kind != W_CREATE)
            diag_fatal(c->loc, ">BODY: not the execution token of a CREATEd word");
        ds_push(c, v.sym->word->val);
        break;
    case S_UNSUPPORTED:
        diag_error(c->loc, "this interpreter word is not available in compiled code");
        break;
    case S_FCONSTANT: {
        Value fc[4];
        int nc = FMODE_CELLS(p->fmode);
        Def *d;
        if (p->fmode == FM_F32) {   /* 2CONSTANT */
            fc[1] = ds_pop(c); fc[0] = ds_pop(c);
            w = word_new(c, parse_new_name(c, "FCONSTANT"), W_2CONST);
            w->val = fc[0]; w->val2 = fc[1];
            c->latest = w;
            break;
        }
        /* a definition that pushes the number, which the optimiser inlines */
        if (p->fmode == FM_BCD) v = val_addr(fbcd_pop(c), 0);
        else {
            if (c->fstk) eval_word(c, float_word(c, "(F>)"));
            for (k = nc - 1; k >= 0; k--) fc[k] = ds_pop(c);
        }
        w = word_new(c, parse_new_name(c, "FCONSTANT"), W_COLON);
        d = w->def = def_new();
        if (p->fmode == FM_BCD) {
            def_emit(d, I_LIT, c->loc)->v = v;
            def_emit(d, I_PRIM, c->loc)->a = P_BLIT;
        } else {
            for (k = 0; k < nc; k++) def_emit(d, I_LIT, c->loc)->v = fc[k];
            if (c->fstk) def_emit(d, I_CALL, c->loc)->w = float_word(c, "(>F)");
        }
        def_emit(d, I_EXIT, c->loc);
        c->latest = w;
        break;
    }
    case S_FVARIABLE:
        data_align(c);
        w = word_new(c, parse_new_name(c, "FVARIABLE"), W_CREATE);
        w->val = val_addr(p->dsym, data_here(c));
        data_allot(c, p->fmode == FM_BCD ? 8 : FMODE_CELLS(p->fmode) * cell_bytes());
        c->latest = c->last_created = w;
        break;
    case S_FLITERAL: case S_FCOMMA: {
        Value fc[4];
        int nc = FMODE_CELLS(p->fmode);
        if (s == S_FLITERAL) need_compiling(c, "FLITERAL");
        if (p->fmode == FM_BCD) {
            Sym *b = fbcd_pop(c);
            if (s == S_FLITERAL) { compile_lit(c, val_addr(b, 0)); emit_prim(c, P_BLIT); }
            else {
                int here = data_here(c);
                data_allot(c, 8);
                for (k = 0; k < 8; k++) eval_cstore(c, val_addr(p->dsym, here + k), b->bytes[k]);
            }
            break;
        }
        if (c->fstk) eval_word(c, float_word(c, "(F>)"));
        for (k = nc - 1; k >= 0; k--) fc[k] = ds_pop(c);
        if (s == S_FCOMMA) {        /* as F!: the highest cell first, as 2! */
            for (k = nc - 1; k >= 0; k--) data_comma(c, fc[k]);
            break;
        }
        for (k = 0; k < nc; k++) compile_lit(c, fc[k]);
        if (c->fstk) compile_ref(c, float_word(c, "(>F)"));
        break;
    }
    case S_BFETCH: case S_BSTORE: { /* B@ A, B! AB$, i B@ C(), i j B! M(,) ... */
        int fetch = s == S_BFETCH, k = fetch ? BW_FETCH : BW_STORE;
        BName b;
        need_compiling(c, special_info[s].name);
        b = basic_name(c, special_info[s].name);
        if (b.len) diag_fatal(c->loc, "%s: a string length is only for DIM", special_info[s].name);
        if (!b.str && p->fmode != FM_BCD && platform_provides(p->plat, "rt_b_add"))
            diag_error(c->loc, "%s %s: BASIC's numbers are the floats of --float bcd", special_info[s].name, b.text);
        if (b.fixed) {
            compile_lit(c, val_num(b.addr));
            emit_bprim(c, fetch ? (b.str ? P_BSFETCH : P_BFETCH) : (b.str ? P_BSSTORE : P_BSTORE), k);
            break;
        }
        /* a dynamic variable or an array element: its address first, found from its name */
        compile_lit(c, val_num(cpu->big_endian ? b.n0 << 8 | b.n1 : b.n0 | b.n1 << 8));
        emit_bprim(c, b.dims == 2 ? P_BARR2 : b.dims ? P_BARR1 : fetch ? P_BVREAD : P_BVWRITE, k);
        emit_bprim(c, fetch ? (b.str ? P_BSFETCHN : P_BFETCH) : (b.str ? P_BSSTOREN : P_BSTORE), k);
        break;
    }
    case S_DIM: {                   /* n DIM C(), n m DIM M(,), n DIM C$()*20 */
        BName b;
        need_compiling(c, "DIM");
        b = basic_name(c, "DIM");
        if (!b.dims) diag_fatal(c->loc, "DIM %s: an array name expected, such as C() or M(,)", b.text);
        if (b.dims == 1) compile_lit(c, val_num(-1));
        compile_lit(c, bname_text(c, &b));
        emit_bprim(c, P_BDIM, BW_DIM);
        break;
    }
    case S_BERASE: {                /* BERASE C() */
        BName b;
        need_compiling(c, "BERASE");
        b = basic_name(c, "BERASE");
        if (!b.dims || b.len) diag_fatal(c->loc, "BERASE %s: an array name expected, such as C() or M(,)", b.text);
        compile_lit(c, bname_text(c, &b));
        emit_bprim(c, P_BERASE, BW_ERASE);
        break;
    }
    default:
        diag_fatal(c->loc, "internal: special %d", (int)s);
    }
}

/* ---------------------------------------------------------------- outer interpreter */

static void do_number(Compiler *c, const char *tok)
{
    int64_t v;
    int dbl;
    if (!parse_number(tok, c->base, &v, &dbl) && c->p->fmode == FM_BCD) {
        /* --float bcd: BASIC's number, on the float stack */
        unsigned char b[8];
        const char *err;
        uint32_t f;
        if (fmath_atof(tok, (int)strlen(tok), &f) && !strpbrk(tok, "EeDd")) { undefined(c->loc, NULL, tok); return; }
        if ((err = bcd_parse(c->p->plat, tok, b)) != NULL) {
            if (strcmp(err, "out of range (more than 9.999999999E99)")) undefined(c->loc, NULL, tok);
            else diag_error(c->loc, "%s: %s", tok, err);
            return;
        }
        if (c->state) { compile_lit(c, val_addr(sym_str(c->p, b, 8), 0)); emit_prim(c, P_BLIT); }
        else fbcd_push(c, sym_str(c->p, b, 8));
        return;
    }
    if (!parse_number(tok, c->base, &v, &dbl)) {
        /* as Forth850's NUMBER: not a number in BASE, then maybe a float (>FLOAT, in decimal
         * whatever BASE is), which is two cells like a double (four with --float f64) */
        uint32_t f;
        uint64_t d;
        Value fc[4];
        int k, nc = FMODE_CELLS(c->p->fmode);
        if (nc == 4 ? fmath_atod(tok, (int)strlen(tok), &d) : fmath_atof(tok, (int)strlen(tok), &f)) {
            undefined(c->loc, NULL, tok);
            return;
        }
        for (k = 0; k < nc; k++)        /* cells of 16 bits, the highest sign-extended */
            fc[k] = val_num(nc == 4 ? f64_cell(d, k) : k ? float_hi(f) : float_lo(f));
        for (k = 0; k < nc; k++) {
            if (c->state) compile_lit(c, fc[k]); else ds_push(c, fc[k]);
        }
        if (c->fstk) {
            if (c->state) compile_ref(c, float_word(c, "(>F)")); else eval_word(c, float_word(c, "(>F)"));
        }
        return;
    }
    {
        Value lo = val_num(dcell_lo((uint64_t)v)), hi = val_num(dcell_hi((uint64_t)v));
        if (c->state) {
            compile_lit(c, lo);
            if (dbl) compile_lit(c, hi);
        } else {
            ds_push(c, lo);
            if (dbl) ds_push(c, hi);
        }
    }
}

void compile_source(Compiler *c)
{
    Buf tokb = { 0 };
    while (lex_word(&c->lx, &tokb, &c->loc)) {
        const char *tok = tokb.s;
        Word *w = dict_find(c, tok);
        if (!w) { do_number(c, tok); continue; }
        if (w->kind == W_SPECIAL) {
            if (c->state && !w->immediate) compile_ref(c, w);
            else special_run(c, (Special)w->special, 0);
            continue;
        }
        if (!c->state || w->immediate) eval_word(c, w);
        else compile_ref(c, w);
    }
    buf_free(&tokb);
    if (c->state) diag_error(c->loc, "end of input inside a definition");
}

/* ---------------------------------------------------------------- --float */

Word *float_word(Compiler *c, const char *name)
{
    Word *w = dict_find(c, name);
    if (!w) diag_fatal(c->loc, "internal: %s is not defined (lib/float/)", name);
    return w;
}

void fbcd_push(Compiler *c, Sym *s)
{
    if (c->nfbcd == 64) diag_fatal(c->loc, "float stack overflow at compile time");
    c->fbcd[c->nfbcd++] = s;
}

Sym *fbcd_pop(Compiler *c)
{
    if (!c->nfbcd) diag_fatal(c->loc, "float stack underflow at compile time");
    return c->fbcd[--c->nfbcd];
}

static void lib_file(Compiler *c, const char *dir, const char *file)
{
    const EmbeddedFile *f = embedded_file(dir, file);
    if (!f) diag_fatal(c->loc, "internal: %s/%s is missing", dir, file);
    lex_push_text(&c->lx, f->name, f->text);
    compile_source(c);
}

/* --float f64's arithmetic and comparison, on a processor whose runtime has them (cpu.h's
 * f64_native): these primitives under the names lib/float/f64-ops.fs gives them elsewhere */
static const struct { const char *name; Prim p; } f64_alias[] = {
    { "F+", P_F64ADD }, { "F-", P_F64SUB }, { "F*", P_F64MUL }, { "F/", P_F64DIV }, { "(CMP)", P_F64CMP },
    { NULL, 0 }
};

/* After lib/prelude.fs, whose float words are --float f32's: the other formats redefine them.
 * f64 in Forth (lib/float/f64.fs, then f64-ops.fs or the processor's routines, then
 * f64-words.fs); f32-stack and f64-stack put the numbers of f32 or f64 on a
 * float stack (lib/float/float-stack.fs), f32-stack's arithmetic in place (float-stack-f32.fs,
 * rt/CPU/fstack.asm), f64-stack's the data stack's words (float-stack-f64.fs); bcd
 * with BASIC's routines, which are primitives under their own names, given here the F names
 * (bcd_alias; those the target has), the target's own words in lib/targets/<name>/bcd.fs and
 * the rest in lib/float/bcd.fs; the PC-1500 then has functions of its own, in bcdfn.fs. */
void float_mode_start(Compiler *c)
{
    int i, m = c->p->fmode;
    if (m == FM_BCD) {
        const Platform *pl = c->p->plat;
        char dir[64];
        for (i = 0; bcd_alias[i].name; i++) {
            Word *w;
            if (!platform_provides(pl, prim_needs(bcd_alias[i].p))) continue;
            w = word_new(c, bcd_alias[i].name, W_PRIM);
            w->prim = bcd_alias[i].p;
        }
        snprintf(dir, sizeof dir, "lib/targets/%s", pl->like ? pl->like : pl->name);
        lib_file(c, dir, "bcd.fs");
        lib_file(c, "lib/float", "bcd.fs");
        if (pl->basic == BASIC_PC1500) lib_file(c, dir, "bcdfn.fs");
        return;
    }
    if (m == FM_F64 || m == FM_F64S) {
        lib_file(c, "lib/float", "f64.fs");
        if (cpu->f64_native)
            for (i = 0; f64_alias[i].name; i++) {
                Word *w = word_new(c, f64_alias[i].name, W_PRIM);
                w->prim = f64_alias[i].p;
            }
        else lib_file(c, "lib/float", "f64-ops.fs");
        lib_file(c, "lib/float", "f64-words.fs");
    }
    if (FMODE_STACK(m)) {
        Word *w = word_new(c, "(FSTACK#)", W_CONST);
        w->val = val_num(c->p->fstack);
        lib_file(c, "lib/float", "float-stack.fs");
        lib_file(c, "lib/float", m == FM_F32S ? "float-stack-f32.fs" : "float-stack-f64.fs");
        c->fstk = 1;
    }
}
