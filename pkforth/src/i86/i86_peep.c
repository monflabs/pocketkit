/* i86_peep.c - 8086 code generation: the peephole passes, on the lines of one word.
 *
 * The code generator writes the moves between a register and the data stack's memory as the
 * lines "%push R", "%pop R" and "%drop" ("%pushf"... where the flags must survive). Consecutive
 * ones become one group of moves around one change of SI:
 *     %pop ax / %pop dx          mov ax,[si] / mov dx,[si+2] / add si,4
 *     %pop bx / %push ax         mov bx,[si] / mov [si],ax
 *     %push bx / %pop bx         nothing
 */
#include "i86.h"

static int is_pseudo(const char *l) { return line_is_code(l) && line_op(l)[0] == '%' && strncmp(line_op(l), MARK_CODE, 6); }

typedef struct { int store, off; char r[4]; int dead; } Move;

#define GROUP 16

/* the lines at at[0..n) (all pseudo): their instructions, into the first line */
static void expand_group(Lines *ls, const int *at, int n)
{
    Move mv[GROUP];
    Buf o = { 0 };
    int i, j, m = 0, off = 0, flags = 0, base;
    for (i = 0; i < n; i++) {
        const char *op = line_op(ls->a[at[i]]), *r = strchr(op, ' ');
        if (op[strcspn(op, " ") - 1] == 'f') flags = 1;
        if (!strncmp(op, "%drop", 5)) { off += 2; continue; }
        mv[m].store = !strncmp(op, "%push", 5);
        if (mv[m].store) off -= 2;
        mv[m].off = off;
        mv[m].dead = 0;
        memcpy(mv[m].r, r ? r + 1 : "ax", 2);               /* a 16-bit register: two letters */
        mv[m].r[2] = 0;
        if (!mv[m].store) off += 2;
        m++;
    }
    /* a load of a cell whose value is in a register: a copy, or nothing; a store of what the
       cell holds: nothing */
    for (i = 0; i < m; i++)
        for (j = i - 1; j >= 0; j--) {
            int k, changed = 0;
            if (mv[j].dead || mv[j].off != mv[i].off) continue;
            for (k = j + 1; k < i; k++) if (!mv[k].store && !mv[k].dead && !strcmp(mv[k].r, mv[j].r)) changed = 1;
            if (!changed && !strcmp(mv[i].r, mv[j].r)) mv[i].dead = 1;
            break;
        }
    for (i = 0; i < m; i++) {                   /* a store that is dropped, and never loaded */
        int used = 0;
        if (!mv[i].store || mv[i].dead || mv[i].off >= off) continue;
        for (j = i + 1; j < m; j++) if (!mv[j].store && !mv[j].dead && mv[j].off == mv[i].off) used = 1;
        if (!used) mv[i].dead = 1;
    }
    for (i = j = 0; i < m; i++) if (!mv[i].dead) mv[j++] = mv[i];
    m = j;
    if (m == 1 && !mv[0].store && mv[0].off == 0 && off == 2 && !strcmp(mv[0].r, "ax")) {
        buf_puts(&o, "        lodsw");
        m = off = 0;
    }
    base = off < 0 ? off : 0;                   /* SI moves down before the stores, up after the loads */
    for (i = 0; i < 2; i++) {
        if (i == (off > 0) && off) {
            if (o.n) buf_putc(&o, '\n');
            if (flags) buf_printf(&o, "        lea     si,[si%+d]", off);
            else if (off == 2 || off == -2) buf_printf(&o, "        %s     si\n        %s     si", off > 0 ? "inc" : "dec", off > 0 ? "inc" : "dec");
            else buf_printf(&o, "        %s     si,%d", off > 0 ? "add" : "sub", off > 0 ? off : -off);
        }
        if (i) break;
        for (j = 0; j < m; j++) {
            char t[16];
            int at_off = mv[j].off - base;
            if (o.n) buf_putc(&o, '\n');
            if (at_off) snprintf(t, sizeof t, "[si%+d]", at_off); else snprintf(t, sizeof t, "[si]");
            if (mv[j].store) buf_printf(&o, "        mov     %s,%s", t, mv[j].r);
            else buf_printf(&o, "        mov     %s,%s", mv[j].r, t);
        }
    }
    for (i = 1; i < n; i++) line_kill(ls, at[i]);
    lines_set(ls, at[0], o.s ? o.s : "");
    buf_free(&o);
}

