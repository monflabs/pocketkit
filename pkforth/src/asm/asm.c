/* asm.c - the assembler's engine (see asm.h): lines, labels, symbols, expressions, the
 * directives of each dialect, passes, the bytes, the listing. The processors are in
 * z80asm.c, m68kasm.c, lh5801asm.c, m6502asm.c, m6809asm.c, i86asm.c and hd61700asm.c. */
#include "asm.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PASSES 60

typedef struct {
    char *name;
    long long v;
    int rel;
    int pass;                   /* the last pass that defined it; 0: never */
} Sym;

typedef struct {
    unsigned long addr;
    int data;                   /* of SECTION .data */
    VEC(unsigned char) d;
} Chunk;

struct Asm {
    const AsmCpu *cpu;
    const char *name;
    int line;                   /* 1-based, for the messages */
    /* in a CODE block of pkforth's output, between "; CODE file:line" and "; END-CODE": its
       errors are given at that line of the Forth source */
    char *map_name;
    int map_line, map_at, code_errors;
    int pass, final, changed, errors, stop;
    /* statements */
    int stmt;
    VEC(unsigned char) flags;   /* by statement */
    /* symbols: open hashing */
    Sym *syms;
    int nsyms, cap;
    /* output */
    VEC(Chunk) chunks;
    int cur;
    /* sections: the chunks where .text and .data go on (data_at -1: no .data yet), what
       SECTION .data asked for, and where the code ended in the last pass */
    int text_at, data_at;
    unsigned long data_align, text_end;
    long long data_vstart;      /* -1: the data's addresses follow the code's */
    unsigned long stmt_pc;
    int page;                   /* the 6809's direct page: SETDP */
    int msfirst;                /* TASM's .MSFIRST: .WORD high byte first */
    VEC(unsigned long) relocs;
    int unmovable;
    char **rewrite;             /* by line, in the last pass */
    int nlines;
    const char *src;            /* the line being assembled, as written */
    size_t mn_off;              /* where its instruction starts in it; (size_t)-1: not alone */
    const char *comment;        /* its comment, from the ';', or NULL */
};

/* ---------------------------------------------------------------- small helpers */

int asm_ieq(const char *a, const char *b)
{
    while (*a && toupper((unsigned char)*a) == toupper((unsigned char)*b)) a++, b++;
    return !*a && !*b;
}

static int id_start(int c) { return isalpha(c) || c == '_' || c == '.'; }
static int id_char(int c) { return isalnum(c) || c == '_' || c == '.'; }
static const char *skip_sp(const char *p) { while (*p == ' ' || *p == '\t') p++; return p; }

static void trim(char *s)
{
    size_t n = strlen(s), i = 0;
    while (n && isspace((unsigned char)s[n - 1])) s[--n] = 0;
    while (s[i] == ' ' || s[i] == '\t') i++;
    if (i) memmove(s, s + i, n - i + 1);
}

/* the dialects that share Zilog's way: colons after labels, 0FFh, $ for here (not Casio's, where
   it is a register), precedence */
static int zilog_like(const Asm *a)
{
    AsmDialect d = a->cpu->dialect;
    return d == DIALECT_ZILOG || d == DIALECT_INTEL || d == DIALECT_CASIO;
}
static int casio(const Asm *a) { return a->cpu->dialect == DIALECT_CASIO; }

/* the length of a quoted item starting at p (p[0] is the quote), 0 if it is no quote:
 * "..." always; '...' in Motorola's syntax (with '' inside); elsewhere only 'c' */
static int quoted_len(const Asm *a, const char *p)
{
    int i;
    if (*p == '"') {
        for (i = 1; p[i] && p[i] != '"'; i++)
            if (p[i] == '\\' && a->cpu->dialect == DIALECT_TASM && p[i + 1]) i++;
        return p[i] ? i + 1 : 0;
    }
    if (*p != '\'') return 0;
    if (a->cpu->dialect == DIALECT_MOTOROLA) {
        for (i = 1; p[i]; i++) {
            if (p[i] == '\'') {
                if (p[i + 1] == '\'') { i++; continue; }
                return i + 1;
            }
        }
        return 0;
    }
    if (casio(a)) {                                         /* '..' as ".." */
        for (i = 1; p[i] && p[i] != '\''; i++) { }
        return p[i] ? i + 1 : 0;
    }
    if (p[1] && p[2] == '\'') return 3;
    if (p[1] == '\\' && p[2] && p[3] == '\'') return 4;
    return 0;
}

int asm_wrapped(const char *s)
{
    size_t n = strlen(s), i;
    int depth = 0;
    if (n < 2 || s[0] != '(' || s[n - 1] != ')') return 0;
    for (i = 0; i < n; i++) {
        if (s[i] == '(') depth++;
        else if (s[i] == ')') depth--;
        if (depth == 0 && i < n - 1) return 0;
    }
    return 1;
}

int asm_split(Asm *a, const char *s, char out[][ASM_MAX_TEXT + 1], int max)
{
    int n = 0, depth = 0, too_long = 0;
    size_t k = 0;
    char q = 0;
    if (!*skip_sp(s)) return 0;
    for (; ; s++) {
        char ch = *s;
        size_t take = 1;
        if (q) {
            if (ch == q) q = 0;
        } else if (ch == '"' || (ch == '\'' && casio(a))) q = ch;
        else if (ch == '\'' && s[1] && s[2] == '\'') take = 3;          /* 'c' */
        else if (ch == '(' || ch == '[') depth++;
        else if (ch == ')' || ch == ']') depth--;
        if (!ch || (ch == ',' && depth == 0 && !q)) {
            if (n < max) { out[n][k] = 0; trim(out[n]); }
            n++;
            k = 0;
            if (!ch || n > max) break;
            continue;
        }
        if (n < max) {
            if (k + take > ASM_MAX_TEXT) too_long = 1;
            else { memcpy(out[n] + k, s, take); k += take; }
        }
        s += take - 1;
    }
    if (too_long) { asm_error(a, "an operand is too long (more than %d characters)", ASM_MAX_TEXT); return -1; }
    return n;
}

