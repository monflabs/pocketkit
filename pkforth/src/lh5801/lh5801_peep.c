/* lh5801_peep.c - LH5801 code generation: the peephole passes, on the lines of one word.
 *
 *     %push / %pop                    nothing; so are INC X / DEC X
 *     a register pushed on U, code    PSH X ... POP X: the return stack, which saves a register
 *     that leaves U alone, and the    without A, in half the time
 *     register popped
 *     STA XL / LDA XL                 the load of what A holds, when nothing reads Z after it
 */
#include "lh5801.h"
#include <string.h>

static int is(const char *l, const char *t) { return line_is_code(l) && !strcmp(line_op(l), t); }
static int is_label(const char *l) { return l[0] && l[0] != ' ' && l[0] != ';'; }
static int is_op(const char *l) { return l[0] && line_is_code(l) && *line_op(l) != ';'; }

/* INC r then DEC r, or DEC r then INC r, of a 16-bit register: they change no flag */
static int inc_dec_pair(const char *a, const char *b)
{
    static const char *const R[] = { "X", "Y", "U" };
    int k;
    char i1[16], d1[16];
    for (k = 0; k < 3; k++) {
        snprintf(i1, sizeof i1, "INC     %s", R[k]);
        snprintf(d1, sizeof d1, "DEC     %s", R[k]);
        if ((is(a, i1) && is(b, d1)) || (is(a, d1) && is(b, i1))) return 1;
    }
    return 0;
}

/* ---------------------------------------------------------------- registers saved on S */

/* The lines from i that follow each other, n of them, are the instructions t (with r for %c): their
 * numbers in at[]. No label comes between them. */
static int sequence(Lines *ls, int i, const char *const *t, char r, int *at)
{
    int n;
    char u[24];
    for (n = 0; t[n]; n++, i++) {
        for (; i < ls->n && !is_op(ls->a[i]); i++) if (is_label(ls->a[i])) return 0;
        snprintf(u, sizeof u, t[n], r);
        if (i >= ls->n || !is(ls->a[i], u)) return 0;
        at[n] = i;
    }
    return n;
}

static const char *const push_u[] = { "LDA     %cH", "SIN     U", "LDA     %cL", "SIN     U", NULL };
static const char *const pop_u[] = { "DEC     U", "LDE     U", "STA     %cL", "LDA     (U)", "STA     %cH", NULL };

/* the label that a branch goes to, or NULL */
static const char *target(const char *l)
{
    const char *op = line_op(l);
    if (!is_op(l) || op[0] != 'B' || !strncmp(op, "BIT", 3)) return NULL;
    while (*op && *op != ' ') op++;
    while (*op == ' ') op++;
    return op;
}

static int label_is(const char *l, const char *name)
{
    size_t n = strlen(name);
    return is_label(l) && !strncmp(l, name, n) && l[n] == ':';
}

/* Do all the jumps to the local label at line k come from after line i, and does the branch at
 * line k go to a local label before line end? */
static int label_inside(Lines *ls, int k, int i)
{
    int j;
    if (!strstr(ls->a[k], "__k")) return 0;
    for (j = 0; j < ls->n; j++) {
        const char *t = target(ls->a[j]);
        if (t && label_is(ls->a[k], t) && (j <= i || j > k)) return 0;
    }
    return 1;
}

/* The register pushed on U at line i: the pop that takes it back, if the code between them is
 * straight and does not touch U, S or the data stack in a routine. Both become PSH and POP. */
