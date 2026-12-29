/* m6809_peep.c - 6809 code generation: the peephole passes, on the lines of one word.
 *
 * The code generator writes the moves between a register and the data stack's memory as the
 * lines "%push R", "%pop R" and "%drop" ("%pushf"... where the flags must survive). Consecutive
 * ones are put together, in the shorter of two ways: PSHU and PULU, which move several registers
 * in one instruction, or loads and stores around one change of U.
 *     %push x / %push d          pshu d,x
 *     %pop d / %push x           ldd ,u / stx ,u
 *     %push d / %pop x           tfr d,x
 *     %push d / %pop d           nothing
 * The other passes: a test of a value whose flags are there already, a constant loaded between a
 * comparison and a branch that reads the carry alone, a load of what was stored just before, and
 * an address that moves on after its last use ("ldd ,y ... leay 2,y": "ldd ,y++"). */
#include "m6809.h"

static int is_pseudo(const char *l) { return line_is_code(l) && line_op(l)[0] == '%' && strncmp(line_op(l), MARK_CODE, 6); }

enum { MV_LOAD, MV_STORE, MV_COPY };            /* MV_COPY: from register `from` */
typedef struct { int kind, off, r, from; } Move;

#define GROUP 16

static int reg_of(char c) { return c == 'x' ? X : c == 'y' ? Y : D; }

static void out_line(Buf *o, const char *fmt, const char *a, const char *b)
{
    if (o->n) buf_putc(o, '\n');
    buf_puts(o, "        ");
    buf_printf(o, fmt, a, b);
}

/* The moves one after the other, with PSHU and PULU: those of consecutive cells together, as a
 * push stores Y, X and D in that order and a pull loads them in the contrary one. Returns the
 * cycles. */
static int by_stack(const Move *mv, int m, int end, Buf *o)
{
    int i, at = 0, cost = 0, n;
    char list[16];
    for (i = 0; i <= m; i += n) {
        n = 1;
        if (i == m || mv[i].kind != MV_COPY) {  /* U to where the next cell is taken from */
            int want = i == m ? end : mv[i].kind == MV_STORE ? mv[i].off + 2 : mv[i].off;
            if (want != at) {
                snprintf(list, sizeof list, "%d,u", want - at);
                out_line(o, "leau    %s%s", list, "");
                cost += 5;
                at = want;
            }
        }
        if (i == m) break;
        if (mv[i].kind == MV_COPY) { out_line(o, "tfr     %s,%s", rn(mv[i].from), rn(mv[i].r)); cost += 6; continue; }
        while (i + n < m && mv[i + n].kind == mv[i].kind && mv[i + n].off == mv[i].off + (mv[i].kind == MV_STORE ? -2 : 2) * n
               && (mv[i].kind == MV_STORE ? mv[i + n].r < mv[i + n - 1].r : mv[i + n].r > mv[i + n - 1].r)) n++;
        list[0] = 0;
        {
            int r, k;
            for (r = D; r <= Y; r++)
                for (k = 0; k < n; k++)
                    if (mv[i + k].r == r) { if (list[0]) strcat(list, ","); strcat(list, rn(r)); }
        }
        out_line(o, mv[i].kind == MV_STORE ? "pshu    %s%s" : "pulu    %s%s", list, "");
        cost += 5 + 2 * n;
        at += (mv[i].kind == MV_STORE ? -2 : 2) * n;
    }
    return cost;
}

/* The moves as loads and stores: U moves down before them, up after them. Returns the cycles. */
static int by_loads(const Move *mv, int m, int end, Buf *o)
{
    int i, base = end < 0 ? end : 0, cost = 0;
    char t[16];
    if (base) { snprintf(t, sizeof t, "%d,u", base); out_line(o, "leau    %s%s", t, ""); cost += 5; }
    for (i = 0; i < m; i++) {
        int off = mv[i].off - base;
        if (mv[i].kind == MV_COPY) { out_line(o, "tfr     %s,%s", rn(mv[i].from), rn(mv[i].r)); cost += 6; continue; }
        if (off) snprintf(t, sizeof t, "%d,u", off); else snprintf(t, sizeof t, ",u");
        out_line(o, mv[i].kind == MV_STORE ? "st%s     %s" : "ld%s     %s", rn(mv[i].r), t);
        cost += 5 + (off != 0) + (mv[i].r == Y);
    }
    if (end > base && end > 0) { snprintf(t, sizeof t, "%d,u", end); out_line(o, "leau    %s%s", t, ""); cost += 5; }
    return cost;
}

