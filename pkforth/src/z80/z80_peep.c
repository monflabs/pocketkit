/* z80_peep.c - the passes over the Z80 assembly of a word: peephole rewrites, loads the
 * registers already hold, djnz and jr where they reach, and the T-states that choose
 * between two versions of a loop. */
#include "z80.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <stdio.h>

/* An upper bound on the size in bytes of one instruction line (4 is the Z80 maximum). */
static int max_size(const char *op)
{
    static const char *r8 = "abcdehl";
    int ix = strstr(op, "ix") != NULL || strstr(op, "iy") != NULL;
    const char *args = op;
    while (*args && *args != ' ') args++;
    while (*args == ' ') args++;
    if (op[0] == '%') return 255;                /* a CODE block (MARK_CODE): any size, so no jr across it */
    if (!strncmp(op, "push", 4) || !strncmp(op, "pop", 3) || !strncmp(op, "ex ", 3)) return ix ? 2 : 1;
    if (!strncmp(op, "inc", 3) || !strncmp(op, "dec", 3)) return strstr(op, "(ix") || strstr(op, "(iy") ? 3 : ix ? 2 : 1;
    if (!strncmp(op, "jr", 2) || !strncmp(op, "djnz", 4)) return 2;
    if (!strncmp(op, "call", 4) || !strncmp(op, "jp", 2)) return strchr(op, '(') ? (ix ? 2 : 1) : 3;
    if (!strncmp(op, "ret", 3) || !strncmp(op, "cpl", 3) || !strncmp(op, "nop", 3)) return 1;
    if (!strncmp(op, "ld ", 3) && !ix && strlen(args) == 4 && args[1] == ',' && args[2] == ' '
        && strchr(r8, args[0]) && strchr(r8, args[3])) return 1;            /* ld r, r' */
    return 4;
}

/* dec b / jp nz, L  ->  djnz L, when L is certainly within the -126 bytes djnz can reach.
   The Z flag is not needed after the loop: its exit label is also reached by LEAVE and ?DO. */
void use_djnz(Lines *ls)
{
    int i, j, k;
    for (i = 0; i < ls->n; i++) {
        const char *jp, *target;
        int bytes = 0;
        size_t n;
        if (!line_is_code(ls->a[i]) || strcmp(line_op(ls->a[i]), "dec     b")) continue;
        j = lines_next_code(ls, i);
        while (j >= 0 && line_is_code(ls->a[j]) && line_op(ls->a[j])[0] == ';') j = lines_next_code(ls, j);
        if (j < 0 || ls->a[j][0] != ' ') continue;
        jp = line_op(ls->a[j]);
        if (strncmp(jp, "jp      nz, ", 12)) continue;
        target = jp + 12;
        n = strcspn(target, " ;");
        for (k = i - 1; k >= 0 && bytes <= 126; k--) {
            const char *l = ls->a[k];
            if (!l[0]) continue;
            if (line_is_code(l)) { if (line_op(l)[0] != ';') bytes += max_size(line_op(l)); continue; }
            if (!strncmp(l, target, n) && l[n] == ':') break;
        }
        if (k < 0 || bytes > 126) continue;
        {
            char *nl = xmalloc(n + 20);
            snprintf(nl, n + 20, "        djnz    %.*s", (int)n, target);
            free(ls->a[i]);
            ls->a[i] = nl;
            line_kill(ls, j);
        }
    }
}

/* --size: jp L / jp cc, L -> jr when L is a label of this word certainly within reach.
   jr exists only for nz, z, nc and c. Sizes are upper bounds, and converting a jp only
   shrinks the code, so a jump found in reach stays in reach. */
void use_jr(Lines *ls)
{
    int i, k;
    for (i = 0; i < ls->n; i++) {
        const char *op, *target, *cc = "";
        char ccbuf[4] = "";
        int bytes, found = 0;
        size_t n;
        if (!line_is_code(ls->a[i])) continue;
        op = line_op(ls->a[i]);
        if (strncmp(op, "jp      ", 8) || strchr(op, '(')) continue;
        target = op + 8;
        if (strchr(target, ',')) {
            n = strcspn(target, ",");
            if (n > 2) continue;
            memcpy(ccbuf, target, n); ccbuf[n] = 0;
            if (strcmp(ccbuf, "nz") && strcmp(ccbuf, "z") && strcmp(ccbuf, "nc") && strcmp(ccbuf, "c")) continue;
            cc = ccbuf;
            target += n + 1;
            while (*target == ' ') target++;
        }
        n = strcspn(target, " ;");
        /* backward: from L to the jump, plus the 2 bytes of the jr itself */
        for (k = i - 1, bytes = 2; k >= 0 && bytes <= 128; k--) {
            const char *l = ls->a[k];
            if (!l[0]) continue;
            if (line_is_code(l)) { if (line_op(l)[0] != ';') bytes += max_size(line_op(l)); continue; }
            if (!strncmp(l, target, n) && l[n] == ':') { found = bytes <= 128; break; }
        }
        /* forward: the code between the jump and L */
        if (!found)
            for (k = i + 1, bytes = 0; k < ls->n && bytes <= 127; k++) {
                const char *l = ls->a[k];
                if (!l[0]) continue;
                if (line_is_code(l)) { if (line_op(l)[0] != ';') bytes += max_size(line_op(l)); continue; }
                if (!strncmp(l, target, n) && l[n] == ':') { found = bytes <= 127; break; }
            }
        if (found) {
            char *nl = xmalloc(n + 32);
            if (*cc) snprintf(nl, n + 32, "        jr      %s, %.*s", cc, (int)n, target);
            else snprintf(nl, n + 32, "        jr      %.*s", (int)n, target);
            free(ls->a[i]);
            ls->a[i] = nl;
        }
    }
}