static int save_on_s(Lines *ls, int i)
{
    int from[8], to[8], k, j, n = 0, depth = 0, r, p, inside[16], ninside = 0;
    char t[24];
    for (r = 'X'; r <= 'Y' && !(n = sequence(ls, i, push_u, (char)r, from)); r++) ;
    if (!n) return 0;
    for (k = from[n - 1] + 1; k < ls->n; k++) {
        const char *l = ls->a[k], *op, *g;
        if (!l[0] || l[0] == ';') continue;
        if (is_label(l)) { if (!label_inside(ls, k, i)) return 0; continue; }
        if (!is_op(l)) continue;
        for (p = 'X'; !depth && p <= 'Y'; p++) {
            if (!sequence(ls, k, pop_u, (char)p, to)) continue;
            for (j = 0; j < ninside; j++) {                 /* no branch over the pop */
                int e;
                for (e = i; e < k && !label_is(ls->a[e], target(ls->a[inside[j]])); e++) ;
                if (e == k) return 0;
            }
            for (j = 1; j < 4; j++) line_kill(ls, from[j]);
            for (j = 1; j < 5; j++) line_kill(ls, to[j]);
            snprintf(t, sizeof t, "        PSH     %c", r); lines_set(ls, from[0], t);
            snprintf(t, sizeof t, "        POP     %c", p); lines_set(ls, to[0], t);
            return 1;
        }
        op = line_op(l);
        if ((g = target(l)) != NULL) {
            if (!strstr(g, "__k") || ninside == 16) return 0;
            inside[ninside++] = k;
            continue;
        }
        if (!strncmp(op, "PSH", 3)) { depth++; continue; }
        if (!strncmp(op, "POP", 3)) { if (--depth < 0) return 0; continue; }
        if (!strncmp(op, "SJP", 3) || !strncmp(op, "JMP", 3) || !strncmp(op, "RT", 2) || !isupper((unsigned char)*op)) return 0;
        while (*op && *op != ' ') op++;
        while (*op == ' ') op++;
        if (!strcmp(op, "U") || !strcmp(op, "(U)") || !strcmp(op, "UH") || !strcmp(op, "UL") || !strncmp(op, "UH,", 3)
            || !strncmp(op, "UL,", 3) || op[0] == 'S' || !strcmp(op, "P")) return 0;
    }
    return 0;
}

/* ---------------------------------------------------------------- what A holds */

#define NHELD 6
typedef struct { char s[NHELD][GEN_MAX_LABEL + 32]; int n; } Held;

static int holds(Held *h, const char *op) { int k; for (k = 0; k < h->n; k++) if (!strcmp(h->s[k], op)) return 1; return 0; }
/* Not a byte at a numeric address, or read through X or Y: it may be a register of the machine,
 * where each read counts. (U) is the data stack. */
static void hold(Held *h, const char *op)
{
    const char *p = op;
    while (*p == '#' || *p == '(') p++;
    if (p > op && ((!isalpha((unsigned char)*p) && *p != '_') || !strncmp(p, "X)", 2) || !strncmp(p, "Y)", 2))) return;
    if (holds(h, op) || h->n == NHELD || strlen(op) >= sizeof h->s[0]) return;
    strcpy(h->s[h->n++], op);
}

/* forget the entries that name register r ('X' 'Y' 'U'), or those in memory (r 0) */
static void forget(Held *h, char r)
{
    int k, n = 0;
    for (k = 0; k < h->n; k++) {
        const char *s = h->s[k];
        int mem = s[0] == '(', of_r = r && (s[0] == r || (mem && s[1] == r && s[2] == ')'));
        if (r ? of_r : mem) continue;
        if (n != k) strcpy(h->s[n], s);
        n++;
    }
    h->n = n;
}

/* is Z set again before anything can read it, from line i on? */
static int z_dead(Lines *ls, int i)
{
    static const char *const sets[] = { "LDA", "LDE", "LIN", "ADC", "ADI", "SBC", "SBI", "CPA", "CPI", "EAI", "ANI", "ORI", "SHL", "SHR", NULL };
    static const char *const passes[] = { "STA", "SIN", "INC", "DEC", "LDX", "STX", "PSH", "REC", "SEC", NULL };
    int k;
    for (; i < ls->n; i++) {
        const char *op;
        if (is_label(ls->a[i])) return 0;
        if (!is_op(ls->a[i])) continue;
        op = line_op(ls->a[i]);
        for (k = 0; sets[k]; k++) if (!strncmp(op, sets[k], 3)) return 1;
        if (!strncmp(op, "RTN", 3) || !strncmp(op, "SJP", 3) || !strncmp(op, "JMP", 3)) return 1;
        if (!strncmp(op, "LDI", 3)) { if (op[8] == 'A') return 1; continue; }
        if (!strncmp(op, "DEC", 3) || !strncmp(op, "INC", 3)) if (op[9]) return 0;      /* of a byte: Z */
        for (k = 0; passes[k] && strncmp(op, passes[k], 3); k++) ;
        if (!passes[k]) return 0;
    }
    return 0;
}