/* ---------------------------------------------------------------- messages */

void asm_error(Asm *a, const char *fmt, ...)
{
    va_list ap;
    if (!a->final) return;
    if (a->map_name) {
        fprintf(stderr, "%s:%d: error: ", a->map_name, a->map_line + 1 + (a->line - a->map_at));
        a->code_errors++;
    } else fprintf(stderr, "%s:%d: ", a->name, a->line);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    a->errors++;
}

int asm_final(Asm *a) { return a->final; }
const char *asm_cpu_name(Asm *a) { return a->cpu->name; }

const AsmCpu *asm_cpu_for(const char *cpu)
{
    if (!strcmp(cpu, "lh5801")) return &asm_cpu_lh5801;
    if (!strcmp(cpu, "m68k")) return &asm_cpu_m68k;
    if (!strcmp(cpu, "z80")) return &asm_cpu_z80;
    if (!strcmp(cpu, "ez80")) return &asm_cpu_ez80;
    if (!strcmp(cpu, "6502")) return &asm_cpu_6502;
    if (!strcmp(cpu, "6809")) return &asm_cpu_6809;
    if (!strcmp(cpu, "8086")) return &asm_cpu_8086;
    if (!strcmp(cpu, "80186")) return &asm_cpu_80186;
    if (!strcmp(cpu, "hd61700")) return &asm_cpu_hd61700;
    return NULL;
}

int asm_range(Asm *a, AVal v, long long lo, long long hi, const char *what)
{
    if (!a->final || (v.v >= lo && v.v <= hi)) return 1;
    asm_error(a, "%s out of range: %lld", what, v.v);
    return 0;
}

/* ---------------------------------------------------------------- symbols */

static unsigned hash(const char *s) { unsigned h = 2166136261u; while (*s) h = (h ^ (unsigned char)*s++) * 16777619u; return h; }

static Sym *sym_get(Asm *a, const char *name, int create)
{
    unsigned h;
    int i;
    if (!a->cap) {
        a->cap = 1024;
        a->syms = xcalloc((size_t)a->cap, sizeof *a->syms);
    }
    if (create && a->nsyms * 2 >= a->cap) {
        Sym *old = a->syms;
        int oc = a->cap, k;
        a->cap *= 2;
        a->syms = xcalloc((size_t)a->cap, sizeof *a->syms);
        for (k = 0; k < oc; k++)
            if (old[k].name) {
                unsigned j = hash(old[k].name) & (unsigned)(a->cap - 1);
                while (a->syms[j].name) j = (j + 1) & (unsigned)(a->cap - 1);
                a->syms[j] = old[k];
            }
        free(old);
    }
    h = hash(name) & (unsigned)(a->cap - 1);
    for (i = 0; i < a->cap; i++) {
        Sym *s = &a->syms[(h + (unsigned)i) & (unsigned)(a->cap - 1)];
        if (!s->name) {
            if (!create) return NULL;
            s->name = xstrdup(name);
            a->nsyms++;
            return s;
        }
        if (!strcmp(s->name, name)) return s;
    }
    return NULL;
}

static void define(Asm *a, const char *name, AVal v)
{
    Sym *s = sym_get(a, name, 1);
    if (s->pass == a->pass) { asm_error(a, "%s is defined twice", name); return; }
    if (s->pass == 0 || s->v != v.v || s->rel != v.rel) {
        if (a->final) asm_error(a, "%s moved in the last pass", name);
        a->changed = 1;
    }
    s->v = v.v;
    s->rel = v.rel;
    s->pass = a->pass;
}

/* ---------------------------------------------------------------- expressions */

typedef struct { Asm *a; const char *p; int bad; } EP;

static AVal mk(long long v, int rel) { AVal r; r.v = v; r.rel = rel; r.known = 1; return r; }

static AVal ep_expr(EP *e);

/* Casio: X.H and X.L (or .U and .D), the high and the low byte of the value just read; .N, its
 * complement */
static AVal ep_part(EP *e, AVal v)
{
    int c;
    if (!casio(e->a) || e->p[0] != '.' || !e->p[1] || id_char((unsigned char)e->p[2])) return v;
    c = toupper((unsigned char)e->p[1]);
    if (c == 'H' || c == 'U') v.v = v.v >> 8 & 255;
    else if (c == 'L' || c == 'D') v.v &= 255;
    else if (c == 'N') v.v = ~v.v & 0xFFFF;
    else return v;
    e->p += 2;
    if (v.rel) v.rel = ASM_REL_BAD;
    return v;
}

static int digit_val(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return 99;
}

static int parse_digits(const char *s, size_t n, int base, long long *out)
{
    long long v = 0;
    size_t i;
    if (!n) return 0;
    for (i = 0; i < n; i++) {
        int d = digit_val((unsigned char)s[i]);
        if (d >= base) return 0;
        v = v * base + d;
    }
    *out = v;
    return 1;
}

