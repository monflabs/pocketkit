/* output.c - the assembly text of every back end: instruction and label lines, labels made
 * from Forth names, values as assembler expressions, source comments, lines for the
 * peephole passes, and the program's data and strings. */
#include "gen.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <stdarg.h>

/* ---------------------------------------------------------------- output helpers */

void gen_ins(Gen *g, const char *fmt, ...)
{
    va_list ap;
    buf_puts(g->out, "        ");
    va_start(ap, fmt);
    buf_vprintf(g->out, fmt, ap);
    va_end(ap);
    buf_putc(g->out, '\n');
}

void gen_lab(Gen *g, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    buf_vprintf(g->out, fmt, ap);
    va_end(ap);
    buf_puts(g->out, ":\n");
}

int gen_newlab(Gen *g) { return g->klab++; }
void gen_klabel(Gen *g, int k) { gen_lab(g, "%s__k%d", g->wl, k); }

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
        if (!word) { char hx[8]; snprintf(hx, sizeof hx, "x%02x", c); word = hx; if (!sep) buf_putc(b, '_'); buf_puts(b, word); sep = 0; continue; }
        if (!sep) buf_putc(b, '_');
        buf_puts(b, word);
        buf_putc(b, '_');
        sep = 1;
    }
    while (b->n && b->s[b->n - 1] == '_') b->s[--b->n] = 0;
}

static char *unique_label(Gen *g, const char *prefix, const char *name)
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
    {
        size_t max = (size_t)(g->syn->max_label ? g->syn->max_label : GEN_MAX_LABEL) - 10;
        if (b.n > max) {
            b.n = max;                                  /* room for _NN and __kNNN */
            b.s[b.n] = 0;
        }
    }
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

const char *gen_word_label(Gen *g, Word *w)
{
    if (!w->label) w->label = unique_label(g, "w_", w->name);
    return w->label;
}

const char *gen_defer_label(Gen *g, Word *w)
{
    if (!w->cell_label) w->cell_label = unique_label(g, "d_", w->name);
    return w->cell_label;
}

const char *gen_area_label(Gen *g, DataArea *d)
{
    if (!d->owner) return "forth_data";
    if (d->owner->kind == W_DEFER) return cpu->defer_oplen ? gen_word_label(g, d->owner) : gen_defer_label(g, d->owner);
    if (!d->owner->label) d->owner->label = unique_label(g, "v_", d->owner->name);
    return d->owner->label;
}

const char *gen_str_label(Gen *g, Sym *s)
{
    if (!s->name) {
        char t[32];
        snprintf(t, sizeof t, "s_%d", s->id);
        s->name = xstrdup(t);
    }
    (void)g;
    return s->name;
}

/* Value as an assembler expression. */
const char *gen_val_expr(Gen *g, Value v)
{
    static Buf buf[4];                      /* the last four stay valid */
    static int k;
    Buf *o = &buf[k++ & 3];
    const char *base;
    int off = v.n;
    o->n = 0;
    if (!v.sym) { buf_printf(o, "%d", cell_of(v.n)); return o->s; }
    switch (v.sym->kind) {
    case SYM_DATA: {
        DataArea *d = data_area_of(g->an, v.n);
        /* an area that is not emitted has no label: count from the last one before it that is
         * (an end pointer, one past the end of a table, may lie in the next, unused area) */
        while (!d->reachable && d > g->an->areas.a) d--;
        base = gen_area_label(g, d);
        off = v.n - d->start;
        break;
    }
    case SYM_WORD: base = gen_word_label(g, v.sym->word); break;
    case SYM_STR: base = gen_str_label(g, v.sym); break;
    default: base = v.sym->name; break;
    }
    if (off) buf_printf(o, "%s%+d", base, off); else buf_puts(o, base);
    return o->s;
}

const char *gen_keep(Buf *b, const char *s)
{
    b->n = 0;
    buf_putc(b, 0);
    b->n = 0;
    buf_puts(b, s);
    return b->s;
}

/* ---------------------------------------------------------------- source comments */

/* Each source line is a comment above the first code it gives. A word inlined is enclosed:
 *
 *   ; 3 0 DO  I 1+ .  LOOP CR ;
 *   ; >>> Begin Inlining word: .   (pkforth's library)
 *   ; | : . DUP ABS (.) ;
 *           ... its code; a word inlined in it is enclosed too, one more bar to the right
 *   ; <<< End Inlining: .
 *   ; 3 0 DO  I 1+ .  LOOP CR ;   (continued)
 *
 * A line waits until code is emitted (gen_source_flush), so that a word that gives no code (all of
 * it computed at compile time) is not announced for nothing. */
