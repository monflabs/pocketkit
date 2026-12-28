/* hd61700_peep.c - HD61700 code generation: the peephole passes, on the lines of one word.
 *
 *     LDW $2,$0 / LDW $0,$2           the second does nothing
 *     PHUW $3 / PPUW $0               LDW $0,$2 (nothing when the register is the same)
 *     PHUW $3 / PHUW $1               PHUM $3,4       and PPUW $0 / PPUW $2    PPUM $0,4
 *     ADW $4,$0 / ANCW $4,$4          the test: ADW has set Z
 *     JR Z,l / RTN / l:               RTN NZ
 *     ADW $4,$0 / JR l                ADW $4,$0,JR l
 */
#include "hd61700.h"

/* the parts of an instruction line: its mnemonic and its operands, without comment */
typedef struct { char mn[8], a[96], b[96]; int n, ra, rb; } Ins;

/* the register of the operand "$n", or -1 */
static int reg_of(const char *s)
{
    char *e;
    long v;
    if (s[0] != '$') return -1;
    v = strtol(s + 1, &e, 10);
    return *e || e == s + 1 ? -1 : (int)v;
}

/* the line's instruction; n operands: the first in a, all the others in b; 0 if it is none */
static int parse(const char *l, Ins *x)
{
    const char *s;
    size_t k = 0;
    memset(x, 0, sizeof *x);
    x->ra = x->rb = -1;
    if (!line_is_code(l)) return 0;
    s = line_op(l);
    if (*s == ';' || *s == '%') return 0;
    while (*s && *s != ' ' && k + 1 < sizeof x->mn) x->mn[k++] = *s++;
    while (*s == ' ') s++;
    if (*s && *s != ';') x->n = 1;
    for (k = 0; *s && *s != ',' && *s != ';' && k + 1 < sizeof x->a; ) x->a[k++] = *s++;
    while (k && x->a[k - 1] == ' ') x->a[--k] = 0;
    if (*s == ',') {
        s++;
        x->n = 2;
        for (k = 0; *s && *s != ';' && k + 1 < sizeof x->b; s++) {
            if (*s == ',') x->n++;
            x->b[k++] = *s;
        }
        while (k && x->b[k - 1] == ' ') x->b[--k] = 0;
    }
    x->ra = reg_of(x->a);
    x->rb = reg_of(x->b);
    return 1;
}

static int is(const Ins *x, const char *mn) { return !strcmp(x->mn, mn); }
static int in(const char *mn, const char *const *list)
{
    for (; *list; list++) if (!strcmp(mn, *list)) return 1;
    return 0;
}

static void put(Lines *ls, int i, const char *mn, const char *fmt, int a, int b)
{
    char t[64], u[48];
    snprintf(u, sizeof u, fmt, a, b);
    snprintf(t, sizeof t, "        %-7s %s", mn, u);
    lines_set(ls, i, t);
}

/* "ANCW $r,$r" at y after x: x has set Z from the whole word in $r */
static int test_redundant(const Ins *x, const Ins *y)
{
    static const char *const up[] = { "ADW", "SBW", "ANW", "ORW", "XRW", "BIUW", "ROUW", "DIUW", "BYUW", "INVW", "CMPW", NULL };
    static const char *const down[] = { "BIDW", "RODW", "DIDW", "BYDW", NULL };
    if (!is(y, "ANCW") || y->ra < 0 || y->ra != y->rb || x->ra < 0) return 0;
    return in(x->mn, up) ? x->ra == y->ra : in(x->mn, down) && x->ra == y->ra + 1;
}

/* does an operation take a jump after its operands? (src/asm/hd61700asm.c) */
static int takes_jump(const Ins *x)
{
    static const char *const two[] = {
        "LDW", "ADW", "SBW", "ANW", "ORW", "XRW", "SBCW", "ANCW", "ORCW", "LD", "AD", "SB", "AN", "OR", "XR",
        "ADC", "SBC", "ANC", "STW", "ST", "PRE", "GRE", NULL };
    static const char *const one[] = { "BIUW", "BIDW", "ROUW", "RODW", "DIUW", "DIDW", "BYUW", "BYDW", "INVW", "CMPW", "BIU", "INV", NULL };
    if (x->n == 1) return in(x->mn, one);
    if (x->n != 2 || !in(x->mn, two)) return 0;
    if (strstr(x->b, "IX") || strstr(x->b, "IZ")) return 0;                         /* not with (IX+$n) */
    if (is(x, "PRE") || is(x, "GRE")) return x->rb >= 0;
    if (x->ra < 0) return 0;
    if (x->rb >= 0 || x->b[0] == '(') return 1;
    return x->mn[strlen(x->mn) - 1] != 'W' && strcmp(x->mn, "ST");                  /* a byte's constant */
}