static AVal ep_atom(EP *e)
{
    Asm *a = e->a;
    AsmDialect d = a->cpu->dialect;
    const char *p = e->p = skip_sp(e->p);
    long long v;
    if (*p == '(') {
        AVal r;
        e->p = p + 1;
        r = ep_expr(e);
        e->p = skip_sp(e->p);
        if (*e->p != ')') { e->bad = 1; return r; }
        e->p++;
        return ep_part(e, r);
    }
    if (*p == '-' || *p == '+' || *p == '~' || (*p == '!' && p[1] != '=')) {
        AVal r;
        char op = *p;
        e->p = p + 1;
        r = ep_atom(e);
        if (op == '-') { r.v = -r.v; r.rel = r.rel == ASM_REL_BAD ? r.rel : -r.rel; }
        else if (op == '~') { r.v = ~r.v; if (r.rel) r.rel = ASM_REL_BAD; }
        else if (op == '!') { r.v = !r.v; if (r.rel) r.rel = ASM_REL_BAD; }
        return r;
    }
    if (casio(a)) {
        if (*p == '&' && p[1] && strchr("HhBb", p[1])) {              /* &Hhex, &Bbinary */
            size_t n = 2;
            while (isxdigit((unsigned char)p[n])) n++;
            if (!parse_digits(p + 2, n - 2, toupper((unsigned char)p[1]) == 'H' ? 16 : 2, &v)) { e->bad = 1; v = 0; }
            e->p = p + n;
            return ep_part(e, mk(v, 0));
        }
        if (*p == '"' || *p == '\'') {                                /* 'a', 'ab': b is the high byte */
            int n = quoted_len(a, p);
            if (n < 3 || n > 4) { e->bad = 1; return mk(0, 0); }
            e->p = p + n;
            return ep_part(e, mk((unsigned char)p[1] | (n == 4 ? (unsigned char)p[2] << 8 : 0), 0));
        }
        if (*p == '$') { e->bad = 1; return mk(0, 0); }
    }
    if (*p == '$' && isxdigit((unsigned char)p[1])) {                 /* $hex */
        size_t n = 1;
        while (isxdigit((unsigned char)p[n])) n++;
        parse_digits(p + 1, n - 1, 16, &v);
        e->p = p + n;
        return mk(v, 0);
    }
    if ((*p == '$' && d != DIALECT_MOTOROLA) || (*p == '*' && !zilog_like(a))) {   /* here */
        e->p = p + 1;
        return mk((long long)a->stmt_pc, 1);
    }
    if (*p == '%' && (p[1] == '0' || p[1] == '1')) {
        size_t n = 1;
        while (p[n] == '0' || p[n] == '1') n++;
        parse_digits(p + 1, n - 1, 2, &v);
        e->p = p + n;
        return mk(v, 0);
    }
    if (*p == '@' && !zilog_like(a) && p[1] >= '0' && p[1] <= '7') {
        size_t n = 1;
        while (p[n] >= '0' && p[n] <= '7') n++;
        parse_digits(p + 1, n - 1, 8, &v);
        e->p = p + n;
        return mk(v, 0);
    }
    if (isdigit((unsigned char)*p)) {
        size_t n = 0;
        int ok;
        char last;
        if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X') && zilog_like(a)) {
            n = 2;
            while (isxdigit((unsigned char)p[n])) n++;
            ok = parse_digits(p + 2, n - 2, 16, &v);
            e->p = p + n;
            if (!ok) e->bad = 1;
            return mk(v, 0);
        }
        while (isalnum((unsigned char)p[n])) n++;
        last = (char)tolower((unsigned char)p[n - 1]);
        if (last == 'h') ok = parse_digits(p, n - 1, 16, &v);
        else if (parse_digits(p, n, 10, &v)) ok = 1;
        else if (last == 'b') ok = parse_digits(p, n - 1, 2, &v);
        else if (last == 'o' || last == 'q') ok = parse_digits(p, n - 1, 8, &v);
        else if (last == 'd') ok = parse_digits(p, n - 1, 10, &v);
        else ok = 0;
        e->p = p + n;
        if (!ok) e->bad = 1;
        return mk(v, 0);
    }
    if (*p == '\'') {
        int n = quoted_len(a, p), i;
        v = 0;
        if (!n) { e->bad = 1; return mk(0, 0); }
        if (n == 4 && p[1] == '\\') {
            char c = p[2];
            v = c == 'n' ? 10 : c == 'r' ? 13 : c == 't' ? 9 : c == '0' ? 0 : (unsigned char)c;
        } else
            for (i = 1; i < n - 1; i++) {
                if (p[i] == '\'' && p[i + 1] == '\'') i++;
                v = (v << 8) | (unsigned char)p[i];
            }
        e->p = p + n;
        return mk(v, 0);
    }
    if (id_start((unsigned char)*p)) {
        char name[ASM_MAX_TEXT + 1];
        size_t n = 0;
        Sym *s;
        while (id_char((unsigned char)p[n]) && !(p[n] == '.' && casio(a))) n++;
        if (n > ASM_MAX_TEXT) {
            asm_error(a, "a name is too long (more than %d characters)", ASM_MAX_TEXT);
            e->p = p + n;
            return mk(0, 0);
        }
        memcpy(name, p, n);
        name[n] = 0;
        e->p = p + n;
        s = sym_get(a, name, 0);
        if (s && s->pass) return ep_part(e, mk(s->v, s->rel));
        {
            AVal r = mk(0, 0);
            r.known = 0;
            if (a->final) asm_error(a, "undefined symbol: %s", name);
            return ep_part(e, r);
        }
    }
    e->bad = 1;
    return mk(0, 0);
}

