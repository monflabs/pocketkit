/* ez80_peep.c - eZ80 code generation: the passes over a word's finished lines that move the data
 * stack pointer less often, keep a value on SP instead of the data stack when it comes back in
 * the same straight piece of code, and use jr and djnz where they reach. */
#include "ez80.h"

static int is(const char *l, const char *t) { return line_is_code(l) && !strcmp(line_op(l), t); }
static int is_label(const char *l) { return l[0] && l[0] != ' ' && l[0] != ';'; }
static int is_comment(const char *l) { return l[0] == ';' || (line_is_code(l) && *line_op(l) == ';'); }

/* "lea ix, ix+K": K, else 0 */
static int lea_ix(const char *l)
{
    int k;
    return line_is_code(l) && sscanf(line_op(l), "lea ix, ix%d", &k) == 1 ? k : 0;
}

/* the routines that take their operands in registers and leave the data stack alone */
static int register_routine(const char *op)
{
    static const char *const rt[] = { "rt_mul", "rt_and", "rt_or", "rt_xor", "rt_slmod", "rt_emit", NULL };
    int k;
    if (strncmp(op, "call    ", 8)) return 0;
    for (k = 0; rt[k]; k++) if (!strcmp(op + 8, rt[k])) return 1;
    return 0;
}

/* the label a jump goes to, or NULL */
static const char *jump_target(const char *op)
{
    const char *c;
    if (strncmp(op, "jp ", 3) && strncmp(op, "jr ", 3) && strncmp(op, "djnz ", 5)) return NULL;
    if (strchr(op, '(')) return NULL;
    c = strchr(op, ',');
    c = c ? c + 1 : strchr(op, ' ');
    while (*c == ' ') c++;
    return c;
}

/* every line of the word that names label t is between lines a and b */
static int label_inside(Lines *ls, const char *t, int a, int b)
{
    int i;
    for (i = 0; i < ls->n; i++) if ((i < a || i > b) && ls->a[i][0] && gen_names_label(ls->a[i], t)) return 0;
    return 1;
}

/* A register put on the data stack by lines i and i + 1 and taken back further on, in code that
 * uses the data stack for nothing else: push and pop, on SP. A value that is only dropped is not
 * stored. 1 if it changed the lines. */
static int keep_on_sp(Lines *ls, int i)
{
    int s, j, k, level = 0, n = 0;
    char reg[4], line[40];
    const char *labels[8];
    if (lea_ix(ls->a[i]) != -3) return 0;
    s = lines_next_code(ls, i);
    if (s < 0 || !line_is_code(ls->a[s]) || sscanf(line_op(ls->a[s]), "ld (ix+0), %3s", reg) != 1
        || (strcmp(reg, "hl") && strcmp(reg, "de") && strcmp(reg, "bc"))) return 0;
    for (j = s + 1; j < ls->n; j++) {
        const char *l = ls->a[j], *op, *t;
        if (!l[0] || is_comment(l)) continue;
        if (is_label(l)) {
            char name[GEN_MAX_LABEL + 32];
            snprintf(name, sizeof name, "%.*s", (int)strcspn(l, ":"), l);
            if (!strstr(name, "__k") || !label_inside(ls, name, s, j)) return 0;
            continue;
        }
        op = line_op(l);
        if (!strncmp(op, "push    ix", 10) || !strncmp(op, "pop     ix", 10)) return 0;     /* PICK, SP@ */
        if (!strncmp(op, "push ", 5)) level++;
        else if (!strncmp(op, "pop ", 4)) { if (--level < 0) return 0; }
        else if ((t = jump_target(op)) != NULL) {
            if (!strstr(t, "__k") || n == 8 || level) return 0;
            labels[n++] = t;
        } else if (*op == 'j' || *op == '%' || !strncmp(op, "dj", 2) || !strncmp(op, "ret", 3) || strstr(op, "sp")) return 0;
        else if (!strncmp(op, "call", 4)) { if (!register_routine(op)) return 0; }
        else if (strstr(op, "ix")) {
            char to[4];
            int up = lea_ix(l), next = lines_next_code(ls, j);
            if (strstr(op, "(ix-")) continue;                   /* the memory under the stack */
            if (level) return 0;
            for (k = 0; k < n; k++) if (!label_inside(ls, labels[k], s, j)) return 0;
            if (up >= 3) {                                      /* dropped */
                line_kill(ls, i); line_kill(ls, s);
                if (up == 3) line_kill(ls, j);
                else { snprintf(line, sizeof line, "        lea     ix, ix+%d", up - 3); lines_set(ls, j, line); }
                return 1;
            }
            if (sscanf(op, "ld %2s, (ix+0)", to) != 1 || strcmp(op + strlen(op) - 6, "(ix+0)") || next < 0 || lea_ix(ls->a[next]) != 3
                || (strcmp(to, "hl") && strcmp(to, "de") && strcmp(to, "bc"))) return 0;
            snprintf(line, sizeof line, "        push    %s", reg);
            lines_set(ls, i, line);
            line_kill(ls, s);
            snprintf(line, sizeof line, "        pop     %s", to);
            lines_set(ls, j, line);
            line_kill(ls, next);
            return 1;
        }
    }
    return 0;
}

