/* util.c - see util.h */
#include "util.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

int g_errors;

static void oom(void) { fputs("pkforth: out of memory\n", stderr); exit(2); }

void *xmalloc(size_t n) { void *p = malloc(n ? n : 1); if (!p) oom(); return p; }
void *xcalloc(size_t n, size_t size) { void *p = calloc(n ? n : 1, size ? size : 1); if (!p) oom(); return p; }
void *xrealloc(void *p, size_t n) { p = realloc(p, n ? n : 1); if (!p) oom(); return p; }
char *xstrdup(const char *s) { return xstrndup(s, strlen(s)); }
char *xstrndup(const char *s, size_t n)
{
    char *p = xmalloc(n + 1);
    memcpy(p, s, n);
    p[n] = 0;
    return p;
}

void buf_putc(Buf *b, char c)
{
    if (b->n + 2 > b->cap) {
        b->cap = b->cap ? b->cap * 2 : 256;
        b->s = xrealloc(b->s, b->cap);
    }
    b->s[b->n++] = c;
    b->s[b->n] = 0;
}

void buf_puts(Buf *b, const char *s) { while (*s) buf_putc(b, *s++); }

void buf_vprintf(Buf *b, const char *fmt, va_list ap)
{
    char tmp[512];
    va_list ap2;
    int n;
    va_copy(ap2, ap);
    n = vsnprintf(tmp, sizeof tmp, fmt, ap2);
    va_end(ap2);
    if (n < 0) return;
    if ((size_t)n < sizeof tmp) { buf_puts(b, tmp); return; }
    {
        char *big = xmalloc((size_t)n + 1);
        vsnprintf(big, (size_t)n + 1, fmt, ap);
        buf_puts(b, big);
        free(big);
    }
}

void buf_printf(Buf *b, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    buf_vprintf(b, fmt, ap);
    va_end(ap);
}

void buf_free(Buf *b) { free(b->s); b->s = NULL; b->n = b->cap = 0; }

static void vdiag(const char *kind, Loc loc, const char *fmt, va_list ap)
{
    if (loc.file) fprintf(stderr, "%s:%d:%d: ", loc.file, loc.line, loc.col);
    fprintf(stderr, "%s: ", kind);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
}

void diag_error(Loc loc, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vdiag("error", loc, fmt, ap);
    va_end(ap);
    if (++g_errors >= 20) { fputs("pkforth: too many errors\n", stderr); exit(1); }
}

void diag_warn(Loc loc, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vdiag("warning", loc, fmt, ap);
    va_end(ap);
}

void diag_fatal(Loc loc, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vdiag("error", loc, fmt, ap);
    va_end(ap);
    exit(1);
}

int str_ieq(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b)) return 0;
    return *a == *b;
}

void str_upper(char *s) { for (; *s; s++) *s = (char)toupper((unsigned char)*s); }

unsigned str_hash_ci(const char *s)
{
    unsigned h = 2166136261u;
    for (; *s; s++) { h ^= (unsigned)toupper((unsigned char)*s); h *= 16777619u; }
    return h;
}

char *read_file(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    char *p;
    size_t n = 0, cap = 4096, r;
    if (!f) return NULL;
    p = xmalloc(cap);
    while ((r = fread(p + n, 1, cap - n - 1, f)) > 0) {
        n += r;
        if (n + 1 >= cap) { cap *= 2; p = xrealloc(p, cap); }
    }
    fclose(f);
    p[n] = 0;
    if (len) *len = n;
    return p;
}

/* ---- source texts ---- */
typedef struct SrcText { const char *name; const char *text; struct SrcText *next; } SrcText;
static SrcText *src_texts;

void src_register(const char *name, const char *text)
{
    SrcText *t = xmalloc(sizeof *t);
    t->name = name;
    t->text = text;
    t->next = src_texts;
    src_texts = t;
}

static int src_line_x(const char *name, int line, char *out, size_t cap, int trim);
int src_line(const char *name, int line, char *out, size_t cap) { return src_line_x(name, line, out, cap, 1); }
int src_line_raw(const char *name, int line, char *out, size_t cap) { return src_line_x(name, line, out, cap, 0); }

static int src_line_x(const char *name, int line, char *out, size_t cap, int trim)
{
    SrcText *t;
    const char *p, *e;
    size_t n;
    for (t = src_texts; t && t->name != name; t = t->next) ;
    if (!t || line < 1 || cap == 0) return 0;
    for (p = t->text; line > 1 && *p; p++) if (*p == '\n') line--;
    if (line > 1) return 0;
    if (trim) while (*p == ' ' || *p == '\t') p++;
    for (e = p; *e && *e != '\n' && *e != '\r'; e++) ;
    if (trim) while (e > p && (e[-1] == ' ' || e[-1] == '\t')) e--;
    n = (size_t)(e - p);
    if (n >= cap) n = cap - 1;
    memcpy(out, p, n);
    out[n] = 0;
    return 1;
}