/* the line's mnemonic into m and its first operand into d, without comment */
static void ins_parts(const char *l, char *m, size_t mn, char *d, size_t dn)
{
    const char *s = line_op(l);
    size_t k = 0;
    while (*s && *s != ' ' && k + 1 < mn) m[k++] = *s++;
    m[k] = 0;
    while (*s == ' ') s++;
    for (k = 0; *s && *s != ',' && *s != ';' && *s != ' ' && k + 1 < dn; ) d[k++] = *s++;
    d[k] = 0;
}

/* a label line ("name:"), where other paths may join */
static int is_label(const char *l) { return l[0] && l[0] != ' ' && l[0] != ';' && l[strlen(l) - 1] == ':'; }

/* Is "test R,R" at line i redundant? The instruction just before it set the flags from R:
 * and, or, xor as test does; add, sub, inc, dec, neg, shl, shr, sar set Z and S alike but not C
 * and O, so only when the flags are next read by je, jne, js or jns (a move in between changes no
 * flag). */
static int test_redundant(Lines *ls, int i)
{
    static const char *const same[] = { "and", "or", "xor", NULL };
    static const char *const zs[] = { "add", "sub", "inc", "dec", "neg", "shl", "shr", "sar", NULL };
    char m[16], d[64], r[64];
    int j, k, kind = 0;
    ins_parts(ls->a[i], m, sizeof m, r, sizeof r);
    if (strcmp(m, "test") || !strstr(ls->a[i], ",") || strcmp(strstr(ls->a[i], ",") + 1, r)) return 0;
    for (j = i - 1; j >= 0 && (!line_is_code(ls->a[j]) || *line_op(ls->a[j]) == ';'); j--)
        if (is_label(ls->a[j])) return 0;
    if (j < 0) return 0;
    ins_parts(ls->a[j], m, sizeof m, d, sizeof d);
    if (strcmp(d, r)) return 0;
    for (k = 0; same[k]; k++) if (!strcmp(m, same[k])) return 1;
    if (strstr(ls->a[j], ",cl")) return 0;      /* a count of 0 sets no flag */
    for (k = 0; zs[k]; k++) if (!strcmp(m, zs[k])) kind = 1;
    if (!kind) return 0;
    for (j = i + 1; j < ls->n; j++) {
        if (is_label(ls->a[j])) return 0;
        if (!line_is_code(ls->a[j]) || *line_op(ls->a[j]) == ';') continue;
        ins_parts(ls->a[j], m, sizeof m, d, sizeof d);
        if (!strcmp(m, "mov") || !strcmp(m, "xchg") || !strcmp(m, "lea") || !strcmp(m, "%pushf") || !strcmp(m, "%popf")) continue;
        return !strcmp(m, "je") || !strcmp(m, "jne") || !strcmp(m, "js") || !strcmp(m, "jns");
    }
    return 0;
}

/* "mov A,B" then "mov B,A": the second does nothing */
static int move_back(const char *a, const char *b)
{
    char x[8], y[8], u[8], v[8];
    char e1, e2;
    if (sscanf(line_op(a), "mov %7[a-z],%7[a-z]%c", x, y, &e1) != 2) return 0;
    if (sscanf(line_op(b), "mov %7[a-z],%7[a-z]%c", u, v, &e2) != 2) return 0;
    return !strcmp(x, v) && !strcmp(y, u);
}

void peephole(Lines *ls)
{
    int i, j, n, at[GROUP];
    for (i = 0; i < ls->n; i++) {
        if (!line_is_code(ls->a[i])) continue;
        if (test_redundant(ls, i)) { line_kill(ls, i); continue; }
        j = lines_next_code(ls, i);
        if (j >= 0 && line_is_code(ls->a[j]) && move_back(ls->a[i], ls->a[j])) line_kill(ls, j);
        if (!is_pseudo(ls->a[i])) continue;
        at[0] = i;
        for (n = 1, j = i; n < GROUP; n++) {
            j = lines_next_code(ls, j);
            if (j < 0 || !is_pseudo(ls->a[j])) break;
            at[n] = j;
        }
        expand_group(ls, at, n);
    }
}
