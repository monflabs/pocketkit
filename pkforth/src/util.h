/* util.h - memory, growable arrays, string buffers and diagnostics (C99, standard library only). */
#ifndef UTIL_H
#define UTIL_H

#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>

/* ---- memory (abort on failure) ---- */
void *xmalloc(size_t n);
void *xcalloc(size_t n, size_t size);
void *xrealloc(void *p, size_t n);
char *xstrdup(const char *s);
char *xstrndup(const char *s, size_t n);

/* ---- growable array: struct { T *a; int n, cap; } ---- */
#define VEC(T) struct { T *a; int n, cap; }
#define VEC_PUSH(v, x) do { \
        if ((v).n == (v).cap) { (v).cap = (v).cap ? (v).cap * 2 : 16; \
            (v).a = xrealloc((v).a, (size_t)(v).cap * sizeof *(v).a); } \
        (v).a[(v).n++] = (x); } while (0)

/* ---- string buffer ---- */
typedef struct { char *s; size_t n, cap; } Buf;
void buf_putc(Buf *b, char c);
void buf_puts(Buf *b, const char *s);
void buf_printf(Buf *b, const char *fmt, ...);
void buf_vprintf(Buf *b, const char *fmt, va_list ap);
void buf_free(Buf *b);

/* ---- source locations and diagnostics ---- */
typedef struct { const char *file; int line, col; } Loc;
extern int g_errors;
void diag_error(Loc loc, const char *fmt, ...);
void diag_warn(Loc loc, const char *fmt, ...);
void diag_fatal(Loc loc, const char *fmt, ...);   /* does not return */

/* ---- strings ---- */
int  str_ieq(const char *a, const char *b);        /* case-insensitive equal */
void str_upper(char *s);
unsigned str_hash_ci(const char *s);
char *read_file(const char *path, size_t *len);    /* NULL if it cannot be read */

/* ---- source texts, kept for comments in the generated code ---- */
void src_register(const char *name, const char *text);
/* Line `line` (1-based) of source `name`, trimmed, into out (emptied first, any length).
 * Returns 0 if unknown. */
int src_line(const char *name, int line, Buf *out);
/* The same line, untrimmed, so that columns (1-based) index it directly. */
int src_line_raw(const char *name, int line, Buf *out);

#endif