typedef struct { Inlined *in; Loc loc; } Place;
static VEC(Place) levels;           /* the inlined words now open, the word itself first; the last line shown in each */
static VEC(Place) waiting;          /* the lines not printed yet */
static Loc above;                   /* the line of the comment just above, if nothing closed since */

static int same_line(Loc a, Loc b) { return a.file == b.file && a.line == b.line; }

static void bars(Buf *out)
{
    int i;
    buf_putc(out, ';');
    for (i = 1; i < levels.n; i++) buf_puts(out, " |");
}

/* Test runners (Sharp-PC-G850VS/tools/runex.py) read "; @word" as a test directive: a comment
 * never starts so */
static int like_directive(const char *t) { return levels.n == 1 && *t == '@'; }

static void show_line(Buf *out, Loc loc)
{
    static Buf line;
    Place *lv = &levels.a[levels.n - 1];
    char *c;
    if (!loc.file || same_line(loc, above) || !src_line(loc.file, loc.line, &line) || !line.n) return;
    for (c = line.s; *c; c++) if ((unsigned char)*c < 32) *c = ' ';
    bars(out);
    buf_printf(out, "%s %s%s\n", like_directive(line.s) ? ";" : "", line.s, same_line(loc, lv->loc) ? "   (continued)" : "");
    lv->loc = above = loc;
}

static int comes_from(Inlined *in, Inlined *outer)
{
    for (; in && in != outer; in = in->up) ;
    return in == outer;
}

static void close_level(Buf *out)
{
    const char *name = levels.a[levels.n - 1].in->w->name;
    levels.n--;
    bars(out);
    buf_printf(out, " <<< End Inlining: %s\n", name);
    above.file = NULL;
}

static void open_levels(Buf *out, Inlined *in)
{
    Place lv = { 0 };
    if (in == levels.a[levels.n - 1].in) return;
    open_levels(out, in->up);
    bars(out);
    buf_printf(out, " >>> Begin Inlining word: %s", in->w->name);
    if (in->w->from_prelude) buf_puts(out, "   (pkforth's library)");
    else if (in->w->loc.file) buf_printf(out, "   (%s)", gen_base_name(in->w->loc.file));
    buf_putc(out, '\n');
    lv.in = in;
    VEC_PUSH(levels, lv);
    above.file = NULL;
    show_line(out, in->w->loc);
}

static void go_to(Buf *out, Inlined *in)
{
    while (!comes_from(in, levels.a[levels.n - 1].in)) close_level(out);
    open_levels(out, in);
}

void gen_source_start(Gen *g)
{
    Place word = { 0 };
    levels.n = waiting.n = 0;
    above.file = NULL;
    VEC_PUSH(levels, word);
    word.loc = g->w->loc;
    VEC_PUSH(waiting, word);
}

void gen_source_comment(Gen *g, Ir *x)
{
    Place p, *last = waiting.n ? &waiting.a[waiting.n - 1] : NULL;
    if (!g->p->comments || !x->loc.file) return;
    if (last && last->in == x->in && same_line(last->loc, x->loc)) return;
    p.in = x->in;
    p.loc = x->loc;
    VEC_PUSH(waiting, p);
}

void gen_source_flush(Gen *g, Buf *out, Inlined *in)
{
    int i, k, is_open;
    if (!g->p->comments) return;
    for (i = 0; i < waiting.n; i++) {
        Place *p = &waiting.a[i];
        for (is_open = k = 0; k < levels.n; k++) if (levels.a[k].in == p->in) is_open = 1;
        if (!is_open && !comes_from(in, p->in)) continue;       /* a word that gave no code */
        go_to(out, p->in);
        show_line(out, p->loc);
    }
    waiting.n = 0;
    go_to(out, in);
}

void gen_source_end(Buf *out) { while (levels.n > 1) close_level(out); }

const char *gen_legend(Program *p)
{
    if (!p->comments) return "";
    return "; The Forth source is in the comments, each line above its code. Between >>> and <<<, behind the\n"
           "; bars: a word inlined, its code copied here in place of a call.\n";
}