/* Two moves of IX in the same straight piece of code are one, where the second is, or none: the
 * offsets of the lines between them change. */
static int merge_lea(Lines *ls, int i)
{
    int k = lea_ix(ls->a[i]), j, m;
    char line[64];
    if (!k) return 0;
    for (j = i + 1; j < ls->n; j++) {
        const char *l = ls->a[j], *op, *p;
        int d;
        if (!l[0] || is_comment(l)) continue;
        if (is_label(l)) return 0;
        op = line_op(l);
        if (lea_ix(l)) break;
        if (*op == 'j' || *op == '%' || !strncmp(op, "dj", 2) || !strncmp(op, "ret", 3) || !strncmp(op, "call", 4) || !strncmp(op, "rst", 3)) return 0;
        if ((p = strstr(op, "ix")) == NULL) continue;
        if (p == op || p[-1] != '(' || sscanf(p + 2, "%d)", &d) != 1 || d + k < -128 || d + k > 127 || strstr(p + 2, "ix")) return 0;
    }
    if (j >= ls->n) return 0;
    for (m = i + 1; m < j; m++) {
        char *p = line_is_code(ls->a[m]) && !is_comment(ls->a[m]) ? strstr(ls->a[m], "(ix") : NULL;
        Buf t = { 0 };
        if (!p) continue;
        buf_printf(&t, "%.*s(ix%+d%s", (int)(p - ls->a[m]), ls->a[m], atoi(p + 3) + k, strchr(p, ')'));
        lines_set(ls, m, t.s);
        buf_free(&t);
    }
    k += lea_ix(ls->a[j]);
    line_kill(ls, i);
    if (k) { snprintf(line, sizeof line, "        lea     ix, ix%+d", k); lines_set(ls, j, line); }
    else line_kill(ls, j);
    return 1;
}

void stack_moves(Lines *ls)
{
    int changed = 1, i;
    while (changed) {
        changed = 0;
        for (i = 0; i < ls->n; i++) if (line_is_code(ls->a[i])) changed |= keep_on_sp(ls, i);
    }
    for (i = 0; i < ls->n; i++) if (line_is_code(ls->a[i])) merge_lea(ls, i);
    for (i = 0; i < ls->n; i++)                     /* push hl / pop de / ex de, hl: both are the same */
        if (is(ls->a[i], "push    hl")) {
            int j = lines_next_code(ls, i), k = j < 0 ? -1 : lines_next_code(ls, j);
            if (k >= 0 && is(ls->a[j], "pop     de") && is(ls->a[k], "ex      de, hl")) line_kill(ls, k);
        }
}

/* Two things already done:
 *     ld (v), hl / ld hl, (v)                                 the load
 *     or a / sbc hl, de / add hl, de / or a / sbc hl, de      the last three: a test of the difference */
