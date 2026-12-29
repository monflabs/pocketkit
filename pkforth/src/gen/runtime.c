/* runtime.c - the runtime library of a program: the routines of its processor's and its
 * machine's modules (rt/<cpu>/, rt/<cpu>/targets/<name>/) that the code names. */
#include "gen.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

static int token_char(int c) { return isalnum(c) || c == '_'; }

int gen_names(Gen *g, const char *name)
{
    const char *s = g->o.s;
    size_t n = strlen(name);
    if (!s) return 0;
    for (; (s = strstr(s, name)) != NULL; s += n)
        if ((s == g->o.s || !token_char((unsigned char)s[-1])) && !token_char((unsigned char)s[n])) return 1;
    return 0;
}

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
 * whose last instruction is not a return or an unconditional jump (data, for example; the back
 * end's AsmSyntax.falls_through tells) may run into the next piece of its module, which is then
 * included too. A module's header, before its first piece (comments and equ lines), is written
 * when any of its pieces is.
 */
typedef struct {
    int mod;                    /* index in the module list */
    const char *start, *end;    /* the piece's text */
    const char *label;          /* its label, label_len characters */
    size_t label_len;
    int falls;                  /* execution may run into the next piece */
    int data;                   /* it is data: for the data section, when the assembler has one */
} Piece;
typedef VEC(Piece) PieceList;

static const char *line_end(const char *p) { const char *e = strchr(p, '\n'); return e ? e + 1 : p + strlen(p); }

/* the line at p holds only a comment (blanks before it) */
static int comment_line(const char *p)
{
    while (*p == ' ' || *p == '\t') p++;
    return *p == ';';
}

/* Is the piece data: is its first statement a db, dw, resb or resw? */
static int data_piece(const Piece *pc)
{
    static const char *const dirs[] = { "db", "dw", "resb", "resw", NULL };
    const char *p = pc->label + pc->label_len + 1;
    int k;
    for (;;) {                                      /* past blanks, comments and line ends */
        while (p < pc->end && isspace((unsigned char)*p)) p++;
        if (p >= pc->end || *p != ';') break;
        p = line_end(p);
    }
    for (k = 0; dirs[k]; k++) {
        size_t n = strlen(dirs[k]);
        if (p + n < pc->end && !strncmp(p, dirs[k], n) && !token_char((unsigned char)p[n])) return 1;
    }
    return 0;
}

/* The text of a module for this program: without the lines from a line ";! speed" to ";! end" with
 * --size, or those from ";! size" to ";! end" without it. */
static char *module_text(const char *p, int size)
{
    Buf o = { 0 };
    int skip = 0;
    while (*p) {
        const char *e = line_end(p);
        if (!strncmp(p, ";! speed", 8)) skip = size;
        else if (!strncmp(p, ";! size", 7)) skip = !size;
        else if (!strncmp(p, ";! end", 6)) skip = 0;
        else if (!skip) put_range(&o, p, (size_t)(e - p));
        p = e;
    }
    return o.s ? o.s : xstrdup("");
}

/* Cut a module into pieces; *body is where its first piece starts (the end of its header). */
static void cut_module(const char *text, int mod, PieceList *pieces, const char **body)
{
    const char *p = text, *prev = NULL, *end = text + strlen(text);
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
                    if (q == text) break;
                    q--;                            /* the '\n' ending the line above */
                    while (q > text && q[-1] != '\n') q--;
                    if (q == prev || !comment_line(q)) break;
                    start = q;
                }
                if (pieces->n > first) pieces->a[pieces->n - 1].end = start;
                else *body = start;
                pc.mod = mod; pc.start = start; pc.end = end;
                pc.label = p; pc.label_len = (size_t)(t - p); pc.falls = 1; pc.data = 0;
                VEC_PUSH(*pieces, pc);
                prev = p;
            }
        }
        p = line_end(p);
    }
}