/* the lines at at[0..n) (all pseudo): their instructions, into the first line */
static void expand_group(Lines *ls, const int *at, int n)
{
    Move mv[GROUP];
    char dead[GROUP];
    Buf a = { 0 }, b = { 0 };
    int i, j, k, m = 0, off = 0, flags = 0, ca, cb;
    for (i = 0; i < n; i++) {
        const char *op = line_op(ls->a[at[i]]), *r = strchr(op, ' ');
        if (op[strcspn(op, " ") - 1] == 'f') flags = 1;
        if (!strncmp(op, "%drop", 5)) { off += 2; continue; }
        mv[m].kind = !strncmp(op, "%push", 5) ? MV_STORE : MV_LOAD;
        if (mv[m].kind == MV_STORE) off -= 2;
        mv[m].off = off;
        mv[m].from = 0;
        mv[m].r = reg_of(r ? r[1] : 'd');
        if (mv[m].kind == MV_LOAD) off += 2;
        dead[m++] = 0;
    }
    /* a load of a cell whose value is in a register: a copy, or nothing; a store of what the
       cell holds: nothing */
    for (i = 0; i < m; i++)
        for (j = i - 1; j >= 0; j--) {
            int changed = 0;
            if (dead[j] || mv[j].kind == MV_COPY || mv[j].off != mv[i].off) continue;
            for (k = j + 1; k < i; k++) if (mv[k].kind != MV_STORE && !dead[k] && mv[k].r == mv[j].r) changed = 1;
            if (changed) break;
            if (mv[i].r == mv[j].r) dead[i] = 1;
            else if (mv[i].kind == MV_LOAD) { mv[i].kind = MV_COPY; mv[i].from = mv[j].r; }
            break;
        }
    for (i = 0; i < m; i++) {                   /* a store that is dropped, and never loaded */
        int used = 0;
        if (mv[i].kind != MV_STORE || dead[i] || mv[i].off >= off) continue;
        for (j = i + 1; j < m; j++) if (mv[j].kind == MV_LOAD && !dead[j] && mv[j].off == mv[i].off) used = 1;
        if (!used) dead[i] = 1;
    }
    for (i = j = 0; i < m; i++) if (!dead[i]) mv[j++] = mv[i];
    m = j;
    /* a cell under the final U that is stored and loaded again must not be written below U by the
       loads and stores: they keep every offset at or above it, or the first way is taken */
    ca = by_stack(mv, m, off, &a);
    cb = by_loads(mv, m, off, &b);
    for (i = 0; i < m; i++) if (mv[i].kind == MV_STORE && mv[i].off < (off < 0 ? off : 0)) flags = 1;
    for (i = 1; i < n; i++) line_kill(ls, at[i]);
    lines_set(ls, at[0], flags || ca <= cb ? (a.s ? a.s : "") : (b.s ? b.s : ""));
    buf_free(&a);
    buf_free(&b);
}

/* the line's mnemonic into m and its operand into d */
static void ins_parts(const char *l, char *m, size_t mn, char *d, size_t dn)
{
    const char *s = line_op(l);
    size_t k = 0;
    while (*s && *s != ' ' && *s != '\n' && k + 1 < mn) m[k++] = *s++;
    m[k] = 0;
    while (*s == ' ') s++;
    for (k = 0; *s && *s != ' ' && *s != '\n' && k + 1 < dn; ) d[k++] = *s++;
    d[k] = 0;
}

#define IN(m, list) (strstr(list, m) && word_in(m, list))
static int word_in(const char *m, const char *list)     /* " a b c " has the word m */
{
    size_t n = strlen(m);
    const char *p = list;
    while ((p = strstr(p, m)) != NULL) { if (p[-1] == ' ' && p[n] == ' ') return 1; p += n; }
    return 0;
}

/* a label line ("name:"), where other paths may join */
static int is_label(const char *l) { return l[0] && l[0] != ' ' && l[0] != ';' && l[strlen(l) - 1] == ':'; }