static int label_char(int c) { return isalnum((unsigned char)c) || c == '_'; }

/* How many lines name the label of n characters at s, other than its own line. */
static int label_refs(Lines *ls, const char *s, size_t n)
{
    int i, refs = 0;
    for (i = 0; i < ls->n; i++) {
        const char *p = ls->a[i];
        if (!strncmp(p, s, n) && p[n] == ':') continue;
        for (; *p && *p != ';'; p++)
            if (!strncmp(p, s, n) && !label_char(p[n]) && (p == ls->a[i] || !label_char(p[-1]))) { refs++; break; }
    }
    return refs;
}

/* The end of a loop that is entered at its test:
 *     jp T / L: BODY / T: TEST / push rr / jp cc, L / X: pop rr
 * The push goes to the start of the body, and the exit has no push nor pop. L must have no other
 * jump to it, and X none. */
void push_in_body(Lines *ls)
{
    int i, j, k, p, q;
    for (i = 0; i < ls->n; i++) {
        const char *a = ls->a[i], *lab;
        char *push;
        size_t n;
        if (!line_is_code(a) || strncmp(line_op(a), "push    ", 8)) continue;
        j = lines_next_code(ls, i);
        if (j < 0 || !line_is_code(ls->a[j]) || strncmp(line_op(ls->a[j]), "jp      ", 8)) continue;
        if (!(lab = strchr(ls->a[j], ','))) continue;
        for (lab++; *lab == ' '; lab++) ;
        n = strlen(lab);
        for (k = lines_next_code(ls, j); k >= 0 && !line_is_code(ls->a[k]); k = lines_next_code(ls, k)) {
            const char *e = strchr(ls->a[k], ':');
            if (!e || label_refs(ls, ls->a[k], (size_t)(e - ls->a[k]))) { k = -1; break; }
        }
        if (k < 0 || strncmp(line_op(ls->a[k]), "pop     ", 8) || strcmp(line_op(ls->a[k]) + 8, line_op(a) + 8)) continue;
        for (p = i - 1; p >= 0 && (strncmp(ls->a[p], lab, n) || ls->a[p][n] != ':'); p--) ;
        if (p <= 0 || label_refs(ls, lab, n) != 1) continue;
        for (q = p - 1; q >= 0 && lines_next_code(ls, q) != p; q--) ;
        while (q >= 0 && (!ls->a[q][0] || ls->a[q][0] == ';')) q--;
        if (q < 0 || !line_is_code(ls->a[q]) || strncmp(line_op(ls->a[q]), "jp      ", 8) || strchr(ls->a[q], ',')) continue;
        line_kill(ls, k);
        push = ls->a[i];
        memmove(ls->a + p + 2, ls->a + p + 1, (size_t)(i - p - 1) * sizeof *ls->a);
        ls->a[p + 1] = push;
    }
}

/* Sequences that become shorter ones; "$1" and "$2" stand for any operand. The new lines are never
 * more than the old. A pattern ends where its registers hold the same values as before it. */
static const struct { const char *from[12], *to[8]; } shuffles[] = {
    { { "push    hl", "ld      hl, $1", "ex      de, hl", "pop     hl" }, { "ld      de, $1" } },
    { { "push    hl", "ld      hl, $1", "ld      de, $2", "pop     bc" },
      { "ld      b, h", "ld      c, l", "ld      hl, $1", "ld      de, $2" } },
    { { "push    hl", "ld      h, b", "ld      l, c", "pop     de" }, { "ex      de, hl", "ld      h, b", "ld      l, c" } },
    { { "ex      de, hl", "ld      h, b", "ld      l, c", "ex      de, hl" }, { "ld      d, b", "ld      e, c" } },
    /* END addr - , then addr in DE and the difference in BC (for TYPE) */
    { { "ld      d, h", "ld      e, l", "ld      b, h", "ld      c, l", "ld      hl, $1", "or      a", "sbc     hl, de",
        "ld      d, b", "ld      e, c", "ld      b, h", "ld      c, l" },
      { "ld      d, h", "ld      e, l", "ld      hl, $1", "or      a", "sbc     hl, de", "ld      b, h", "ld      c, l" } },
};