void gen_code_blocks(Gen *g)
{
    Program *p = g->p;
    Buf o = { 0 };
    const char *s = g->o.s ? g->o.s : "";
    int i, any = 0;
    if (!p->codes.n) return;
    while (*s) {                                /* each inline block in place of its line */
        const char *e = strchr(s, '\n'), *t = s;
        size_t n = e ? (size_t)(e - s) + 1 : strlen(s);
        int id;
        while (*t == ' ') t++;
        if (!strncmp(t, MARK_CODE, strlen(MARK_CODE)) && sscanf(t + strlen(MARK_CODE), "%d", &id) == 1
            && id >= 0 && id < p->codes.n) {
            Word *w = p->codes.a[id];
            buf_printf(&o, "; CODE %s:%d\n%s; END-CODE\n", w->loc.file ? w->loc.file : "?", w->loc.line, w->code);
        }
        else { size_t k; for (k = 0; k < n; k++) buf_putc(&o, s[k]); }
        s += n;
    }
    for (i = 0; i < p->codes.n; i++) {          /* then the global ones, in source order */
        Word *w = p->codes.a[i];
        if (!w->code_global) continue;
        if (!any) {
            buf_puts(&o, "\n; ======== CODE outside definitions ========\n");
            any = 1;
        }
        if (g->syn->align_dir) buf_printf(&o, "        %s\n", g->syn->align_dir);
        buf_printf(&o, "; CODE %s:%d\n%s; END-CODE\n", w->loc.file ? w->loc.file : "?", w->loc.line, w->code);
    }
    buf_free(&g->o);
    g->o = o;
}

void gen_runtime(Gen *g)
{
    const char *const *builtin = g->syn->rt_builtin;
    const Platform *pl = g->p->plat;
    NameList need = { 0 };
    VEC(const EmbeddedFile *) mods = { 0 };     /* the generic modules, then the machine's */
    PieceList pieces = { 0 };
    const char **body;
    char *in, **text;
    int i, j, k;
    gen_code_blocks(g);
    {
        const EmbeddedDir *shared = cpu_rt(cpu), *own = platform_rt(pl), *extra = platform_playground();
        for (j = 0; j < shared->n; j++) VEC_PUSH(mods, &shared->files[j]);
        for (j = 0; j < own->n; j++) VEC_PUSH(mods, &own->files[j]);
        for (j = 0; j < extra->n; j++) VEC_PUSH(mods, &extra->files[j]);
    }
    body = xcalloc((size_t)mods.n + 1, sizeof *body);
    text = xcalloc((size_t)mods.n + 1, sizeof *text);
    for (j = 0; j < mods.n; j++) {
        text[j] = module_text(mods.a[j]->text, g->p->opt_size);
        cut_module(text[j], j, &pieces, &body[j]);
    }
    for (k = 0; k < pieces.n; k++) {
        pieces.a[k].falls = g->syn->falls_through(pieces.a[k].start, pieces.a[k].end);
        if (g->syn->data_section) pieces.a[k].data = data_piece(&pieces.a[k]);
    }
    in = xcalloc((size_t)pieces.n + 1, 1);
    if (g->o.s) scan_rt(g->o.s, g->o.s + strlen(g->o.s), &need);
    {                                           /* the platform's own lines may call the runtime too */
        const char *const *const lists[] = { pl->head, pl->start, pl->exit };
        const char *const *l;
        for (j = 0; j < 3; j++)
            for (l = lists[j]; l && *l; l++) scan_rt(*l, *l + strlen(*l), &need);
    }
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
        if (g->syn->align_dir) buf_printf(&g->o, "        %s\n", g->syn->align_dir);
        put_range(&g->o, text[j], (size_t)(body[j] - text[j]));
        for (k = 0; k < pieces.n; k++)
            if (pieces.a[k].mod == j && in[k]) {
                if (pieces.a[k].data) gen_ins(g, "%s", g->syn->data_section);
                put_range(&g->o, pieces.a[k].start, (size_t)(pieces.a[k].end - pieces.a[k].start));
                if (pieces.a[k].data) gen_ins(g, "%s", g->syn->code_section);
            }
    }
    for (i = 0; i < need.n; i++) free(need.a[i]);
    free(need.a);
    free(in);
    for (j = 0; j < mods.n; j++) free(text[j]);
    free(text);
    free(body);
    free(pieces.a);
    free(mods.a);
}