/* the next code line after i, past those that change no flag; -1 at a label or the end */
static int flags_reader(Lines *ls, int i)
{
    char m[16], d[80];
    while ((i = lines_next_code(ls, i)) >= 0) {
        if (is_label(ls->a[i])) return -1;
        ins_parts(ls->a[i], m, sizeof m, d, sizeof d);
        if (!IN(m, " %pushf %popf %dropf tfr exg pshu pulu leas leau ")) return i;
    }
    return -1;
}

/* Is the test at line i, "subd #0", "std zw", "leaR ,R" or "tsta", redundant? The instruction
 * just before it left its register's N and Z, and V = 0 after a load or a store. */
static int test_redundant(Lines *ls, int i)
{
    char m[16], d[80], pm[16], pd[80];
    int j, r, kind = 0;                         /* 1: Z; 2: Z and N; 3: and V; 4: N alone */
    ins_parts(ls->a[i], m, sizeof m, d, sizeof d);
    if ((!strcmp(m, "subd") && !strcmp(d, "#0")) || (!strcmp(m, "std") && !strcmp(d, "zw"))) r = D;
    else if (!strcmp(m, "leax") && !strcmp(d, ",x")) r = X;
    else if (!strcmp(m, "leay") && !strcmp(d, ",y")) r = Y;
    else if (!strcmp(m, "tsta")) r = S;
    else return 0;
    for (j = i - 1; j >= 0 && (!line_is_code(ls->a[j]) || *line_op(ls->a[j]) == ';'); j--)
        if (is_label(ls->a[j])) return 0;
    if (j < 0) return 0;
    ins_parts(ls->a[j], pm, sizeof pm, pd, sizeof pd);
    if (r == D || r == S) {
        if (IN(pm, " ldd std ")) kind = 3;
        else if (IN(pm, " addd subd ")) kind = 2;
        else if (r == S && IN(pm, " rola asla lsra asra anda ora eora adca sbca coma sex ")) kind = 4;
    } else if (!strcmp(pm, r == X ? "ldx" : "ldy") || !strcmp(pm, r == X ? "stx" : "sty")) kind = 3;
    else if (!strcmp(pm, r == X ? "leax" : "leay")) kind = 1;
    if (!kind) return 0;
    j = flags_reader(ls, i);
    if (j < 0) return 0;
    ins_parts(ls->a[j], m, sizeof m, d, sizeof d);
    if (!strcmp(ls->a[i] + 8, "std     zw")) {  /* (a store of the scratch cell for its value stays) */
        if (!IN(m, " beq bne ")) return 0;
    }
    if (IN(m, " beq bne ")) return kind != 4;
    if (IN(m, " bmi bpl ")) return kind >= 2;
    if (IN(m, " bgt ble blt bge ")) return kind == 3;
    return 0;
}

/* "tfr A,B" then "tfr B,A", or an exchange twice: 1 the second does nothing, 2 neither */
static int move_back(const char *a, const char *b)
{
    char m[16], d[80], m2[16], d2[80];
    ins_parts(a, m, sizeof m, d, sizeof d);
    ins_parts(b, m2, sizeof m2, d2, sizeof d2);
    if (strcmp(m, m2) || strlen(d) != 3 || strlen(d2) != 3) return 0;
    if (!strcmp(m, "exg")) return (d[0] == d2[0] && d[2] == d2[2]) || (d[0] == d2[2] && d[2] == d2[0]) ? 2 : 0;
    return !strcmp(m, "tfr") && d[0] == d2[2] && d[2] == d2[0];
}

/* "stR M" then "ldR M": the register has the value, and the flags are the same. Only for
 * a cell of the frame or one with a name: elsewhere there may be a device. */
static int reload(const char *a, const char *b)
{
    char m[16], d[80], m2[16], d2[80];
    ins_parts(a, m, sizeof m, d, sizeof d);
    ins_parts(b, m2, sizeof m2, d2, sizeof d2);
    if (strncmp(m, "st", 2) || strncmp(m2, "ld", 2) || strcmp(m + 2, m2 + 2) || !IN(m, " std stx sty ") || strcmp(d, d2)) return 0;
    if (strlen(d) > 1 && !strcmp(d + strlen(d) - 2, ",s")) return 1;
    return !isdigit((unsigned char)d[0]) && d[0] != '$' && !strchr(d, ',');
}