/* the code from line i is the pattern p: the lines in at[] and the operands in arg[] */
static int shuffle_at(Lines *ls, int i, const char *const *p, int *at, char arg[2][100])
{
    int k;
    for (k = 0; p[k]; k++) {
        const char *op, *v = strchr(p[k], '$');
        if (i < 0 || !line_is_code(ls->a[i])) return 0;
        op = line_op(ls->a[i]);
        if (!v) { if (strcmp(op, p[k])) return 0; }
        else {
            size_t n = (size_t)(v - p[k]);
            if (strncmp(op, p[k], n) || strlen(op + n) >= 100) return 0;
            memcpy(arg[v[1] - '1'], op + n, strlen(op + n) + 1);
        }
        at[k] = i;
        i = lines_next_code(ls, i);
    }
    return k;
}

static int use_shuffles(Lines *ls, int i)
{
    size_t s;
    for (s = 0; s < sizeof shuffles / sizeof *shuffles; s++) {
        int at[12], k, n;
        char arg[2][100];
        if (!(n = shuffle_at(ls, i, shuffles[s].from, at, arg))) continue;
        for (k = 0; k < n; k++) {
            const char *to = k < 8 ? shuffles[s].to[k] : NULL, *v;
            char line[140];
            if (!to) { for (; k < n; k++) line_kill(ls, at[k]); break; }
            v = strchr(to, '$');
            if (v) snprintf(line, sizeof line, "        %.*s%s", (int)(v - to), to, arg[v[1] - '1']);
            else snprintf(line, sizeof line, "        %s", to);
            lines_set(ls, at[k], line);
        }
        return 1;
    }
    return 0;
}

void peephole_asm(Lines *ls)
{
    int changed = 1, i, pass = 0;
    while (changed && pass++ < 20) {
        changed = 0;
        for (i = 0; i < ls->n; i++) {
            const char *a, *b;
            int j;
            if (!line_is_code(ls->a[i])) continue;
            if (use_shuffles(ls, i)) changed = 1;
            j = lines_next_code(ls, i);
            if (j < 0) break;
            a = line_op(ls->a[i]);
            b = ls->a[j];
            /* jp L / L: */
            if (!strncmp(a, "jp      ", 8) && !strchr(a + 8, ',') && b[0] != ' ') {
                size_t n = strlen(a + 8);
                if (!strncmp(b, a + 8, n) && b[n] == ':') { line_kill(ls, i); changed = 1; continue; }
            }
            if (!line_is_code(b)) continue;
            b = line_op(b);
            /* jp cc, L / ret / L:  ->  ret !cc */
            if (!strncmp(a, "jp      ", 8) && strchr(a + 8, ',') && !strcmp(b, "ret")) {
                int k = lines_next_code(ls, j);
                const char *cc = a + 8, *lab = strchr(a + 8, ',') + 2;
                size_t cn = (size_t)(strchr(a + 8, ',') - cc), ln = strlen(lab);
                if (k >= 0 && ls->a[k][0] != ' ' && !strncmp(ls->a[k], lab, ln) && ls->a[k][ln] == ':' && cn <= 2) {
                    static const char *pairs[][2] = { {"z","nz"}, {"nz","z"}, {"c","nc"}, {"nc","c"},
                                                      {"p","m"}, {"m","p"}, {"pe","po"}, {"po","pe"} };
                    int q;
                    for (q = 0; q < 8; q++)
                        if (strlen(pairs[q][0]) == cn && !strncmp(cc, pairs[q][0], cn)) {
                            char t[40];
                            snprintf(t, sizeof t, "        ret     %s", pairs[q][1]);
                            lines_set(ls, i, t);
                            line_kill(ls, j);
                            changed = 1;
                            break;
                        }
                    if (changed) continue;
                }
            }
            if (!strncmp(a, "push    ", 8) && !strncmp(b, "pop     ", 8)) {
                const char *x = a + 8, *y = b + 8;
                if (!strcmp(x, y)) { line_kill(ls, i); line_kill(ls, j); changed = 1; continue; }
                if (strlen(x) == 2 && strlen(y) == 2 && strcmp(x, "ix") && strcmp(y, "ix") && strcmp(x, "af") && strcmp(y, "af")) {
                    char t1[32], t2[32];
                    snprintf(t1, sizeof t1, "        ld      %c, %c", y[0], x[0]);
                    snprintf(t2, sizeof t2, "        ld      %c, %c", y[1], x[1]);
                    lines_set(ls, i, t1);
                    lines_set(ls, j, t2);
                    changed = 1;
                    continue;
                }
            }
            if (!strncmp(a, "ld      (", 9) && !strncmp(b, "ld      ", 8)) {
                /* ld (X), rr / ld rr, (X) -> drop the reload */
                const char *comma = strrchr(a, ',');
                if (comma && comma[1] == ' ') {
                    char want[160];
                    size_t xl = (size_t)(comma - (a + 8));
                    if (xl < 100 && strlen(comma + 2) == 2) {
                        snprintf(want, sizeof want, "ld      %s, %.*s", comma + 2, (int)xl, a + 8);
                        if (!strcmp(b, want)) { line_kill(ls, j); changed = 1; continue; }
                    }
                }
            }
            if (!strncmp(a, "ld      ", 8) && !strncmp(b, "ld      ", 8) && strlen(a) == 12 && strlen(b) == 12) {
                /* ld p1,q1 / ld p2,q2 / ld q1,p1 / ld q2,p2: the last two change nothing */
                int k2 = lines_next_code(ls, j), k3 = k2 >= 0 ? lines_next_code(ls, k2) : -1;
                if (k3 >= 0 && line_is_code(ls->a[k2]) && line_is_code(ls->a[k3])) {
                    const char *c2 = line_op(ls->a[k2]), *c3 = line_op(ls->a[k3]);
                    char p1 = a[8], q1 = a[11], p2 = b[8], q2 = b[11];
                    if (strlen(c2) == 12 && strlen(c3) == 12 && !strncmp(c2, "ld      ", 8) && !strncmp(c3, "ld      ", 8)
                        && a[9] == ',' && b[9] == ',' && p1 != q2 && p2 != q1 && p1 != p2
                        && c2[8] == q1 && c2[11] == p1 && c3[8] == q2 && c3[11] == p2
                        && strchr("bcdehla", p1) && strchr("bcdehla", q1) && strchr("bcdehla", p2) && strchr("bcdehla", q2)) {
                        line_kill(ls, k2); line_kill(ls, k3); changed = 1; continue;
                    }
                }
            }
            if (!strcmp(a, "ex      de, hl") && !strcmp(b, "ex      de, hl")) {
                line_kill(ls, i); line_kill(ls, j); changed = 1; continue;
            }
        }
    }
}