/* the lines i and j, one after the other: 1 if they changed */
static int two_lines(Lines *ls, int i, int j)
{
    Ins x, y;
    if (!parse(ls->a[i], &x) || !parse(ls->a[j], &y)) return 0;
    if (is(&x, "LDW") && is(&y, "LDW") && x.ra >= 0 && x.rb >= 0 && x.ra == y.rb && x.rb == y.ra) { line_kill(ls, j); return 1; }
    if (is(&x, "PHUW") && is(&y, "PPUW")) {
        line_kill(ls, j);
        if (x.ra - 1 == y.ra) line_kill(ls, i); else put(ls, i, "LDW", "$%d,$%d", y.ra, x.ra - 1);
        return 1;
    }
    if (test_redundant(&x, &y)) { line_kill(ls, j); return 1; }
    if (is(&y, "PHUW") || is(&y, "PPUW")) {                 /* moves of registers in a row */
        int push = is(&y, "PHUW"), n = is(&x, push ? "PHUW" : "PPUW") ? 2 : is(&x, push ? "PHUM" : "PPUM") ? atoi(x.b) : 0;
        if (n && n <= 6 && y.ra == (push ? x.ra - n : x.ra + n)) {
            line_kill(ls, j);
            put(ls, i, push ? "PHUM" : "PPUM", "$%d,%d", x.ra, n + 2);
            return 1;
        }
    }
    return 0;
}

/* "JR cc,l" at i, RTN at j, then the label l: a conditional return */
static int jump_over_return(Lines *ls, int i, int j)
{
    static const char *const cc[][2] = { { "Z", "NZ" }, { "NZ", "Z" }, { "C", "NC" }, { "NC", "C" } };
    Ins x, y;
    int k, c;
    char t[32];
    if (!parse(ls->a[i], &x) || !parse(ls->a[j], &y) || !is(&x, "JR") || x.n != 2 || !is(&y, "RTN") || y.n) return 0;
    for (k = j + 1; k < ls->n && (!ls->a[k][0] || ls->a[k][0] == ';' || (line_is_code(ls->a[k]) && *line_op(ls->a[k]) == ';')); k++) { }
    for (; k < ls->n && ls->a[k][0] && !line_is_code(ls->a[k]) && ls->a[k][0] != ';'; k++) {
        size_t n = strlen(x.b);
        if (strncmp(ls->a[k], x.b, n) || ls->a[k][n] != ':') continue;
        for (c = 0; c < 4; c++) {
            if (strcmp(x.a, cc[c][0])) continue;
            snprintf(t, sizeof t, "        RTN     %s", cc[c][1]);
            lines_set(ls, i, t);
            line_kill(ls, j);
            return 1;
        }
    }
    return 0;
}

/* does the operand s name register r, a word's low byte? "$2", "($2)", "$12,JR l" */
static int names(const char *s, int r)
{
    char *e;
    for (; (s = strchr(s, '$')) != NULL; s = e) {
        long v = strtol(s + 1, &e, 10);
        if (v == r || v == r + 1) return 1;
    }
    return 0;
}

/* "LDW $t,K" at i, t T0 or T1, for one operation that only reads the word $t, after which $t is
 * not used: that operation's line, or -1. A label of the word's IR or a call ends what $t is for. */
static int const_use(Lines *ls, int i, int t)
{
    static const char *const read_b[] = { "ADW", "SBW", "SBCW", "ANW", "ORW", "XRW", "ANCW", "ORCW", NULL };
    static const char *const read_a[] = { "SBCW", "STW", NULL };
    int j, use = -1;
    Ins x;
    for (j = i + 1; j < ls->n; j++) {
        const char *l = ls->a[j];
        if (!l[0] || l[0] == ';') continue;
        if (!line_is_code(l)) { if (strstr(l, "__k")) return -1; return use; }
        if (!parse(l, &x)) continue;
        if (is(&x, "JR") && strstr(l, "__k")) return -1;
        if (is(&x, "CAL") || is(&x, "RTN") || is(&x, "JP")) return use;
        if (!names(x.a, t) && !names(x.b, t)) continue;
        if (use >= 0) return x.ra == t && ((is(&x, "LDW") && !names(x.b, t)) || (is(&x, "XRW") && x.rb == t)) ? use : -1;
        if (x.rb == t && x.ra != t && in(x.mn, read_b)) use = j;
        else if (x.ra == t && !names(x.b, t) && in(x.mn, read_a)) use = j;
        else return -1;
    }
    return use;
}