/* does the operand of a line name register r (X or Y), and does the line leave the straight
 * path or run code that is not known here? */
static int names_reg(const char *m, const char *d, int r)
{
    char c = r == X ? 'x' : 'y';
    const char *p;
    if (m[0] && m[strlen(m) - 1] == c && IN(m, " ldx ldy stx sty leax leay cmpx cmpy ")) return 1;
    if (!strcmp(m, "abx") && r == X) return 1;
    for (p = d; (p = strchr(p, c)) != NULL; p++)
        if ((p == d || !isalnum((unsigned char)p[-1])) && !(p > d && p[-1] == '_') && !isalnum((unsigned char)p[1]) && p[1] != '_') return 1;
    return 0;
}

/* the registers that an instruction changes, as bits, and MEM when it writes to memory; -1: any */
#define MEM 32
static int changes(const char *m, const char *d)
{
    size_t n = strlen(m);
    int r = 0, k;
    if (strchr(d, '+') || strchr(d, '-') || !strcmp(m, "abx"))          /* ,x++ ,--y: the index */
        for (k = X; k <= Y; k++) if (names_reg("", d, k) || !strcmp(m, "abx")) r |= BIT(k);
    if (IN(m, " ldd lda ldb addd subd adda addb adca adcb suba subb sbca sbcb anda andb ora orb eora eorb mul sex daa ")) return r | BIT(D);
    if (IN(m, " cmpd cmpx cmpy cmpa cmpb cmpu cmps bita bitb tst tsta tstb leas leau nop pshs pshu andcc orcc ")) return r;
    if (IN(m, " ldx leax ")) return r | BIT(X);
    if (IN(m, " ldy leay ")) return r | BIT(Y);
    if (IN(m, " std stx sty sta stb stu inc dec clr com neg asl lsl asr lsr rol ror ")) return r | MEM;
    if (n == 4 && (m[3] == 'a' || m[3] == 'b') && IN(m, " inca incb deca decb clra clrb coma comb nega negb asla aslb lsla lslb asra asrb lsra lsrb rola rolb rora rorb ")) return r | BIT(D);
    if (!strcmp(m, "tfr")) return strchr(d, ',') ? BIT(reg_of(strchr(d, ',')[1])) : -1;
    if (!strcmp(m, "exg")) return BIT(reg_of(d[0])) | (strchr(d, ',') ? BIT(reg_of(strchr(d, ',')[1])) : 0);
    if (!strncmp(m, "%pop", 4)) return BIT(reg_of(d[0]));
    if (!strncmp(m, "%drop", 5)) return 0;
    if (!strncmp(m, "%push", 5)) return MEM;
    if (!strcmp(m, "puls") || !strcmp(m, "pulu")) {
        for (k = D; k <= Y; k++) if (names_reg("", d, k) || (k == D && (strchr(d, 'a') || strchr(d, 'b') || strchr(d, 'd')))) r |= BIT(k);
        return r;
    }
    if (m[0] == 'b' && strcmp(m, "bsr")) return 0;                      /* a branch: the code after it */
    return -1;
}

/* A load of what the register holds already: a constant, or a cell with a name or of the frame
 * that nothing has written to since. */