/* ---------------------------------------------------------------- redundant loads
 * A forward dataflow over the final lines of one word: what HL, DE and BC are known to hold,
 * a constant (ld rr, n) or the value of a memory cell (ld rr, (X) or ld (X), rr). Then
 *     ld rr, (X)  when rr already holds (X)            -> removed
 *     ld rr, (X)  when another pair holds (X)          -> ld r, q / ld r', q' (8 T-states, 2 bytes)
 *     ld rr, n    when rr already holds n              -> removed
 * Facts go through labels when every jump to the label agrees. A memory fact is kept only
 * for X a plain label of a cell of 2 bytes or more (a VARIABLE, VALUE or CREATE area, or a
 * static cell of the word): two of them never overlap. Every call, every store through a
 * pointer or to another address, and every instruction not known here forgets them. */

enum { RL_BC, RL_DE, RL_HL, RL_N };
typedef struct { char k[48], m[48]; } RFact;              /* the constant, the memory cell ("" unknown) */
typedef struct { int top; RFact r[RL_N]; } RState;

static Gen *rl_g;

static int rl_pair(const char *s)
{
    if (!strcmp(s, "bc")) return RL_BC;
    if (!strcmp(s, "de")) return RL_DE;
    if (!strcmp(s, "hl")) return RL_HL;
    return -1;
}

static int rl_reg8(const char *s)       /* the pair that an 8-bit register is half of */
{
    if (strlen(s) != 1) return -1;
    switch (s[0]) {
    case 'b': case 'c': return RL_BC;
    case 'd': case 'e': return RL_DE;
    case 'h': case 'l': return RL_HL;
    default: return -1;
    }
}

static int rl_ident(const char *s)
{
    if (!(isalpha((unsigned char)*s) || *s == '_')) return 0;
    for (; *s; s++) if (!(isalnum((unsigned char)*s) || *s == '_')) return 0;
    return 1;
}

/* Is X the plain label of a cell of 2 bytes or more that nothing else overlaps? */
static int rl_cell(const char *x)
{
    Gen *g = rl_g;
    size_t n = strlen(g->wl);
    int i, found = 0;
    if (!rl_ident(x)) return 0;
    if (!strncmp(x, g->wl, n) && x[n] == '_' && x[n + 1] == '_') {   /* static cells: defw */
        const char *s = x + n + 2;
        if (!strcmp(s, "ret")) return 1;
        if ((*s == 'i' || *s == 'l' || *s == 'r') && s[1]) {
            for (s++; *s; s++) if (!isdigit((unsigned char)*s)) return 0;
            return 1;
        }
        return 0;
    }
    for (i = 0; i < g->an->areas.n; i++) {
        DataArea *d = &g->an->areas.a[i];
        if (!d->owner || d->owner->kind == W_DEFER || !d->owner->label || strcmp(d->owner->label, x)) continue;
        if (found || !d->reachable || d->end - d->start < 2) return 0;
        found = 1;
    }
    return found;
}

static void rl_forget_mem(RState *s)
{
    int r;
    for (r = 0; r < RL_N; r++) s->r[r].m[0] = 0;
}

static void rl_forget_cell(RState *s, const char *x)
{
    int r;
    for (r = 0; r < RL_N; r++) if (!strcmp(s->r[r].m, x)) s->r[r].m[0] = 0;
}

static void rl_kill(RState *s, int r) { s->r[r].k[0] = s->r[r].m[0] = 0; }