static void held_loads(Lines *ls)
{
    static const char *const z_from_a[] = { "LDA", "LDE", "LIN", "ADC", "SBC", NULL };
    static const char *const z_kept[] = { "STA", "SIN", "STX", "PSH", "REC", "SEC", NULL };
    Held h;
    int i, k, z = 0, was;                                       /* z: Z comes from what A holds */
    h.n = 0;
    for (i = 0; i < ls->n; i++) {
        const char *l = ls->a[i], *op, *a;
        char mn[4];
        if (is_label(l)) { h.n = 0; z = 0; continue; }
        if (!is_op(l)) continue;
        op = line_op(l);
        snprintf(mn, sizeof mn, "%.3s", op);
        for (a = op; *a && *a != ' '; a++) ;
        while (*a == ' ') a++;
        was = z;
        for (k = 0; z_from_a[k] && strcmp(mn, z_from_a[k]); k++) ;
        z = z_from_a[k] || (!strcmp(mn, "LDI") && a[0] == 'A');
        for (k = 0; z_kept[k] && strcmp(mn, z_kept[k]); k++) ;
        if (was && (z_kept[k] || (mn[0] == 'B' && strcmp(mn, "BIT")))) z = 1;
        if (!strcmp(mn, "LDA") || (!strcmp(mn, "LDI") && a[0] == 'A')) {
            if (holds(&h, a) && (was || z_dead(ls, i + 1))) { line_kill(ls, i); z = was; continue; }
            if (!holds(&h, a)) { h.n = 0; hold(&h, a); }
        } else if (!strcmp(mn, "STA")) {
            char r = a[0] == '(' ? 0 : a[0];
            if (r && holds(&h, a)) { line_kill(ls, i); continue; }
            if (r) {                                            /* half of a register: the other stays */
                int k, n = 0;
                for (k = 0; k < h.n; k++) {
                    const char *s = h.s[k];
                    if (!strcmp(s, a) || (s[0] == '(' && s[1] == r && s[2] == ')')) continue;
                    if (n != k) strcpy(h.s[n], s);
                    n++;
                }
                h.n = n;
            }
            hold(&h, a);                                        /* what equals A still does */
        } else if (!strcmp(mn, "SIN")) forget(&h, a[0]);
        else if (!strcmp(mn, "INC") || !strcmp(mn, "DEC") || !strcmp(mn, "LDI") || !strcmp(mn, "POP")) {
            if (a[0] == 'A') h.n = 0; else forget(&h, a[0]);
        } else if (!strcmp(mn, "LDX")) forget(&h, 'X');
        else if (!strcmp(mn, "STX")) { if (a[0] == 'X' || a[0] == 'Y' || a[0] == 'U') forget(&h, a[0]); else h.n = 0; }
        else if (!strcmp(mn, "ADI") && a[0] == '(') forget(&h, 0);
        else if (!strcmp(mn, "PSH") || !strcmp(mn, "REC") || !strcmp(mn, "SEC") || !strcmp(mn, "CPA") || !strcmp(mn, "CPI")
                 || (mn[0] == 'B' && strcmp(mn, "BIT"))) { }     /* A stays; a branch not taken too */
        else h.n = 0;
    }
}

/* ---------------------------------------------------------------- the passes */

/* %push and %pop as instructions */
static void expand(Lines *ls)
{
    Buf o = { 0 };
    int i;
    for (i = 0; i < ls->n; i++) {
        const char *l = ls->a[i];
        if (!l[0]) continue;
        if (is(l, "%push")) buf_puts(&o, "        LDA     YH\n        SIN     U\n        LDA     YL\n        SIN     U\n");
        else if (is(l, "%pop")) buf_puts(&o, "        DEC     U\n        LDE     U\n        STA     YL\n        LDA     (U)\n        STA     YH\n");
        else { buf_puts(&o, l); buf_putc(&o, '\n'); }
    }
    lines_free(ls);
    memset(ls, 0, sizeof *ls);
    lines_split(o.s ? o.s : "", ls);
    buf_free(&o);
}

void peephole(Lines *ls)
{
    int changed, i, j;
    do {
        for (changed = 0, i = 0; i < ls->n; i++) {
            j = lines_next_code(ls, i);
            if (j < 0) break;
            if ((is(ls->a[i], "%push") && is(ls->a[j], "%pop")) || inc_dec_pair(ls->a[i], ls->a[j])) {
                line_kill(ls, i); line_kill(ls, j); changed = 1;
            }
        }
    } while (changed);
    expand(ls);
    do {
        for (changed = 0, i = 0; i < ls->n; i++) if (is_op(ls->a[i]) && save_on_s(ls, i)) changed = 1;
    } while (changed);
    held_loads(ls);
}