static void reloads(Lines *ls)
{
    char have[3][80] = { "", "", "" }, m[16], d[80];
    int i, j, k, w, r;
    for (i = 0; i < ls->n; i++) {
        const char *l = ls->a[i];
        if (is_label(l)) { have[D][0] = have[X][0] = have[Y][0] = 0; continue; }
        if (!line_is_code(l) || *line_op(l) == ';') continue;
        ins_parts(l, m, sizeof m, d, sizeof d);
        if (!strcmp(m, "bsr") && !strcmp(d, "rt_emit")) continue;       /* (it changes no register) */
        if (!strncmp(m, "std", 3) && !strcmp(d, "zw")) continue;
        r = !strcmp(m, "ldd") ? D : !strcmp(m, "ldx") ? X : !strcmp(m, "ldy") ? Y : -1;
        if (r >= 0 && have[r][0] && !strcmp(have[r], d)) {
            char m2[16], d2[80];
            j = flags_reader(ls, i);
            if (j >= 0) ins_parts(ls->a[j], m2, sizeof m2, d2, sizeof d2);
            if (j < 0 || (m2[0] != 'b' || !strcmp(m2, "bsr") || !strcmp(m2, "bra") || !strncmp(m2, "bit", 3)) ) {
                if (j < 0 || strcmp(m2, "pshs") || !strstr(d2, "cc")) { line_kill(ls, i); continue; }
            }
        }
        w = changes(m, d);
        for (k = D; k <= Y; k++)
            if (w < 0 || w & BIT(k) || (w & MEM && have[k][0] != '#')) have[k][0] = 0;
        if (r < 0) r = !strcmp(m, "std") ? D : !strcmp(m, "stx") ? X : !strcmp(m, "sty") ? Y : -1;
        if (r >= 0 && (d[0] == '#' || (strlen(d) > 1 && !strcmp(d + strlen(d) - 2, ",s"))
                       || (!isdigit((unsigned char)d[0]) && d[0] != '$' && !strchr(d, ','))) && !(d[0] == '#' && m[0] == 's'))
            strcpy(have[r], d);
    }
}

/* "pshs cc / ldR #N / puls cc" when the carry alone is read after it */
static void drop_cc(Lines *ls, int i)
{
    char m[16], d[80];
    int j = lines_next_code(ls, i), k, r;
    if (j < 0 || (k = lines_next_code(ls, j)) < 0) return;
    ins_parts(ls->a[i], m, sizeof m, d, sizeof d);
    if (strcmp(m, "pshs") || strcmp(d, "cc")) return;
    ins_parts(ls->a[j], m, sizeof m, d, sizeof d);
    if (strncmp(m, "ld", 2) || d[0] != '#') return;
    ins_parts(ls->a[k], m, sizeof m, d, sizeof d);
    if (strcmp(m, "puls") || strcmp(d, "cc")) return;
    for (r = k; ; ) {                           /* (past other loads of this kind) */
        r = flags_reader(ls, r);
        if (r < 0) return;
        ins_parts(ls->a[r], m, sizeof m, d, sizeof d);
        if (!IN(m, " pshs puls ldd ldx ldy ")) break;
    }
    if (!IN(m, " blo bhs bcc bcs ")) return;
    line_kill(ls, i);
    line_kill(ls, k);
}

/* "leaR N,R" at line i, N = 1 or 2: the last access before it through R alone (",R") moves it on */
static void step_after(Lines *ls, int i)
{
    char m[16], d[80], line[96];
    int j, r, n;
    ins_parts(ls->a[i], m, sizeof m, d, sizeof d);
    if (!strcmp(m, "leay") && (!strcmp(d, "1,y") || !strcmp(d, "2,y"))) r = Y;
    else if (!strcmp(m, "leax") && (!strcmp(d, "1,x") || !strcmp(d, "2,x"))) r = X;
    else return;
    n = d[0] - '0';
    j = flags_reader(ls, i);                    /* its Z is not read */
    if (j < 0) return;
    ins_parts(ls->a[j], m, sizeof m, d, sizeof d);
    if (m[0] == 'b' && strncmp(m, "bit", 3) && strcmp(m, "bsr") && strcmp(m, "bra")) return;
    for (j = i - 1; j >= 0; j--) {
        if (is_label(ls->a[j])) return;
        if (!line_is_code(ls->a[j]) || *line_op(ls->a[j]) == ';') continue;
        if (is_pseudo(ls->a[j]) && strchr(line_op(ls->a[j]), ' ') == NULL) continue;
        ins_parts(ls->a[j], m, sizeof m, d, sizeof d);
        if ((m[0] == 'b' && strncmp(m, "bit", 3)) || m[0] == 'j' || !strcmp(m, "rts") || !strncmp(m, MARK_CODE, 5) || strchr(ls->a[j], '\n')) return;
        if (names_reg(m, d, r)) break;
    }
    if (j < 0 || strcmp(d, r == X ? ",x" : ",y")) return;
    if (names_reg(m, "", r) || !strncmp(m, "lea", 3)) return;       /* stx ,x; leax ,x */
    snprintf(line, sizeof line, "        %-7s ,%s%s", m, rn(r), n == 1 ? "+" : "++");
    lines_set(ls, j, line);
    line_kill(ls, i);
}