/* r now holds: the constant t (kind 'k', nothing else known) or the cell t (kind 'm'; with
 * keep, the constant it held stays known: ld (X), rr) */
static void rl_set(RState *s, int r, char kind, const char *t, int keep)
{
    char *d = kind == 'k' ? s->r[r].k : s->r[r].m;
    if (!keep) rl_kill(s, r);
    if (strlen(t) >= sizeof s->r[r].k) { d[0] = 0; return; }
    strcpy(d, t);
}

static void rl_clear(RState *s) { memset(s, 0, sizeof *s); }

static void rl_meet(RState *a, const RState *b)       /* a = a ∩ b */
{
    int r;
    if (b->top) return;
    if (a->top) { *a = *b; return; }
    for (r = 0; r < RL_N; r++) {
        if (strcmp(a->r[r].k, b->r[r].k)) a->r[r].k[0] = 0;
        if (strcmp(a->r[r].m, b->r[r].m)) a->r[r].m[0] = 0;
    }
}

static int rl_same(const RState *a, const RState *b)
{
    int r;
    if (a->top != b->top) return 0;
    if (a->top) return 1;
    for (r = 0; r < RL_N; r++)
        if (strcmp(a->r[r].k, b->r[r].k) || strcmp(a->r[r].m, b->r[r].m)) return 0;
    return 1;
}

/* the size of an operand of rl_parse */
#define RL_OP 100

/* the length of a line without its comment */
static size_t code_len(const char *l)
{
    size_t i;
    int q = 0;
    for (i = 0; l[i]; i++) {
        if (l[i] == '\'') q = !q;
        if (l[i] == ';' && !q) break;
    }
    return i;
}

/* Split a code line into mnemonic and up to two operands, without its comment: m[16],
 * a1[RL_OP], a2[RL_OP]; 0 for a line too long to follow, which the caller then leaves alone. */
static int rl_parse(const char *line, char *m, char *a1, char *a2)
{
    char t[200];
    const char *p = line_op(line);
    size_t i, n = 0;
    int q = 0;
    char *c;
    for (i = 0; p[i]; i++) {
        if (p[i] == '\'') q = !q;
        if (p[i] == ';' && !q) break;
        if (n == sizeof t - 1) return 0;                    /* too long to follow: left alone */
        t[n++] = p[i];
    }
    while (n && t[n - 1] == ' ') n--;
    t[n] = 0;
    *m = *a1 = *a2 = 0;
    if (!t[0]) return 0;
    c = t;
    i = strcspn(c, " ");
    if (i > 15) return 0;
    memcpy(m, c, i); m[i] = 0;
    c += i;
    while (*c == ' ') c++;
    if (*c) {
        char *comma = NULL, *s;
        q = 0;
        for (s = c; *s; s++) { if (*s == '\'') q = !q; if (*s == ',' && !q) { comma = s; break; } }
        if (comma) {
            *comma = 0;
            if (strlen(comma + 1) >= RL_OP) { *m = 0; return 0; }
            strcpy(a2, comma + 1 + (comma[1] == ' '));
        }
        if (strlen(c) >= RL_OP) { *m = *a2 = 0; return 0; }
        strcpy(a1, c);
        n = strlen(a1);
        while (n && a1[n - 1] == ' ') a1[--n] = 0;
    }
    return 1;
}

static int rl_in(const char *m, const char *const *list)
{
    for (; *list; list++) if (!strcmp(m, *list)) return 1;
    return 0;
}

/* The effect of one instruction on the state. Returns 0: falls through, 1: a jump that may
 * fall through (cc), 2: never falls through. *target: the label it may jump to, or "". */