/* the binary operator at e->p, its length in *len; 0 if none */
static int ep_binop(EP *e, int *len)
{
    const char *p = skip_sp(e->p);
    *len = 1;
    if ((p[0] == '<' && p[1] == '<') || (p[0] == '>' && p[1] == '>') || (p[0] == '=' && p[1] == '=') ||
        (p[0] == '!' && p[1] == '=') || (p[0] == '<' && p[1] == '=') || (p[0] == '>' && p[1] == '=')) {
        *len = 2;
        return p[0] == '<' && p[1] == '<' ? 'L' : p[0] == '>' && p[1] == '>' ? 'R' : p[0] == '=' ? 'E' :
               p[0] == '!' ? 'N' : p[0] == '<' ? 'l' : 'g';
    }
    if (strchr("+-*/%&|^<>=", p[0]) && p[0]) return p[0] == '=' ? 'E' : p[0];
    if (p[0] == '#' && casio(e->a)) return '&';
    return 0;
}

static int prec(int op)
{
    switch (op) {
    case '*': case '/': case '%': return 7;
    case '+': case '-': return 6;
    case 'L': case 'R': return 5;
    case '<': case '>': case 'l': case 'g': return 4;
    case 'E': case 'N': return 3;
    case '&': return 2;
    case '^': return 1;
    case '|': return 0;
    }
    return -1;
}

static AVal apply(EP *e, int op, AVal x, AVal y)
{
    AVal r;
    r.known = x.known && y.known;
    r.rel = (x.rel || y.rel) ? ASM_REL_BAD : 0;
    switch (op) {
    case '+': r.v = x.v + y.v; if (x.rel != ASM_REL_BAD && y.rel != ASM_REL_BAD) r.rel = x.rel + y.rel; break;
    case '-': r.v = x.v - y.v; if (x.rel != ASM_REL_BAD && y.rel != ASM_REL_BAD) r.rel = x.rel - y.rel; break;
    case '*': r.v = x.v * y.v; break;
    case '/': r.v = y.v ? x.v / y.v : 0; if (!y.v && r.known) e->bad = 2; break;
    case '%': r.v = y.v ? x.v % y.v : 0; if (!y.v && r.known) e->bad = 2; break;
    case 'L': r.v = (long long)((unsigned long long)x.v << (y.v & 63)); break;
    case 'R': r.v = x.v >> (y.v & 63); break;
    case '&': r.v = x.v & y.v; break;
    case '^': r.v = x.v ^ y.v; break;
    case '|': r.v = x.v | y.v; break;
    case '<': r.v = x.v < y.v; break;
    case '>': r.v = x.v > y.v; break;
    case 'l': r.v = x.v <= y.v; break;
    case 'g': r.v = x.v >= y.v; break;
    case 'E': r.v = x.v == y.v; break;
    case 'N': r.v = x.v != y.v; break;
    default: r.v = 0; break;
    }
    if (r.rel && r.rel != ASM_REL_BAD && (r.rel > 100 || r.rel < -100)) r.rel = ASM_REL_BAD;
    return r;
}

/* precedence climbing; TASM: no precedence, left to right */
static AVal ep_bin(EP *e, int minp)
{
    AVal x = ep_atom(e);
    for (;;) {
        int len, op = ep_binop(e, &len), p;
        AVal y;
        if (!op) return x;
        p = e->a->cpu->dialect == DIALECT_TASM ? 0 : prec(op);
        if (p < minp) return x;
        e->p = skip_sp(e->p) + len;
        y = e->a->cpu->dialect == DIALECT_TASM ? ep_atom(e) : ep_bin(e, p + 1);
        x = apply(e, op, x, y);
    }
}

static AVal ep_expr(EP *e) { return ep_bin(e, 0); }

AVal asm_expr(Asm *a, const char *text)
{
    EP e;
    AVal r;
    e.a = a;
    e.p = text;
    e.bad = 0;
    r = ep_expr(&e);
    if (*skip_sp(e.p)) e.bad = 1;
    if (e.bad == 1) asm_error(a, "bad expression: %s", text);
    else if (e.bad == 2) asm_error(a, "division by zero: %s", text);
    return r;
}

/* ---------------------------------------------------------------- output */

static Chunk *cur(Asm *a) { return &a->chunks.a[a->cur]; }

unsigned long asm_pc(Asm *a) { return a->stmt_pc; }
unsigned long asm_here(Asm *a) { Chunk *c = cur(a); return c->addr + (unsigned long)c->d.n; }

void asm_byte(Asm *a, int b) { VEC_PUSH(cur(a)->d, (unsigned char)(b & 0xFF)); }

void asm_word(Asm *a, long long v, int big, int bytes)
{
    int i;
    for (i = 0; i < bytes; i++) asm_byte(a, (int)(v >> (8 * (big ? bytes - 1 - i : i))));
}

void asm_reloc(Asm *a, AVal v)
{
    if (!a->final) return;
    if (v.rel == 1) VEC_PUSH(a->relocs, asm_here(a));
    else if (v.rel) a->unmovable++;
}

static void set_org(Asm *a, unsigned long addr)
{
    Chunk c;
    if (cur(a)->d.n == 0) { cur(a)->addr = addr; return; }
    memset(&c, 0, sizeof c);
    c.addr = addr;
    VEC_PUSH(a->chunks, c);
    a->cur = a->chunks.n - 1;
    a->text_at = a->cur;
}

/* the start of .data, for a code that ends at end: aligned; its place in the file */
static unsigned long data_place(const Asm *a, unsigned long end)
{
    return a->data_align > 1 ? (end + a->data_align - 1) / a->data_align * a->data_align : end;
}

