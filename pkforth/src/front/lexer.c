/* lexer.c - see lexer.h */
#include "lexer.h"
#include <ctype.h>
#include <string.h>
#include <stdlib.h>

void lex_push_text(Lexer *lx, const char *name, const char *text)
{
    Src *s = xcalloc(1, sizeof *s);
    s->name = xstrdup(name);
    s->text = xstrdup(text);
    s->len = strlen(text);
    src_register(s->name, s->text);
    s->line = 1;
    s->col = 1;
    s->prev = lx->src;
    lx->src = s;
}

int lex_push_file(Lexer *lx, const char *path)
{
    char *t = read_file(path, NULL);
    if (!t) return 0;
    lex_push_text(lx, path, t);
    free(t);
    return 1;
}

static int peekc(Src *s) { return s->pos < s->len ? (unsigned char)s->text[s->pos] : -1; }

static void advance(Src *s)
{
    if (s->pos >= s->len) return;
    if (s->text[s->pos] == '\n') { s->line++; s->col = 1; } else s->col++;
    s->pos++;
}

Loc lex_loc(Lexer *lx)
{
    Loc l = { NULL, 0, 0 };
    if (lx->src) { l.file = lx->src->name; l.line = lx->src->line; l.col = lx->src->col; }
    return l;
}

int lex_word(Lexer *lx, Buf *out, Loc *loc)
{
    if (!out->s) buf_putc(out, 0);                    /* out->s is a string, even when empty */
    out->n = 0;
    out->s[0] = 0;
    for (;;) {
        Src *s = lx->src;
        int c;
        if (!s) return 0;
        while ((c = peekc(s)) >= 0 && isspace(c)) advance(s);
        if (c < 0) {                         /* end of this file: back to the includer */
            lx->src = s->prev;
            continue;
        }
        if (loc) { loc->file = s->name; loc->line = s->line; loc->col = s->col; }
        while ((c = peekc(s)) >= 0 && !isspace(c)) {
            buf_putc(out, (char)c);
            advance(s);
        }
        return (int)out->n;
    }
}

int lex_parse(Lexer *lx, char delim, Buf *out)
{
    Src *s = lx->src;
    int c;
    if (!s) return 0;
    if ((c = peekc(s)) >= 0 && isspace(c) && c != '\n') advance(s);   /* the blank after the word */
    while ((c = peekc(s)) >= 0) {
        advance(s);
        if (c == delim) return 1;
        if (delim == ' ' && isspace(c)) return 1;
        if (delim == '\n' && c == '\r') continue;
        buf_putc(out, (char)c);
    }
    return 0;
}

void lex_skip_line(Lexer *lx)
{
    Src *s = lx->src;
    int c;
    if (!s) return;
    while ((c = peekc(s)) >= 0 && c != '\n') advance(s);
}

int lex_line(Lexer *lx, Buf *out)
{
    Src *s = lx->src;
    int c;
    if (!out->s) buf_putc(out, 0);
    out->n = 0;
    out->s[0] = 0;
    if (!s || s->pos >= s->len) return 0;
    while ((c = peekc(s)) >= 0 && c != '\n') {
        advance(s);
        if (c != '\r') buf_putc(out, (char)c);
    }
    advance(s);
    return 1;
}

int lex_line_starts(Lexer *lx, const char *word)
{
    Src *s = lx->src;
    size_t p, n = strlen(word), i;
    if (!s) return 0;
    for (p = s->pos; p < s->len && (s->text[p] == ' ' || s->text[p] == '\t'); p++) ;
    if (p + n > s->len) return 0;
    for (i = 0; i < n; i++)
        if (toupper((unsigned char)s->text[p + i]) != toupper((unsigned char)word[i])) return 0;
    if (p + n < s->len && !isspace((unsigned char)s->text[p + n])) return 0;
    while (s->pos < p + n) advance(s);
    return 1;
}

static int digit_value(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    c = toupper(c);
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return 99;
}

int parse_number(const char *s, int base, int64_t *value, int *is_double)
{
    int neg = 0, any = 0, dbl = 0;
    uint64_t v = 0;
    size_t len = strlen(s);
    *is_double = 0;
    /* character literal 'c' or 'c */
    if (s[0] == '\'' && ((len == 3 && s[2] == '\'') || len == 2)) {
        *value = (unsigned char)s[1];
        return 1;
    }
    if (*s == '-') { neg = 1; s++; }
    if (*s == '$') { base = 16; s++; } else if (*s == '#') { base = 10; s++; } else if (*s == '%') { base = 2; s++; }
    if (!neg && *s == '-') { neg = 1; s++; }
    for (; *s; s++) {
        int d;
        if (*s == '.') { dbl = 1; continue; }
        d = digit_value((unsigned char)*s);
        if (d >= base) return 0;
        v = udcell_of(v * (uint64_t)base + (uint64_t)d);     /* wraps to a double cell */
        any = 1;
    }
    if (!any) return 0;
    *value = dcell_of(neg ? 0 - v : v);
    *is_double = dbl;
    return 1;
}