static int rl_step(RState *s, const char *line, char *target)
{
    static const char *const nothing[] = { "cp", "bit", "out", "rla", "rra", "rlca", "rrca", "cpl", "neg", "daa",
                                           "scf", "ccf", "nop", "di", "ei", "push", NULL };
    static const char *const acc[] = { "sub", "and", "or", "xor", NULL };
    static const char *const shifts[] = { "rl", "rr", "rlc", "rrc", "sla", "sra", "srl", "sll", "set", "res", NULL };
    char m[16], a1[RL_OP], a2[RL_OP];
    int r;
    *target = 0;
    if (s->top) return 0;
    if (!rl_parse(line, m, a1, a2)) return 0;
    if (!strcmp(m, "ld")) {
        if (a1[0] == '(') {                                     /* a store */
            char x[100];
            size_t n = strlen(a1);
            if (n < 3 || a1[n - 1] != ')') { rl_clear(s); return 0; }
            memcpy(x, a1 + 1, n - 2); x[n - 2] = 0;
            if (!rl_cell(x)) { rl_forget_mem(s); return 0; }
            rl_forget_cell(s, x);
            if ((r = rl_pair(a2)) >= 0) rl_set(s, r, 'm', x, 1);
            return 0;
        }
        if ((r = rl_pair(a1)) >= 0) {
            size_t n = strlen(a2);
            if (a2[0] == '(') {
                char x[100];
                if (n < 3 || a2[n - 1] != ')') { rl_kill(s, r); return 0; }
                memcpy(x, a2 + 1, n - 2); x[n - 2] = 0;
                if (rl_cell(x)) rl_set(s, r, 'm', x, 0); else rl_kill(s, r);
            } else if (rl_pair(a2) >= 0 || !strcmp(a2, "sp") || a2[0] == 'i') rl_kill(s, r);
            else rl_set(s, r, 'k', a2, 0);
            return 0;
        }
        if ((r = rl_reg8(a1)) >= 0) { rl_kill(s, r); return 0; }
        if (!strcmp(a1, "a") || !strcmp(a1, "sp") || !strcmp(a1, "ix") || !strcmp(a1, "iy") || !strcmp(a1, "i")
            || !strcmp(a1, "r") || !strncmp(a1, "ix", 2) || !strncmp(a1, "iy", 2)) return 0;
        rl_clear(s);
        return 0;
    }
    if (rl_in(m, nothing)) return 0;
    if (rl_in(m, acc)) return 0;                                /* A and the flags only */
    if (!strcmp(m, "pop")) {
        if ((r = rl_pair(a1)) >= 0) rl_kill(s, r);
        else if (strcmp(a1, "af") && strcmp(a1, "ix") && strcmp(a1, "iy")) rl_clear(s);
        return 0;
    }
    if (!strcmp(m, "ex")) {
        if (!strcmp(a1, "de") && !strcmp(a2, "hl")) { RFact t = s->r[RL_DE]; s->r[RL_DE] = s->r[RL_HL]; s->r[RL_HL] = t; }
        else if (!strcmp(a1, "(sp)") && !strcmp(a2, "hl")) rl_kill(s, RL_HL);
        else if (!strcmp(a1, "af")) ;
        else if (!strcmp(a1, "(sp)") && (!strcmp(a2, "ix") || !strcmp(a2, "iy"))) ;
        else rl_clear(s);
        return 0;
    }
    if (!strcmp(m, "exx")) { rl_kill(s, RL_BC); rl_kill(s, RL_DE); rl_kill(s, RL_HL); return 0; }
    if (!strcmp(m, "inc") || !strcmp(m, "dec") || rl_in(m, shifts)) {
        const char *x = rl_in(m, shifts) && a2[0] ? a2 : a1;
        if (x[0] == '(') rl_forget_mem(s);
        else if ((r = rl_pair(x)) >= 0 || (r = rl_reg8(x)) >= 0) rl_kill(s, r);
        else if (strcmp(x, "a") && strcmp(x, "sp") && strncmp(x, "ix", 2) && strncmp(x, "iy", 2)) rl_clear(s);
        return 0;
    }
    if (!strcmp(m, "add") || !strcmp(m, "adc") || !strcmp(m, "sbc")) {
        if (a2[0] && (r = rl_pair(a1)) >= 0) rl_kill(s, r);
        return 0;                                               /* else A, IX, IY */
    }
    if (!strcmp(m, "in")) {
        if ((r = rl_reg8(a1)) >= 0) rl_kill(s, r);
        return 0;
    }
    if (!strcmp(m, "ldi") || !strcmp(m, "ldir") || !strcmp(m, "ldd") || !strcmp(m, "lddr")
        || !strcmp(m, "ini") || !strcmp(m, "inir") || !strcmp(m, "ind") || !strcmp(m, "indr")) {
        rl_clear(s);
        return 0;
    }
    if (!strcmp(m, "cpi") || !strcmp(m, "cpir") || !strcmp(m, "cpd") || !strcmp(m, "cpdr")
        || !strcmp(m, "outi") || !strcmp(m, "otir") || !strcmp(m, "outd") || !strcmp(m, "otdr")) {
        rl_kill(s, RL_BC); rl_kill(s, RL_HL);
        return 0;
    }
    if (!strcmp(m, "djnz")) { rl_kill(s, RL_BC); strcpy(target, a1); return 1; }
    if (!strcmp(m, "jp") || !strcmp(m, "jr")) {
        if (a1[0] == '(') return 2;
        if (a2[0]) { strcpy(target, a2); return 1; }
        strcpy(target, a1);
        return 2;
    }
    if (!strcmp(m, "ret")) return a1[0] ? 1 : 2;
    if (!strcmp(m, "reti") || !strcmp(m, "retn") || !strcmp(m, "halt")) return 2;
    rl_clear(s);                                                /* call, rst, anything else */
    return 0;
}

static int rl_label(const char *l, char *name)           /* "name:" line -> 1 */
{
    size_t n;
    if (!l[0] || l[0] == ' ' || l[0] == ';') return 0;
    n = strcspn(l, ":");
    if (!l[n] || n >= RL_OP) return 0;
    memcpy(name, l, n); name[n] = 0;
    return 1;
}