/* "bsr NAME / rts" is a jump */
static void tail_jumps(Lines *ls)
{
    char m[16], d[80], line[96];
    int i, j;
    for (i = 0; i < ls->n; i++) {
        if (!line_is_code(ls->a[i]) || strchr(ls->a[i], '\n')) continue;
        ins_parts(ls->a[i], m, sizeof m, d, sizeof d);
        if (strcmp(m, "bsr") && strcmp(m, "jsr")) continue;
        j = lines_next_code(ls, i);
        if (j < 0 || strcmp(ls->a[j], "        rts")) continue;
        snprintf(line, sizeof line, "        %s     %s", m[0] == 'b' ? "bra" : "jmp", d);
        lines_set(ls, i, line);
        line_kill(ls, j);
    }
}

void peephole(Lines *ls)
{
    int i, j, k, n, at[GROUP];
    for (i = 0; i < ls->n; i++) {
        if (!line_is_code(ls->a[i])) continue;
        j = lines_next_code(ls, i);
        if (j < 0 || !line_is_code(ls->a[j])) continue;
        if (reload(ls->a[i], ls->a[j])) line_kill(ls, j);
        else if ((k = move_back(ls->a[i], ls->a[j])) != 0) { line_kill(ls, j); if (k == 2) line_kill(ls, i); }
    }
    reloads(ls);
    for (i = 0; i < ls->n; i++) if (line_is_code(ls->a[i])) drop_cc(ls, i);
    for (i = 0; i < ls->n; i++) if (line_is_code(ls->a[i]) && test_redundant(ls, i)) line_kill(ls, i);
    for (i = 0; i < ls->n; i++) if (line_is_code(ls->a[i])) step_after(ls, i);
    for (i = 0; i < ls->n; i++) {
        if (!line_is_code(ls->a[i]) || !is_pseudo(ls->a[i])) continue;
        at[0] = i;
        for (n = 1, j = i; n < GROUP; n++) {
            j = lines_next_code(ls, j);
            if (j < 0 || !is_pseudo(ls->a[j])) break;
            at[n] = j;
        }
        expand_group(ls, at, n);
    }
    tail_jumps(ls);
    /* a frame of one cell that is written at once */
    for (i = 0; i < ls->n; i++) {
        char m[16], d[80];
        if (!line_is_code(ls->a[i])) continue;
        ins_parts(ls->a[i], m, sizeof m, d, sizeof d);
        if (!strcmp(m, "leas") && !strcmp(d, "-2,s") && (j = lines_next_code(ls, i)) >= 0 && line_is_code(ls->a[j]) && !strchr(ls->a[j], '\n')) {
            ins_parts(ls->a[j], m, sizeof m, d, sizeof d);
            if (IN(m, " std stx ") && !strcmp(d, ",s")) {
                lines_set(ls, j, m[2] == 'd' ? "        pshs    d" : "        pshs    x");
                line_kill(ls, i);
            }
        }
        break;
    }
}

/* ---------------------------------------------------------------- the cost of a word */