void gen_word_header(Buf *out, Word *w, const char *note)
{
    buf_printf(out, "\n; ---- %s", w->name);
    if (w->from_prelude) buf_puts(out, "   (pkforth's library)");
    else if (w->loc.file) buf_printf(out, "   (%s)", gen_base_name(w->loc.file));
    if (note) buf_printf(out, "   [%s]", note);
    buf_putc(out, '\n');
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

void gen_notes_reset(void) { pend.n = 0; last_note.file = NULL; }
int gen_notes_pending(void) { return pend.n > 0; }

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

void gen_code_note(Gen *g, Ir *x)
{
    static Buf tb;
    const char *t;
    int s0, e0, last;
    Span *sp;
    if (g->p->comments < 2 || !x->loc.file || x->loc.col < 1 || x->op == I_NOP) return;
    if (!src_line_raw(x->loc.file, x->loc.line, &tb) || x->loc.col > (int)tb.n) return;
    t = tb.s;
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
void gen_code_note_flush(Buf *out)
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
    {   /* at the column of the instructions, behind the bars of the inlined words */
        static Buf tb;
        Span *sp = &pend.a[0];
        const char *t = src_line_raw(sp->file, sp->line, &tb) && sp->s - 1 < (int)tb.n ? tb.s + sp->s - 1 : "";
        bars(out);
        i = 2 * levels.n - 1;
        buf_puts(out, like_directive(t) ? ";" : " ");
        do buf_putc(out, ' '); while (++i < 7);
    }
    for (i = 0; i < pend.n; i++) {
        static Buf tb;
        const char *t;
        Span *sp = &pend.a[i];
        int k;
        if (!src_line_raw(sp->file, sp->line, &tb)) continue;
        t = tb.s;
        if (sp->e - 1 > (int)strlen(t)) sp->e = (int)strlen(t) + 1;
        if (!first) buf_puts(out, "  |  ");
        first = 0;
        for (k = sp->s - 1; k < sp->e - 1; k++) buf_putc(out, (unsigned char)t[k] < 32 ? ' ' : t[k]);
    }
    buf_putc(out, '\n');
    pend.n = 0;
}

const char *gen_base_name(const char *path)
{
    const char *s = path, *p;
    for (p = path; *p; p++) if (*p == '/' || *p == '\\') s = p + 1;
    return s;
}

/* ---------------------------------------------------------------- lines */

void lines_split(const char *s, Lines *ls)
{
    while (*s) {
        const char *e = strchr(s, '\n');
        size_t n = e ? (size_t)(e - s) : strlen(s);
        VEC_PUSH(*ls, xstrndup(s, n));
        s = e ? e + 1 : s + n;
    }
}

void lines_set(Lines *ls, int i, const char *t)
{
    free(ls->a[i]);
    ls->a[i] = xstrdup(t);
}

int lines_next_code(Lines *ls, int i)
{
    for (i++; i < ls->n; i++) {
        if (!ls->a[i][0] || ls->a[i][0] == ';') continue;
        return i;
    }
    return -1;
}

void lines_free(Lines *ls)
{
    int i;
    for (i = 0; i < ls->n; i++) free(ls->a[i]);
    free(ls->a);
    ls->a = NULL; ls->n = ls->cap = 0;
}

/* The label that line i jumps to, when it comes after it, up to line end: its line. The lines
 * between them are those of an IF or of an ELSE. 0: no such jump, or one to the test of a loop
 * between them (a jump back to them comes after the label). */
static int jumped_over(Lines *ls, int i, int end)
{
    const char *l = ls->a[i], *s;
    int j, k;
    size_t n;
    if (!line_is_code(l) || line_op(l)[0] != 'j') return 0;
    for (n = 0, s = l + strlen(l); s > l && s[-1] != ' ' && s[-1] != ','; s--) n++;
    for (j = i + 1; j <= end && (strncmp(ls->a[j], s, n) || ls->a[j][n] != ':'); j++) ;
    if (!n || j > end) return 0;
    for (k = j; k <= end; k++) {
        const char *b = ls->a[k], *u;
        size_t m;
        int q;
        if (!line_is_code(b) || (line_op(b)[0] != 'j' && line_op(b)[0] != 'd')) continue;
        for (m = 0, u = b + strlen(b); u > b && u[-1] != ' ' && u[-1] != ','; u--) m++;
        for (q = i + 1; q < j; q++) if (m && !strncmp(ls->a[q], u, m) && ls->a[q][m] == ':') return 0;
    }
    return j;
}

long lines_loop_cost(Lines *ls, const char *wl, int top, int (*cost)(const char *))
{
    Buf labb = { 0 }, refb = { 0 };
    const char *lab, *ref;
    int i, k, from = -1, to = -1, *w;
    long t = 0;
    buf_printf(&labb, "%s__%d:", wl, top);
    buf_printf(&refb, "%s__%d", wl, top);
    lab = labb.s;
    ref = refb.s;
    for (i = 0; i < ls->n; i++) {
        const char *l = ls->a[i];
        if (from < 0) { if (!strncmp(l, lab, strlen(lab))) from = i; continue; }
        if (l[0] == ' ' || l[0] == '\t') {
            const char *r = strstr(l, ref);
            if (r && !isalnum((unsigned char)r[strlen(ref)]) && r[strlen(ref)] != '_') to = i;
        }
    }
    buf_free(&labb);
    buf_free(&refb);
    if (from < 0 || to < 0) return 0;
    w = xmalloc((size_t)(to - from + 1) * sizeof(int));
    for (i = from; i <= to; i++) w[i - from] = 1024;
    for (i = from; i <= to; i++) {
        int end = jumped_over(ls, i, to);
        for (k = i + 1; k < end; k++) if (w[k - from] > 1) w[k - from] /= 2;
    }
    for (i = from; i <= to; i++) t += (long)cost(ls->a[i]) * w[i - from];
    free(w);
    return t / 1024;
}

int gen_names_label(const char *text, const char *name)
{
    size_t n = strlen(name);
    const char *p = text;
    while ((p = strstr(p, name)) != NULL) {
        if (!isalnum((unsigned char)p[n]) && p[n] != '_') return 1;
        p += n;
    }
    return 0;
}

/* ---------------------------------------------------------------- data */

static void emit_bytes(Gen *g, const unsigned char *b, int n)
{
    int i;
    for (i = 0; i < n; i += 8) {
        int j;
        buf_printf(&g->o, "        %-7s ", g->syn->byte_dir);
        for (j = i; j < n && j < i + 8; j++) buf_printf(&g->o, "%s%d", j > i ? ", " : "", b[j]);
        buf_putc(&g->o, '\n');
    }
}

/* Each area as bytes, with the cells that hold an address (dreloc) as expressions. */
void gen_data(Gen *g)
{
    Program *p = g->p;
    int i;
    if (g->syn->data_section) gen_ins(g, "%s", g->syn->data_section);
    for (i = 0; i < g->an->areas.n; i++) {
        DataArea *d = &g->an->areas.a[i];
        int o, run;
        if (!d->reachable || (d->end <= d->start && !d->owner)) continue;
        if (g->syn->align_dir) gen_ins(g, "%s", g->syn->align_dir);
        gen_lab(g, "%s", gen_area_label(g, d));
        o = d->start;
        run = o;
        while (o < d->end) {
            if (p->dreloc[o]) {
                Value v;
                if (o > run) emit_bytes(g, p->dmem + run, o - run);
                v.sym = p->dreloc[o];
                v.n = cell_get(p->dmem + o);
                gen_ins(g, "%-7s %s", g->syn->cell_dir, gen_val_expr(g, v));
                o += cell_bytes();
                run = o;
            } else o++;
        }
        if (o > run) emit_bytes(g, p->dmem + run, o - run);
    }
    if (g->syn->code_section) gen_ins(g, "%s", g->syn->code_section);
}

void gen_strings(Gen *g)
{
    int i;
    if (g->syn->data_section) gen_ins(g, "%s", g->syn->data_section);
    for (i = 0; i < g->p->syms.n; i++) {
        Sym *s = g->p->syms.a[i];
        int j, inq = 0, col = 0;
        if (s->kind != SYM_STR || !s->used) continue;
        buf_printf(&g->o, "%s:", gen_str_label(g, s));
        if (!s->len) { buf_puts(&g->o, "\n"); continue; }
        buf_printf(&g->o, " %-7s ", g->syn->text_dir);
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
    if (g->syn->align_dir) gen_ins(g, "%s", g->syn->align_dir);
    if (g->syn->code_section) gen_ins(g, "%s", g->syn->code_section);
}