/* SECTION NAME [align=N] [vstart=ADDR] (NASM's words) */
static void section(Asm *a, const char *ops)
{
    char w[ASM_MAX_TEXT + 1];
    const char *p = skip_sp(ops);
    int data = 0, first = 1;
    while (*p) {
        size_t n = 0;
        while (p[n] && !isspace((unsigned char)p[n])) n++;
        if (n > ASM_MAX_TEXT) { asm_error(a, "an operand is too long"); return; }
        memcpy(w, p, n);
        w[n] = 0;
        p = skip_sp(p + n);
        if (first) {
            data = !strcmp(w, ".data");
            if (!data && strcmp(w, ".text")) { asm_error(a, "SECTION .text or .data"); return; }
            first = 0;
        } else if (data && !strncmp(w, "align=", 6)) a->data_align = (unsigned long)asm_expr(a, w + 6).v;
        else if (data && !strncmp(w, "vstart=", 7)) a->data_vstart = asm_expr(a, w + 7).v;
        else { asm_error(a, "SECTION: align=N and vstart=ADDR, for .data: %s", w); return; }
    }
    if (first) { asm_error(a, "SECTION .text or .data"); return; }
    if (!data) { a->cur = a->text_at; return; }
    if (a->data_at < 0) {
        Chunk c;
        memset(&c, 0, sizeof c);
        c.data = 1;
        c.addr = a->data_vstart >= 0 ? (unsigned long)a->data_vstart : data_place(a, a->text_end);
        VEC_PUSH(a->chunks, c);
        a->data_at = a->chunks.n - 1;
    }
    a->cur = a->data_at;
}

int asm_page(Asm *a) { return a->page; }
void asm_set_page(Asm *a, int page) { a->page = page; }

int asm_stmt(Asm *a) { return a->stmt; }
int asm_flag_at(Asm *a, int stmt) { return stmt < a->flags.n ? a->flags.a[stmt] : 0; }
int asm_flag(Asm *a) { return asm_flag_at(a, a->stmt); }

void asm_set_flag_at(Asm *a, int stmt, int f)
{
    while (a->flags.n <= stmt) VEC_PUSH(a->flags, 0);
    if (a->flags.a[stmt] != f) { a->flags.a[stmt] = (unsigned char)f; a->changed = 1; }
}

void asm_set_flag(Asm *a, int f) { asm_set_flag_at(a, a->stmt, f); }

/* the instruction becomes text, whose other lines are more instructions; the label and the
 * comment of the line stay */
void asm_rewrite(Asm *a, const char *text)
{
    Buf b = { 0 };
    const char *p = text;
    int first = 1;
    if (!a->final || !a->rewrite || a->line < 1 || a->line > a->nlines) return;
    if (a->mn_off == (size_t)-1) { asm_error(a, "cannot rewrite a line of several statements"); return; }
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        if (first) {
            size_t col;
            buf_printf(&b, "%.*s", (int)a->mn_off, a->src);
            for (col = a->mn_off; col < 8; col++) buf_putc(&b, ' ');
            buf_printf(&b, "%.*s", (int)n, p);
            if (a->comment) {
                for (col = a->mn_off < 8 ? 8 + n : a->mn_off + n; col < 40; col++) buf_putc(&b, ' ');
                buf_printf(&b, " %s", a->comment);
            }
            first = 0;
        } else buf_printf(&b, "\n        %.*s", (int)n, p);
        p = e ? e + 1 : p + n;
    }
    free(a->rewrite[a->line - 1]);
    a->rewrite[a->line - 1] = b.s ? b.s : xstrdup("");
}

/* ---------------------------------------------------------------- directives */

/* the bytes of a quoted string item ("..." or Motorola's '...') */
static int string_item(Asm *a, const char *s)
{
    size_t n = strlen(s), i;
    if (n < 2 || (s[0] != '"' && !(s[0] == '\'' && (casio(a) || (a->cpu->dialect == DIALECT_MOTOROLA && n > 3)))) || s[n - 1] != s[0]) return 0;
    if ((int)n != quoted_len(a, s)) return 0;
    for (i = 1; i < n - 1; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '\\' && s[0] == '"' && a->cpu->dialect == DIALECT_TASM && i + 1 < n - 1) {
            char e = s[++i];
            c = (unsigned char)(e == 'n' ? 10 : e == 'r' ? 13 : e == 't' ? 9 : e == 'b' ? 8 : e == 'f' ? 12 : e);
        } else if (c == '\'' && s[0] == '\'' && !casio(a)) i++;
        asm_byte(a, c);
    }
    return 1;
}

static void data(Asm *a, const char *ops, int size, int strings)
{
    static char args[65][ASM_MAX_TEXT + 1];
    int n = asm_split(a, ops, args, 64), i;
    if (n < 0) return;
    if (n > 64) { asm_error(a, "too many items"); n = 64; }
    if (!n) asm_error(a, "data expected");
    for (i = 0; i < n; i++) {
        AVal v;
        if (strings && string_item(a, args[i])) continue;
        v = asm_expr(a, args[i]);
        if (size == 1) asm_range(a, v, -128, 255, "byte");
        else if (size == 2) asm_range(a, v, -32768, 65535, "word");
        else if (size == 3) asm_range(a, v, -8388608, 16777215, "24-bit value");
        if (size == 4) asm_reloc(a, v);
        asm_word(a, v.v, size == 2 && a->cpu->dialect == DIALECT_TASM ? a->msfirst : a->cpu->big_endian, size);
    }
}