void redundant_loads(Gen *g, Lines *ls)
{
    VEC(char *) labs = { 0 };
    RState *in;                 /* per label: the state at the label */
    char *open;                 /* per label: reached only by the jumps of this word */
    RState s;
    int i, k, pass, changed;
    size_t wn = strlen(g->wl);
    char name[RL_OP], target[RL_OP];
    rl_g = g;
    /* a line too long to follow (a label of RL_OP characters): the word is left as it is */
    for (i = 0; i < ls->n; i++)
        if (code_len(ls->a[i]) >= RL_OP) return;
    for (i = 0; i < ls->n; i++)
        if (rl_label(ls->a[i], name)) VEC_PUSH(labs, xstrdup(name));
    if (!labs.n) return;
    in = xcalloc((size_t)labs.n, sizeof *in);
    open = xcalloc((size_t)labs.n, 1);
    /* a label can carry facts only when it is local to the word and only jumps use it */
    for (k = 0; k < labs.n; k++) {
        open[k] = !strncmp(labs.a[k], g->wl, wn) && labs.a[k][wn] == '_' && labs.a[k][wn + 1] == '_';
        in[k].top = 1;
    }
    for (i = 0; i < ls->n; i++) {
        char m[16], a1[RL_OP], a2[RL_OP];
        const char *l = ls->a[i];
        if (!line_is_code(l) || line_op(l)[0] == ';' || !rl_parse(l, m, a1, a2)) continue;
        for (k = 0; k < labs.n; k++) {
            if (!open[k]) continue;
            if ((!strcmp(m, "jp") || !strcmp(m, "jr") || !strcmp(m, "djnz"))
                && (!strcmp(a2[0] ? a2 : a1, labs.a[k]))) continue;
            if (strstr(a1, labs.a[k]) || strstr(a2, labs.a[k])) {
                const char *p = strstr(a1, labs.a[k]) ? strstr(a1, labs.a[k]) : strstr(a2, labs.a[k]);
                size_t n = strlen(labs.a[k]);
                if (!(isalnum((unsigned char)p[n]) || p[n] == '_')) open[k] = 0;
            }
        }
    }
    for (k = 0; k < labs.n; k++) if (!open[k]) { in[k].top = 0; rl_clear(&in[k]); }
    /* iterate to a fixed point: in[L] = meet of the fall-through and the jumps to L */
    for (pass = 0, changed = 1; changed && pass < 50; pass++) {
        RState *acc = xcalloc((size_t)labs.n, sizeof *acc);
        int lab_i = 0, live = 0;
        changed = 0;
        for (k = 0; k < labs.n; k++) acc[k].top = 1;
        rl_clear(&s);
        for (i = 0; i < ls->n; i++) {
            const char *l = ls->a[i];
            if (rl_label(l, name)) {
                k = lab_i++;
                if (open[k]) { if (live) rl_meet(&acc[k], &s); s = in[k]; }
                else rl_clear(&s);
                live = 1;
                continue;
            }
            if (!line_is_code(l) || line_op(l)[0] == ';' || !l[0]) continue;
            if (!live) { rl_clear(&s); live = 1; }      /* dead code after a jump: nothing known */
            {
                int f = rl_step(&s, l, target);
                if (target[0])
                    for (k = 0; k < labs.n; k++)
                        if (open[k] && !strcmp(labs.a[k], target)) rl_meet(&acc[k], &s);
                if (f == 2) live = 0;
            }
        }
        for (k = 0; k < labs.n; k++)
            if (open[k] && !rl_same(&acc[k], &in[k])) { in[k] = acc[k]; changed = 1; }
        free(acc);
    }
    /* rewrite, with the states of the fixed point (an unreached label knows nothing) */
    {
        int lab_i = 0;
        rl_clear(&s);
        for (i = 0; i < ls->n; i++) {
            const char *l = ls->a[i];
            char m[16], a1[RL_OP], a2[RL_OP];
            if (rl_label(l, name)) {
                k = lab_i++;
                s = in[k];
                if (s.top || changed) rl_clear(&s);
                continue;
            }
            if (!line_is_code(l) || line_op(l)[0] == ';' || !l[0]) continue;
            if (!strncmp(line_op(l), "ld", 2) && rl_parse(l, m, a1, a2) && !strcmp(m, "ld")) {
                int r = rl_pair(a1), q;
                size_t n = strlen(a2);
                if (r >= 0 && a2[0] == '(' && n >= 3 && a2[n - 1] == ')') {
                    char x[100];
                    memcpy(x, a2 + 1, n - 2); x[n - 2] = 0;
                    if (rl_cell(x)) {
                        if (!strcmp(s.r[r].m, x)) { line_kill(ls, i); continue; }
                        for (q = 0; q < RL_N; q++)
                            if (q != r && !strcmp(s.r[q].m, x)) {
                                static const char *hi = "bdh", *lo = "cel";
                                char t[64];
                                snprintf(t, sizeof t, "        ld      %c, %c\n        ld      %c, %c", hi[r], hi[q], lo[r], lo[q]);
                                lines_set(ls, i, t);
                                break;
                            }
                        if (q < RL_N) { s.r[r] = s.r[q]; continue; }
                    }
                } else if (r >= 0 && a2[0] != '(' && rl_pair(a2) < 0 && s.r[r].k[0] && !strcmp(s.r[r].k, a2)) {
                    line_kill(ls, i);
                    continue;
                }
            }
            if (rl_step(&s, ls->a[i], target) == 2) rl_clear(&s);
        }
    }
    for (k = 0; k < labs.n; k++) free(labs.a[k]);
    free(labs.a);
    free(in);
    free(open);
}
/* T-states of one instruction, roughly (taken jumps; a call counts only its own 17). Used to
 * compare two versions of a loop body, so only the difference between them matters. */