/* The constants that the loops of a word use as an operand: the most used are loaded once, at the
 * word's start, into the saved registers that its cells leave free, from number next (of NSAVED).
 * Returns how many; the loads go to load. */
int keep_constants(H *g, Lines *ls, int next, Buf *load)
{
    int i, j, n = 0, size = g->b.p->opt_size;
    long *w = xcalloc((size_t)ls->n + 1, sizeof(long));         /* each line's weight: 8 times as much a loop deeper */
    Ins x, y;
    for (i = 0; i < ls->n; i++) w[i] = 1;
    for (i = 0; i < ls->n; i++) {
        const char *to;
        size_t k;
        if (strstr(ls->a[i], MARK_CODE)) { free(w); return 0; }
        if (!parse(ls->a[i], &x) || (!is(&x, "JR") && !is(&x, "JP"))) continue;
        to = x.n > 1 ? x.b : x.a;
        k = strlen(to);
        for (j = 0; j < i && (strncmp(ls->a[j], to, k) || ls->a[j][k] != ':'); j++) ;
        for (; j < i; j++) if (w[j] < 100000) w[j] *= 8;        /* a jump back: a loop */
    }
    for (; next < NSAVED; next++) {
        long best = 0;
        int at = -1, r = SAVED0 + 2 * next;
        for (i = 0; i < ls->n; i++) {
            long sum = 0;
            if (!parse(ls->a[i], &x) || !is(&x, "LDW") || (x.ra != T0 && x.ra != T1) || strchr(x.b, '$')) continue;
            for (j = i; j < ls->n; j++)
                if (parse(ls->a[j], &y) && is(&y, "LDW") && (y.ra == T0 || y.ra == T1) && !strcmp(y.b, x.b) && const_use(ls, j, y.ra) >= 0)
                    sum += size ? 1 : w[j];
            if (sum > best) { best = sum; at = i; }
        }
        if (at < 0 || best < (size ? 4 : 8)) break;
        parse(ls->a[at], &x);
        for (j = at; j < ls->n; j++) {
            int u, t;
            if (!parse(ls->a[j], &y) || !is(&y, "LDW") || (y.ra != T0 && y.ra != T1) || strcmp(y.b, x.b)) continue;
            t = y.ra;
            if ((u = const_use(ls, j, t)) < 0) continue;
            parse(ls->a[u], &y);
            {
                Buf o = { 0 };
                if (y.rb == t) buf_printf(&o, "        %-7s %s,$%d", y.mn, y.a, r);
                else buf_printf(&o, "        %-7s $%d,%s", y.mn, r, y.b);
                lines_set(ls, u, o.s);
                buf_free(&o);
            }
            line_kill(ls, j);
        }
        buf_printf(load, "        LDW     $%d,%s\n", r, x.b);
        n++;
    }
    free(w);
    return n;
}

void peephole(Lines *ls)
{
    int i, j, again;
    Ins x, y;
    do {
        for (again = 0, i = 0; i < ls->n; i++) {
            if (!line_is_code(ls->a[i])) continue;
            j = lines_next_code(ls, i);
            if (j >= 0 && line_is_code(ls->a[j]) && (two_lines(ls, i, j) || jump_over_return(ls, i, j))) again = 1;
        }
    } while (again);
    for (i = 0; i < ls->n; i++) {                           /* last: a jump into the operation before it */
        if (!parse(ls->a[i], &x) || !takes_jump(&x)) continue;
        j = lines_next_code(ls, i);
        if (j >= 0 && parse(ls->a[j], &y) && is(&y, "JR") && y.n == 1) {
            Buf o = { 0 };
            buf_printf(&o, "        %-7s %s%s%s,JR %s", x.mn, x.a, x.n > 1 ? "," : "", x.b, y.a);
            lines_set(ls, i, o.s);
            line_kill(ls, j);
            buf_free(&o);
        }
    }
}