static void reserve(Asm *a, const char *ops, int unit)
{
    static char args[5][ASM_MAX_TEXT + 1];
    int n = asm_split(a, ops, args, 4);
    AVal c, f;
    if (n < 0) return;
    long long i;
    f.v = 0;
    if (n < 1 || n > 2) { asm_error(a, "a count expected"); return; }
    c = asm_expr(a, args[0]);
    if (n == 2) f = asm_expr(a, args[1]);
    if (!c.known && !a->final) return;
    if (c.v < 0 || c.v > 16 * 1024 * 1024) { asm_error(a, "bad count: %lld", c.v); return; }
    for (i = 0; i < c.v * unit; i++) asm_byte(a, (int)f.v);
}

/* 1 if mn (upper case) was a directive */
static int directive(Asm *a, const char *mn, const char *ops)
{
    AsmDialect d = a->cpu->dialect;
    const char *m = (d == DIALECT_TASM && mn[0] == '.') ? mn + 1 : mn;
    if (!strcmp(m, "ORG") || (d == DIALECT_ZILOG && !strcmp(mn, ".ORG"))) {
        AVal v = asm_expr(a, ops);
        if (cur(a)->data) { asm_error(a, "ORG in SECTION .data"); return 1; }
        set_org(a, (unsigned long)v.v);
        return 1;
    }
    if (!strcmp(m, "END")) { a->stop = 1; return 1; }
    if (d == DIALECT_ZILOG) {
        if (!strcmp(mn, "DEFB") || !strcmp(mn, "DB") || !strcmp(mn, "DEFM")) { data(a, ops, 1, 1); return 1; }
        if (!strcmp(mn, "DEFW") || !strcmp(mn, "DW")) { data(a, ops, 2, 0); return 1; }
        if (!strcmp(mn, "DW24") || !strcmp(mn, "DEFP")) { data(a, ops, 3, 0); return 1; }
        if (!strcmp(mn, "DEFS") || !strcmp(mn, "DS")) { reserve(a, ops, 1); return 1; }
        if (!strcmp(mn, ".ASSUME")) {
            const char *p = skip_sp(ops);
            if (strncmp(p, "ADL", 3) && strncmp(p, "adl", 3)) { asm_error(a, ".ASSUME ADL=1 expected"); return 1; }
            p = skip_sp(p + 3);
            if (*p != '=') { asm_error(a, ".ASSUME ADL=1 expected"); return 1; }
            if (asm_expr(a, p + 1).v != (!strcmp(a->cpu->name, "ez80")))
                asm_error(a, "this is %s: ADL=%d", a->cpu->name, !strcmp(a->cpu->name, "ez80"));
            return 1;
        }
        return 0;
    }
    if (d == DIALECT_CASIO) {
        if (!strcmp(mn, "DB")) { data(a, ops, 1, 1); return 1; }
        if (!strcmp(mn, "DW")) { data(a, ops, 2, 0); return 1; }
        if (!strcmp(mn, "DS")) { reserve(a, ops, 1); return 1; }
        return 0;                                           /* START, LEVEL: hd61700asm.c */
    }
    if (d == DIALECT_INTEL) {
        if (!strcmp(mn, "DB")) { data(a, ops, 1, 1); return 1; }
        if (!strcmp(mn, "DW")) { data(a, ops, 2, 0); return 1; }
        if (!strcmp(mn, "SECTION") || !strcmp(mn, "SEGMENT")) { section(a, ops); return 1; }
        return 0;                                           /* RESB, BITS, CPU: i86asm.c */
    }
    if (!strcmp(a->cpu->name, "6809")) {
        if (!strcmp(mn, "FCB") || !strcmp(mn, "FCC")) { data(a, ops, 1, 1); return 1; }
        if (!strcmp(mn, "FDB")) { data(a, ops, 2, 0); return 1; }
        if (!strcmp(mn, "RMB")) { reserve(a, ops, 1); return 1; }
        return 0;                                           /* SETDP: m6809asm.c */
    }
    if (d == DIALECT_MOTOROLA) {
        if (!strcmp(mn, "DC.B")) { data(a, ops, 1, 1); return 1; }
        if (!strcmp(mn, "DC.W")) { data(a, ops, 2, 0); return 1; }
        if (!strcmp(mn, "DC.L")) { data(a, ops, 4, 0); return 1; }
        if (!strcmp(mn, "DS.B") || !strcmp(mn, "DS")) { reserve(a, ops, 1); return 1; }
        if (!strcmp(mn, "DS.W")) { reserve(a, ops, 2); return 1; }
        if (!strcmp(mn, "DS.L")) { reserve(a, ops, 4); return 1; }
        if (!strcmp(mn, "EVEN")) { if (asm_here(a) & 1) asm_byte(a, 0); return 1; }
        return 0;
    }
    /* TASM */
    if (!strcmp(m, "BYTE") || !strcmp(m, "DB") || !strcmp(m, "TEXT")) { data(a, ops, 1, 1); return 1; }
    if (!strcmp(m, "WORD") || !strcmp(m, "DW")) { data(a, ops, 2, 0); return 1; }
    if (!strcmp(m, "BLOCK")) { reserve(a, ops, 1); return 1; }
    if (!strcmp(m, "FILL")) {
        static char args[5][ASM_MAX_TEXT + 1];
        int n = asm_split(a, ops, args, 4);
        if (n < 0) return 1;
        char buf[600];
        snprintf(buf, sizeof buf, "%s,%s", n > 0 ? args[0] : "", n > 1 ? args[1] : "255");
        reserve(a, buf, 1);
        return 1;
    }
    if (!strcmp(m, "MSFIRST")) { a->msfirst = 1; return 1; }
    if (!strcmp(m, "LSFIRST")) { a->msfirst = 0; return 1; }
    return 0;
}

/* ---------------------------------------------------------------- statements */

static void statement_body(Asm *a, const char *label, const char *mn, char *ops);