int tstates(const char *l)
{
    char m[8] = "";
    static Buf ab;                                          /* the operands, whole */
    const char *a;
    size_t n;
    while (*l == ' ' || *l == '\t') l++;
    if (!*l || *l == ';' || strchr(l, ':')) return 0;      /* empty, comment, label */
    for (n = 0; l[n] && !isspace((unsigned char)l[n]) && l[n] != ';'; n++) ;
    if (n < sizeof m) { memcpy(m, l, n); m[n] = 0; }       /* longer: no mnemonic of ours */
    for (l += n; *l == ' ' || *l == '\t'; l++) ;
    ab.n = 0;
    buf_putc(&ab, 0);
    ab.n = 0;
    for (; *l && *l != ';' && *l != '\n'; l++) buf_putc(&ab, *l);
    a = ab.s;
    if (!strcmp(m, "push")) return strstr(a, "ix") ? 15 : 11;
    if (!strcmp(m, "pop")) return strstr(a, "ix") ? 14 : 10;
    if (!strcmp(m, "ex")) return strstr(a, "(sp)") ? 19 : 4;
    if (!strcmp(m, "exx")) return 4;
    if (!strcmp(m, "call")) return 17;
    if (!strcmp(m, "ret")) return 10;
    if (!strcmp(m, "jp")) return strstr(a, "(") ? 4 : 10;
    if (!strcmp(m, "jr")) return 12;
    if (!strcmp(m, "djnz")) return 13;
    if (!strcmp(m, "inc") || !strcmp(m, "dec")) {
        if (strstr(a, "(hl)")) return 11;
        if (strstr(a, "(ix")) return 23;
        return strlen(a) == 2 ? 6 : 4;                      /* a pair, or one register */
    }
    if (!strcmp(m, "add") || !strcmp(m, "adc") || !strcmp(m, "sbc")) {
        if (!strncmp(a, "hl", 2) || !strncmp(a, "ix", 2)) return !strcmp(m, "add") ? 11 : 15;
    }
    if (!strcmp(m, "add") || !strcmp(m, "adc") || !strcmp(m, "sub") || !strcmp(m, "sbc") || !strcmp(m, "and")
        || !strcmp(m, "or") || !strcmp(m, "xor") || !strcmp(m, "cp")) {
        const char *o = strrchr(a, ',') ? strrchr(a, ',') + 1 : a;
        while (*o == ' ') o++;
        if (strstr(o, "(ix")) return 19;
        if (*o == '(' && !strncmp(o, "(hl)", 4)) return 7;
        return strlen(o) == 1 ? 4 : 7;                     /* a register, or a number */
    }
    if (!strcmp(m, "ld")) {
        char *c = strchr(a, ',');
        const char *dst = a, *src = c ? c + 1 : "";
        int dl = c ? (int)(c - a) : 0;
        while (*src == ' ') src++;
        if (strstr(a, "(ix")) return 19;
        if (dl == 2 && strcmp(src, "a") && *src != '(' && strlen(src) > 2) return 10;     /* rr, nn */
        if (dl == 2 && *src == '(') return strncmp(dst, "hl", 2) ? 20 : 16;               /* rr, (nn) */
        if (*dst == '(' && strncmp(dst, "(hl)", 4) && strncmp(dst, "(de)", 4) && strncmp(dst, "(bc)", 4))
            return strlen(src) == 2 ? (strcmp(src, "hl") ? 20 : 16) : 13;                /* (nn), rr / a */
        if (*src == '(' && strncmp(src, "(hl)", 4) && strncmp(src, "(de)", 4) && strncmp(src, "(bc)", 4))
            return 13;                                                                   /* a, (nn) */
        if (*src == '(' || *dst == '(') return 7;
        if (dl == 2 && strlen(src) == 2) return 6;                                       /* sp, hl */
        return strlen(src) == 1 ? 4 : 7;
    }
    if (!strcmp(m, "bit") || !strcmp(m, "set") || !strcmp(m, "res") || !strcmp(m, "rl") || !strcmp(m, "rr")
        || !strcmp(m, "sla") || !strcmp(m, "sra") || !strcmp(m, "srl") || !strcmp(m, "rlc") || !strcmp(m, "rrc"))
        return strstr(a, "(hl)") ? 15 : 8;
    if (!strcmp(m, "in") || !strcmp(m, "out")) return 11;
    return 4;                                               /* cpl, rla, scf, ccf, neg (8), ... */
}