/* the cycles and the bytes of an instruction, as Motorola's manual counts them (a branch: short) */
static void ins_cost(const char *l, int *cycles, int *bytes)
{
    char m[16], d[80];
    const char *p;
    size_t n;
    int wide, prefix, c, b = 2;                 /* c: the cycles with a direct address */
    ins_parts(l, m, sizeof m, d, sizeof d);
    n = strlen(m);
    *bytes = 1;
    *cycles = 2;
    if (!d[0]) { *cycles = !strcmp(m, "mul") ? 11 : !strcmp(m, "rts") ? 5 : !strcmp(m, "abx") ? 3 : 2; return; }
    *bytes = 2;
    if (!strcmp(m, "tfr")) { *cycles = 6; return; }
    if (!strcmp(m, "exg")) { *cycles = 8; return; }
    if (!strncmp(m, "psh", 3) || !strncmp(m, "pul", 3)) {
        *cycles = 5;
        for (p = d; p; p = strchr(p, ',') ? strchr(p, ',') + 1 : NULL) *cycles += *p == 'a' || *p == 'b' || !strncmp(p, "cc", 2) || !strncmp(p, "dp", 2) ? 1 : 2;
        return;
    }
    if (!strcmp(m, "bsr") || (!strcmp(m, "jsr") && d[0] != ',')) { *cycles = 8; *bytes = 3; return; }
    if (m[0] == 'b' && strncmp(m, "bit", 3)) { *cycles = 3; return; }
    if (!strcmp(m, "andcc") || !strcmp(m, "orcc")) { *cycles = 3; return; }
    prefix = !strcmp(m, "cmpd") || (n && (m[n - 1] == 'y' || m[n - 1] == 's') && strncmp(m, "lea", 3) && strcmp(m, "cmpx"));
    wide = n && strchr("dxyus", m[n - 1]) && strcmp(m, "add") && strncmp(m, "as", 2) && strncmp(m, "ls", 2);
    if (!strncmp(m, "lea", 3)) c = 4;
    else if (IN(m, " inc dec clr com neg asl lsl asr lsr rol ror tst ")) c = 6;
    else if (!strcmp(m, "jsr")) c = 7;
    else if (!strcmp(m, "jmp")) c = 3;
    else if (!wide) c = 4;
    else c = (!strncmp(m, "ld", 2) || !strncmp(m, "st", 2) ? 5 : 6) + prefix;
    if (d[0] == '#') { *cycles = c - 2; *bytes = 2 + wide + prefix; return; }
    p = strchr(d, ',');
    if (p) {
        int off = atoi(d);
        if (strstr(p, "++") || strstr(p, "--")) c += 3;
        else if (strchr(p, '+') || strchr(p, '-')) c += 2;
        else if (p == d) ;
        else if (d[0] == 'd') c += 4;
        else if (!isdigit((unsigned char)d[0]) && d[0] != '-') { c += 4; b += 2; }
        else if (off >= -16 && off <= 15) c += 1;
        else if (off >= -128 && off <= 127) { c += 1; b += 1; }
        else { c += 4; b += 2; }
    } else if (d[0] != 'z') { c += 1; b += 1; }                     /* (zw is in the direct page) */
    *cycles = c;
    *bytes = b + prefix;
}

long long m6809_cost(Lines *ls, const char *wl, int size)
{
    long long total = 0, *w = xcalloc((size_t)ls->n + 1, sizeof *w);
    size_t n = strlen(wl);
    int i, j, bytes = 0;
    for (i = 0; i < ls->n; i++) w[i] = 1;
    for (i = 0; i < ls->n; i++) {               /* a jump back: the lines from its label run 8 times as often */
        char m[16], d[80];
        size_t k;
        if (!line_is_code(ls->a[i]) || line_op(ls->a[i])[0] != 'b') continue;
        ins_parts(ls->a[i], m, sizeof m, d, sizeof d);
        if (strncmp(d, wl, n) || strncmp(d + n, "__", 2)) continue;
        k = strlen(d);
        for (j = i - 1; j >= 0 && !(!strncmp(ls->a[j], d, k) && ls->a[j][k] == ':'); j--) ;
        if (j < 0) continue;
        {   /* (two jumps back to one label make one loop) */
            int seen = 0, q;
            for (q = i + 1; q < ls->n; q++) {
                char m2[16], d2[80];
                if (!line_is_code(ls->a[q]) || line_op(ls->a[q])[0] != 'b') continue;
                ins_parts(ls->a[q], m2, sizeof m2, d2, sizeof d2);
                if (!strcmp(d, d2)) seen = 1;
            }
            if (seen) continue;
        }
        for (; j <= i; j++) if (w[j] < 4096) w[j] *= 8;
    }
    for (i = 0; i < ls->n; i++) {
        const char *p = ls->a[i];
        while (p && *p) {                       /* (a group of moves is several instructions in one line) */
            if (line_is_code(p) && *line_op(p) != ';' && strncmp(line_op(p), MARK_CODE, 6)) {
                int c, b;
                ins_cost(p, &c, &b);
                total += c * w[i];
                bytes += b;
            }
            p = strchr(p, '\n');
            if (p) p++;
        }
    }
    free(w);
    return size ? (long long)bytes * 100000 + (total > 99999 ? 99999 : total) : total * 16 + bytes;
}