/* s: one statement, without its comment */
static void statement(Asm *a, char *s)
{
    char label[ASM_MAX_TEXT + 1] = "", mn[64];
    const char *p = s;
    size_t n = 0;
    a->stmt_pc = asm_here(a);
    /* a label: an identifier in column 1 (Motorola, TASM: with or without its colon), or an
     * identifier followed by a colon */
    if (isalpha((unsigned char)*p) || *p == '_') {
        while (id_char((unsigned char)p[n])) n++;
        if (n > ASM_MAX_TEXT) { asm_error(a, "a label is too long (more than %d characters)", ASM_MAX_TEXT); return; }
        if (p[n] == ':' || !zilog_like(a)) {
            memcpy(label, p, n);
            label[n] = 0;
            p += n;
            if (*p == ':') p++;
        } else {
            const char *q = skip_sp(p + n);          /* Zilog: NAME EQU X, NAME = X */
            if (*q == '=' || ((q[0] == 'e' || q[0] == 'E') && (q[1] == 'q' || q[1] == 'Q') && (q[2] == 'u' || q[2] == 'U') && isspace((unsigned char)q[3]))) {
                memcpy(label, p, n);
                label[n] = 0;
                p += n;
            }
        }
        n = 0;
    } else {
        const char *q = skip_sp(p);
        while (id_char((unsigned char)q[n])) n++;
        if (n && q[n] == ':' && id_start((unsigned char)*q)) {
            if (n > ASM_MAX_TEXT) { asm_error(a, "a label is too long (more than %d characters)", ASM_MAX_TEXT); return; }
            memcpy(label, q, n);
            label[n] = 0;
            p = q + n + 1;
        }
        n = 0;
    }
    p = skip_sp(p);
    if (a->mn_off != (size_t)-1) a->mn_off = (size_t)(p - s);
    if (!*p) {
        if (*label) define(a, label, mk((long long)a->stmt_pc, 1));
        return;
    }
    if (*p == '=') {                                        /* NAME = X, NAME =X */
        mn[0] = '=';
        mn[1] = 0;
        p++;
    } else {
        while (p[n] && !isspace((unsigned char)p[n])) n++;
        if (n >= sizeof mn) { asm_error(a, "unknown instruction or directive: %.*s...", 20, p); return; }
        for (n = 0; p[n] && !isspace((unsigned char)p[n]); n++) mn[n] = (char)toupper((unsigned char)p[n]);
        mn[n] = 0;
        p += n;
    }
    {
        char *ops = xstrdup(p);
        trim(ops);
        statement_body(a, label, mn, ops);
        free(ops);
    }
}

static void statement_body(Asm *a, const char *label, const char *mn, char *ops)
{
    {
        if (!strcmp(mn, "=") || !strcmp(mn, "EQU") || !strcmp(mn, ".EQU") || (!zilog_like(a) && !strcmp(mn, "SET")) || !strcmp(mn, ".SET")) {
            if (!*label) { asm_error(a, "%s needs a name", mn); return; }
            define(a, label, asm_expr(a, ops));
            return;
        }
        if (*label) define(a, label, mk((long long)a->stmt_pc, 1));
        if (directive(a, mn, ops)) return;
        if (!a->cpu->insn(a, mn, ops)) asm_error(a, "unknown instruction or directive: %s", mn);
    }
}

/* the line without its comment, in place */
static void strip_comment(Asm *a, char *s)
{
    char *p = s;
    if (a->cpu->dialect == DIALECT_MOTOROLA && *s == '*') { *s = 0; return; }
    while (*p) {
        int q = (*p == '"' || *p == '\'') ? quoted_len(a, p) : 0;
        if (q) { p += q; continue; }
        if (*p == ';') { *p = 0; return; }
        p++;
    }
}

static void run_pass(Asm *a, char **lines, int nlines, Buf *list)
{
    int i;
    Chunk c;
    for (i = 0; i < a->chunks.n; i++) free(a->chunks.a[i].d.a);
    a->chunks.n = 0;
    memset(&c, 0, sizeof c);
    VEC_PUSH(a->chunks, c);
    a->cur = 0;
    a->text_at = 0;
    a->data_at = -1;
    a->data_align = 1;
    a->data_vstart = -1;
    a->stmt = 0;
    a->stop = 0;
    a->msfirst = 0;
    a->page = 0;
    a->changed = 0;
    for (i = 0; i < nlines && !a->stop; i++) {
        char *buf = xstrdup(lines[i]), *s = buf, *part;
        unsigned long start = asm_here(a);
        int start_chunk = a->cur;
        size_t start_n = cur(a)->d.n;
        a->line = i + 1;
        if (!strncmp(lines[i], "; CODE ", 7)) {          /* gen_code_blocks() */
            const char *c = strrchr(lines[i], ':');
            free(a->map_name);
            a->map_name = NULL;
            if (c && c > lines[i] + 7) {
                a->map_name = xstrndup(lines[i] + 7, (size_t)(c - (lines[i] + 7)));
                a->map_line = atoi(c + 1);
                a->map_at = i + 2;
            }
        } else if (!strncmp(lines[i], "; END-CODE", 10)) { free(a->map_name); a->map_name = NULL; }
        strip_comment(a, buf);
        a->src = lines[i];
        a->comment = strlen(buf) < strlen(lines[i]) ? lines[i] + strlen(buf) : NULL;
        a->mn_off = 0;
        /* TASM: a backslash outside quotes separates statements */
        for (part = s; ; ) {
            char *q = part, *next = NULL;
            if (a->cpu->dialect == DIALECT_TASM)
                while (*q) {
                    int ql = (*q == '"' || *q == '\'') ? quoted_len(a, q) : 0;
                    if (ql) { q += ql; continue; }
                    if (*q == '\\') { *q = 0; next = q + 1; a->mn_off = (size_t)-1; break; }
                    q++;
                }
            {
                size_t n = strlen(part);
                while (n && isspace((unsigned char)part[n - 1])) part[--n] = 0;
            }
            if (part != s) a->mn_off = (size_t)-1;
            if (*part) { statement(a, part); a->stmt++; }
            if (!next) break;
            part = next;
        }
        if (list && a->final) {
            int k;
            size_t nb = a->cur == start_chunk ? cur(a)->d.n - start_n : 0;
            const unsigned char *b = a->chunks.a[start_chunk].d.a + start_n;
            buf_printf(list, "%06lX  ", start);
            for (k = 0; k < 8; k++) {
                if ((size_t)k < nb) buf_printf(list, "%02X ", b[k]);
                else buf_puts(list, "   ");
            }
            buf_printf(list, "%5d  %s\n", i + 1, lines[i]);
        }
        free(buf);
    }
    {   /* the data comes after the code: its addresses change with the code's size */
        Chunk *t = &a->chunks.a[a->text_at];
        unsigned long end = t->addr + (unsigned long)t->d.n;
        if (a->data_at >= 0 && a->data_vstart < 0 && end != a->text_end) {
            a->changed = 1;
            if (a->final) asm_error(a, "the code's size changed in the last pass");
        }
        a->text_end = end;
        if (a->data_at >= 0 && a->data_vstart >= 0) {       /* its place in the image */
            a->chunks.a[a->data_at].addr = data_place(a, end);
        }
    }
    if (!a->final && a->cpu->end_pass) a->cpu->end_pass(a);
}