void done_already(Lines *ls)
{
    int i, j, n, at[5];
    for (i = 0; i < ls->n; i++) {
        const char *op;
        char m[96], t[112];
        if (!ls->a[i][0] || !line_is_code(ls->a[i]) || is_comment(ls->a[i])) continue;
        for (at[0] = i, n = 1, j = i; n < 5; n++) {
            for (j++; j < ls->n && (!ls->a[j][0] || is_comment(ls->a[j])); j++) ;
            if (j >= ls->n || !line_is_code(ls->a[j])) break;           /* a label: the code can be jumped into */
            at[n] = j;
        }
        op = line_op(ls->a[i]);
        if (n >= 2 && sscanf(op, "ld      (%90[^)]), %3s", m, t) == 2 && (!strcmp(t, "hl") || !strcmp(t, "de") || !strcmp(t, "bc"))
            && strncmp(m, "hl", 2) && strcmp(m, "de") && strcmp(m, "bc")) {
            char r[4], l[112];
            snprintf(r, sizeof r, "%s", t);
            snprintf(l, sizeof l, "ld      %s, (%s)", r, m);
            if (is(ls->a[at[1]], l)) line_kill(ls, at[1]);
        } else if (n == 5 && !strcmp(op, "or      a")) {
            static const char *const R[] = { "de", "bc" };
            int k;
            for (k = 0; k < 2; k++) {
                char sub[24], add[24];
                snprintf(sub, sizeof sub, "sbc     hl, %s", R[k]);
                snprintf(add, sizeof add, "add     hl, %s", R[k]);
                if (is(ls->a[at[1]], sub) && is(ls->a[at[2]], add) && is(ls->a[at[3]], "or      a") && is(ls->a[at[4]], sub)) {
                    line_kill(ls, at[2]); line_kill(ls, at[3]); line_kill(ls, at[4]);
                }
            }
        }
    }
}

/* An upper bound on the size in bytes of an instruction line */
static int max_size(const char *op)
{
    if (*op == ';') return 0;
    if (*op == '%') return 255;                     /* a CODE block: any size */
    if (!strncmp(op, "jr ", 3) || !strncmp(op, "djnz ", 5)) return 2;
    if (!strncmp(op, "ret", 3)) return 1;
    if (strchr(op, '(') && !strstr(op, "(ix") && !strstr(op, "(iy")) return 5;
    if (!strncmp(op, "push ", 5) || !strncmp(op, "pop ", 4) || !strncmp(op, "inc ", 4) || !strncmp(op, "dec ", 4)
        || !strncmp(op, "add ", 4) || !strncmp(op, "sbc ", 4) || !strncmp(op, "adc ", 4)) return strchr(op, '(') ? 3 : 2;
    if (!strncmp(op, "ld ", 3) || !strncmp(op, "jp ", 3) || !strncmp(op, "call ", 5) || !strncmp(op, "lea ", 4)) return 5;
    return 4;
}

/* jp to jr, and dec b / jp nz to djnz, when the label is certainly within reach */
void short_jumps(Lines *ls)
{
    int i, k;
    for (i = 0; i < ls->n; i++) {
        const char *op, *t;
        int bytes, found = 0, p;
        size_t n;
        Buf o = { 0 };
        if (!line_is_code(ls->a[i])) continue;
        op = line_op(ls->a[i]);
        if (strncmp(op, "jp ", 3) || (t = jump_target(op)) == NULL) continue;
        if (strchr(op, ',')) {
            char cc[4] = "";
            sscanf(op, "jp %3[a-z]", cc);
            if (!jr_cc(cc)) continue;
        }
        n = strlen(t);
        for (k = i - 1, bytes = 2; k >= 0 && bytes <= 128; k--) {               /* backward */
            if (line_is_code(ls->a[k])) bytes += max_size(line_op(ls->a[k]));
            else if (!strncmp(ls->a[k], t, n) && ls->a[k][n] == ':') { found = bytes <= 128; break; }
        }
        for (k = i + 1, bytes = 0; !found && k < ls->n && bytes <= 127; k++) {  /* forward */
            if (line_is_code(ls->a[k])) bytes += max_size(line_op(ls->a[k]));
            else if (!strncmp(ls->a[k], t, n) && ls->a[k][n] == ':') { found = 1; break; }
        }
        if (!found) continue;
        for (p = i - 1; p >= 0 && (!ls->a[p][0] || is_comment(ls->a[p])); p--) ;
        if (p >= 0 && is(ls->a[p], "dec     b") && !strncmp(op, "jp      nz, ", 12)) {
            buf_printf(&o, "        djnz    %s", t);        /* (the flags are not read after a loop) */
            line_kill(ls, p);
        } else buf_printf(&o, "        jr %s", op + 3);
        lines_set(ls, i, o.s);
        buf_free(&o);
    }
}