int asm_run(const AsmCpu *cpu, const char *name, const char *text, int listing, AsmResult *r)
{
    Asm a;
    char **lines;
    int nlines = 0, cap = 256, i, stable = 0;
    const char *p = text;
    Buf list = { 0 }, out = { 0 };
    memset(&a, 0, sizeof a);
    memset(r, 0, sizeof *r);
    a.cpu = cpu;
    a.name = name;
    lines = xmalloc((size_t)cap * sizeof *lines);
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        if (nlines == cap) { cap *= 2; lines = xrealloc(lines, (size_t)cap * sizeof *lines); }
        lines[nlines] = xstrndup(p, n);
        if (n && lines[nlines][n - 1] == '\r') lines[nlines][n - 1] = 0;
        nlines++;
        p = e ? e + 1 : p + n;
    }
    a.nlines = nlines;
    a.rewrite = xcalloc((size_t)nlines + 1, sizeof *a.rewrite);
    for (a.pass = 1; ; a.pass++) {
        a.final = stable || a.pass == MAX_PASSES;
        if (a.final) {      /* a program past the end of memory: only that error */
            for (i = 0; i < a.chunks.n; i++) {
                Chunk *c = &a.chunks.a[i];
                unsigned long at = c->data && a.data_vstart >= 0 ? (unsigned long)a.data_vstart : c->addr;
                if (c->d.n && at + (unsigned long)c->d.n - 1 > cpu->addr_max) {
                    fprintf(stderr, "%s: program too large: it passes %lXh, the end of the %s's memory\n", name, cpu->addr_max, cpu->name);
                    a.errors++;
                    break;
                }
            }
            if (a.errors) break;
        }
        run_pass(&a, lines, nlines, listing ? &list : NULL);
        if (a.final) break;
        stable = !a.changed && a.pass > 1;
    }
    if (a.pass == MAX_PASSES && a.changed && !a.errors) {
        fprintf(stderr, "%s: the addresses do not settle\n", name);
        a.errors++;
    }
    {   /* the image, from the lowest address to the highest */
        unsigned long lo = ~0UL, hi = 0;
        for (i = 0; i < a.chunks.n; i++) {
            Chunk *c = &a.chunks.a[i];
            if (!c->d.n) continue;
            if (c->addr < lo) lo = c->addr;
            if (c->addr + (unsigned long)c->d.n > hi) hi = c->addr + (unsigned long)c->d.n;
        }
        if (lo == ~0UL) lo = hi = 0;
        r->org = lo;
        r->size = hi - lo;
        r->bin = xcalloc(r->size + 1, 1);
        for (i = 0; i < a.chunks.n; i++) {
            Chunk *c = &a.chunks.a[i];
            if (c->d.n) memcpy(r->bin + (c->addr - lo), c->d.a, (size_t)c->d.n);
        }
    }
    r->relocs = a.relocs.a;
    r->nrelocs = a.relocs.n;
    r->unmovable = a.unmovable;
    for (i = 0; i < nlines; i++) {
        buf_puts(&out, a.rewrite[i] ? a.rewrite[i] : lines[i]);
        buf_putc(&out, '\n');
        free(a.rewrite[i]);
        free(lines[i]);
    }
    r->text = out.s ? out.s : xstrdup("");
    r->code_errors = a.code_errors;
    free(a.map_name);
    r->listing = listing ? (list.s ? list.s : xstrdup("")) : NULL;
    free(a.rewrite);
    free(lines);
    for (i = 0; i < a.chunks.n; i++) free(a.chunks.a[i].d.a);
    free(a.chunks.a);
    free(a.flags.a);
    for (i = 0; i < a.cap; i++) free(a.syms[i].name);
    free(a.syms);
    return a.errors;
}

void asm_result_free(AsmResult *r)
{
    free(r->bin);
    free(r->relocs);
    free(r->text);
    free(r->listing);
    memset(r, 0, sizeof *r);
}
