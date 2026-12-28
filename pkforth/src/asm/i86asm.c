/* i86asm.c - the 8086 family in pkforth's assembler: Intel's mnemonics and operands, in the
 * syntax of NASM (the Netwide Assembler): the destination first, [address] for memory,
 * a label alone for its address, BYTE and WORD where the size is not known otherwise.
 * Two levels: the 8086 (and 8088), and the 80186 (80188, 80C188EB, V20, V30), which adds PUSH
 * and IMUL with a constant, shifts by a constant, ENTER, LEAVE, BOUND, PUSHA, POPA, INS and OUTS:
 * at the 8086's level they are errors. tests/asm_check.py checks the encodings against
 * clang's assembler, when it is there.
 *
 * Operands:
 *   ax bx cx dx sp bp si di, al ah bl bh cl ch dl dh, cs ds es ss
 *   EXPR                            a constant or an address: mov ax, 12 / mov bx, table
 *   [EXPR] [bx+si+EXPR] [es:di]     memory: the registers are bx or bp, si or di
 *   byte [..], word [..]            with its size
 *   short EXPR, near EXPR           a jump's distance
 *   SEG:OFF, far [..]               a far jump or call
 *
 * Sizes that depend on a value: a displacement or an immediate takes its short form when it is
 * a number known in the pass that first sees it and fits; the long form then sticks to the
 * statement, so that the passes settle. A jump starts short and grows when its target is
 * too far: JMP to its 3-byte form, and Jcc, whose reach is 127 bytes, to the opposite one over
 * a JMP (the source is rewritten so, asm_rewrite). */
#include "asm.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

enum { O_R8, O_R16, O_SEG, O_MEM, O_IMM, O_FAR };
enum { D_NONE, D_SHORT, D_NEAR, D_FAR };
enum { STICK_JUMP = 1, STICK_DISP = 2, STICK_IMM = 4 };     /* the bits of the statement's flag */

typedef struct {
    int kind;
    int reg;                    /* the register's number */
    int size;                   /* 1, 2, or 0: not said */
    int seg;                    /* memory: a segment override (0-3), or -1 */
    int rm;                     /* memory: the r/m field; 6 with mod 0 for an address alone */
    int plain;                  /* memory: an address alone */
    int dist;                   /* short, near, far */
    AVal v;                     /* the displacement, the immediate, a far address's offset */
    AVal s;                     /* a far address's segment */
} Opd;

static int is186(Asm *a) { return !strcmp(asm_cpu_name(a), "80186"); }

static int find(const char *const *names, const char *s, size_t n)
{
    int i;
    for (i = 0; names[i]; i++) {
        size_t k = 0;
        while (k < n && names[i][k] && names[i][k] == tolower((unsigned char)s[k])) k++;
        if (k == n && !names[i][k]) return i;
    }
    return -1;
}

static const char *const R16[] = { "ax", "cx", "dx", "bx", "sp", "bp", "si", "di", NULL };
static const char *const R8[] = { "al", "cl", "dl", "bl", "ah", "ch", "dh", "bh", NULL };
static const char *const SEG[] = { "es", "cs", "ss", "ds", NULL };

static const char *skip(const char *s) { while (*s == ' ' || *s == '\t') s++; return s; }
static size_t word_len(const char *s) { size_t n = 0; while (isalnum((unsigned char)s[n]) || s[n] == '_' || s[n] == '.') n++; return n; }

/* s starts with the word w (lower case): what follows it, else NULL */
static const char *keyword(const char *s, const char *w)
{
    size_t n = word_len(s), k;
    if (n != strlen(w)) return NULL;
    for (k = 0; k < n; k++) if (tolower((unsigned char)s[k]) != w[k]) return NULL;
    return skip(s + n);
}

/* ---------------------------------------------------------------- operands */

/* the inside of [ ]: registers and an expression, joined by + and - */
static int memory(Asm *a, const char *s, Opd *o)
{
    char rest[ASM_MAX_TEXT + 8];
    size_t rn = 0;
    int base = -1, index = -1;          /* 3 bx, 5 bp; 6 si, 7 di */
    s = skip(s);
    if (word_len(s) == 2 && *skip(s + 2) == ':') {
        int g = find(SEG, s, 2);
        if (g < 0) { asm_error(a, "bad segment register: %.2s", s); return 0; }
        o->seg = g;
        s = skip(skip(s + 2) + 1);
    }
    while (*s) {
        char op = '+';
        size_t n = 0, w;
        int depth = 0, r = -1;
        if (*s == '+' || *s == '-') op = *s++;
        s = skip(s);
        while (s[n] && (depth || n == 0 || (s[n] != '+' && s[n] != '-'))) {
            if (s[n] == '(') depth++;
            else if (s[n] == ')') depth--;
            else if (s[n] == '\'' && s[n + 1] && s[n + 2] == '\'') n += 2;
            n++;
        }
        w = word_len(s);
        if (w && w <= n && w + strspn(s + w, " \t") >= n) r = find(R16, s, w);
        if (r >= 0) {
            if (op == '-') { asm_error(a, "a register cannot be subtracted: [..-%s]", R16[r]); return 0; }
            if ((r == 3 || r == 5) && base < 0) base = r;
            else if ((r == 6 || r == 7) && index < 0) index = r;
            else { asm_error(a, "not an address of the 8086: bx or bp, plus si or di, plus a constant"); return 0; }
        } else {
            if (rn + n + 1 >= sizeof rest) { asm_error(a, "an operand is too long"); return 0; }
            if (rn || op == '-') rest[rn++] = op;
            memcpy(rest + rn, s, n);
            rn += n;
        }
        s = skip(s + n);
    }
    rest[rn] = 0;
    o->kind = O_MEM;
    o->plain = base < 0 && index < 0;
    if (rn) o->v = asm_expr(a, rest);
    else if (o->plain) { asm_error(a, "an address expected: [ ]"); return 0; }
    if (base >= 0 && index >= 0) o->rm = (base == 3 ? 0 : 2) + (index == 7);
    else if (index >= 0) o->rm = index == 6 ? 4 : 5;
    else o->rm = base == 3 ? 7 : 6;                 /* bx; bp, or an address alone */
    return 1;
}

static int operand(Asm *a, const char *s, Opd *o)
{
    const char *t;
    size_t n;
    int g;
    memset(o, 0, sizeof *o);
    o->seg = -1;
    o->v.known = o->s.known = 1;
    for (;;) {
        if ((t = keyword(s, "byte")) != NULL) { o->size = 1; s = t; }
        else if ((t = keyword(s, "word")) != NULL) { o->size = 2; s = t; }
        else if ((t = keyword(s, "ptr")) != NULL) s = t;
        else if ((t = keyword(s, "short")) != NULL) { o->dist = D_SHORT; s = t; }
        else if ((t = keyword(s, "near")) != NULL) { o->dist = D_NEAR; s = t; }
        else if ((t = keyword(s, "far")) != NULL) { o->dist = D_FAR; s = t; }
        else break;
    }
    n = word_len(s);
    if (n && !*skip(s + n)) {
        if ((o->reg = find(R16, s, n)) >= 0) { o->kind = O_R16; o->size = 2; return 1; }
        if ((o->reg = find(R8, s, n)) >= 0) { o->kind = O_R8; o->size = 1; return 1; }
        if ((o->reg = find(SEG, s, n)) >= 0) { o->kind = O_SEG; o->size = 2; return 1; }
    }
    if (n == 2 && *skip(s + 2) == ':' && *skip(skip(s + 2) + 1) == '[' && (g = find(SEG, s, 2)) >= 0) {
        s = skip(skip(s + 2) + 1);                      /* es:[..], as MASM writes it */
        o->seg = g;
    }
    if (*s == '[') {
        char in[ASM_MAX_TEXT + 1];
        n = strlen(s);
        if (s[n - 1] != ']') { asm_error(a, "] expected: %s", s); return 0; }
        memcpy(in, s + 1, n - 2);
        in[n - 2] = 0;
        return memory(a, in, o);
    }
    if ((t = strchr(s, ':')) != NULL && *s != '"' && *s != '\'') {  /* SEG:OFF */
        char seg[ASM_MAX_TEXT + 1];
        n = (size_t)(t - s);
        memcpy(seg, s, n);
        seg[n] = 0;
        o->kind = O_FAR;
        o->s = asm_expr(a, seg);
        o->v = asm_expr(a, t + 1);
        return 1;
    }
    o->kind = O_IMM;
    o->v = asm_expr(a, s);
    return 1;
}

/* ---------------------------------------------------------------- encoding */

/* v takes the short form (a signed byte): a number, known when first seen, and not grown since */
static int is_short(Asm *a, AVal v, int bit)
{
    long long n = v.v > 32767 ? v.v - 65536 : v.v;
    if (!(asm_flag(a) & bit) && v.known && v.rel == 0 && n >= -128 && n <= 127) return 1;
    if (!asm_final(a)) asm_set_flag(a, asm_flag(a) | bit);
    return 0;
}

static void imm8(Asm *a, AVal v) { asm_range(a, v, -128, 255, "byte"); asm_byte(a, (int)(v.v & 0xFF)); }
static void imm16(Asm *a, AVal v) { asm_range(a, v, -32768, 65535, "word"); asm_word(a, v.v, 0, 2); }
static void imm(Asm *a, AVal v, int size) { if (size == 1) imm8(a, v); else imm16(a, v); }

static void prefix(Asm *a, const Opd *o) { if (o->kind == O_MEM && o->seg >= 0) asm_byte(a, 0x26 | o->seg << 3); }

/* the segment override, the opcode, and the ModRM byte for the register field reg and o */
static void modrm(Asm *a, int op, int reg, const Opd *o)
{
    prefix(a, o);
    asm_byte(a, op);
    if (o->kind != O_MEM) { asm_byte(a, 0xC0 | reg << 3 | o->reg); return; }
    if (o->plain) { asm_byte(a, reg << 3 | 6); imm16(a, o->v); return; }
    if (o->v.known && !o->v.rel && !o->v.v && o->rm != 6 && !(asm_flag(a) & STICK_DISP)) { asm_byte(a, reg << 3 | o->rm); return; }
    if (is_short(a, o->v, STICK_DISP)) { asm_byte(a, 0x40 | reg << 3 | o->rm); asm_byte(a, (int)(o->v.v & 0xFF)); }
    else { asm_byte(a, 0x80 | reg << 3 | o->rm); imm16(a, o->v); }
}

static int bad(Asm *a, const char *mn, const char *ops) { asm_error(a, "bad operands: %s %s", mn, ops); return 1; }
static int needs186(Asm *a, const char *mn, const char *ops)
{
    if (is186(a)) return 0;
    asm_error(a, "%s %s: an instruction of the 80186 (--cpu 80186)", mn, ops);
    return 1;
}
static int is_rm(const Opd *o) { return o->kind == O_R8 || o->kind == O_R16 || o->kind == O_MEM; }
static int is_reg(const Opd *o) { return o->kind == O_R8 || o->kind == O_R16; }

/* the size of an operation on x and y (y may be NULL): 1, 2, or 0 after an error */
static int op_size(Asm *a, const Opd *x, const Opd *y, const char *mn, const char *ops)
{
    int s = x->size, t = y ? y->size : 0;
    if (s && t && s != t) { asm_error(a, "operands of different sizes: %s %s", mn, ops); return 0; }
    if (!s) s = t;
    if (!s) asm_error(a, "byte or word? %s %s", mn, ops);
    return s;
}

/* ---------------------------------------------------------------- jumps */

/* o, no, b, ae, e, ne, be, a, s, ns, p, np, l, ge, le, g: the condition codes 0-15 */
static int cond(const char *s)
{
    static const struct { const char *n; int c; } t[] = {
        { "O", 0 }, { "NO", 1 }, { "B", 2 }, { "C", 2 }, { "NAE", 2 }, { "AE", 3 }, { "NC", 3 }, { "NB", 3 },
        { "E", 4 }, { "Z", 4 }, { "NE", 5 }, { "NZ", 5 }, { "BE", 6 }, { "NA", 6 }, { "A", 7 }, { "NBE", 7 },
        { "S", 8 }, { "NS", 9 }, { "P", 10 }, { "PE", 10 }, { "NP", 11 }, { "PO", 11 }, { "L", 12 }, { "NGE", 12 },
        { "GE", 13 }, { "NL", 13 }, { "LE", 14 }, { "NG", 14 }, { "G", 15 }, { "NLE", 15 },
    };
    size_t i;
    for (i = 0; i < sizeof t / sizeof t[0]; i++) if (!strcmp(t[i].n, s)) return t[i].c;
    return -1;
}

static const char *const CC[] = { "jo", "jno", "jb", "jae", "je", "jne", "jbe", "ja", "js", "jns", "jp", "jnp", "jl", "jge", "jle", "jg" };

/* the distance from the end of an instruction of len bytes, wrapped to the 64 KB segment */
static long long distance(Asm *a, AVal t, int len)
{
    long long d = (t.v - (long long)(asm_pc(a) + (unsigned long)len)) & 0xFFFF;
    return d > 32767 ? d - 65536 : d;
}

static void short_jump(Asm *a, int op, AVal t, const char *mn)
{
    long long d = distance(a, t, 2);
    if (asm_final(a) && (d < -128 || d > 127)) asm_error(a, "%s: target out of range: %lld bytes away", mn, d);
    asm_byte(a, op);
    asm_byte(a, (int)(d & 0xFF));
}

/* a jump that may grow: 1 if it is short in this pass */
static int stays_short(Asm *a, AVal t)
{
    long long d = distance(a, t, 2);
    if (asm_flag(a) & STICK_JUMP) return 0;
    if (!t.known || (d >= -128 && d <= 127)) return 1;
    if (!asm_final(a)) { asm_set_flag(a, asm_flag(a) | STICK_JUMP); return 0; }
    asm_error(a, "target out of range: %lld bytes away", d);
    return 1;
}

static int jcc(Asm *a, int c, const char *mn, const char *ops, const Opd *o)
{
    if (o->kind != O_IMM) return bad(a, mn, ops);
    if (o->dist == D_SHORT || stays_short(a, o->v)) { short_jump(a, 0x70 | c, o->v, mn); return 1; }
    {
        char text[ASM_MAX_TEXT + 64];
        asm_byte(a, 0x70 | (c ^ 1));
        asm_byte(a, 3);
        asm_byte(a, 0xE9);
        asm_word(a, distance(a, o->v, 5), 0, 2);
        snprintf(text, sizeof text, "%-7s $+5\njmp     %s", CC[c ^ 1], ops);
        asm_rewrite(a, text);
    }
    return 1;
}

static int jump_call(Asm *a, int call, const char *mn, const char *ops, const Opd *o)
{
    if (o->kind == O_FAR) {
        asm_byte(a, call ? 0x9A : 0xEA);
        imm16(a, o->v);
        imm16(a, o->s);
        return 1;
    }
    if (o->kind == O_MEM || o->kind == O_R16) {
        int far = o->dist == D_FAR;
        if (o->size == 1 || (far && o->kind != O_MEM)) return bad(a, mn, ops);
        modrm(a, 0xFF, (call ? 2 : 4) + far, o);
        return 1;
    }
    if (o->kind != O_IMM || o->dist == D_FAR) return bad(a, mn, ops);
    if (!call && (o->dist == D_SHORT || (o->dist != D_NEAR && stays_short(a, o->v)))) { short_jump(a, 0xEB, o->v, mn); return 1; }
    if (call && o->dist == D_SHORT) return bad(a, mn, ops);
    asm_byte(a, call ? 0xE8 : 0xE9);
    asm_word(a, distance(a, o->v, 3), 0, 2);
    return 1;
}

/* ---------------------------------------------------------------- instructions */

/* instructions of one or two bytes, without operands; p: PLAIN_186 for the 80186's */
static const struct { const char *mn; int op, l186; } PLAIN[] = {
    { "AAA", 0x37, 0 }, { "AAS", 0x3F, 0 }, { "CBW", 0x98, 0 }, { "CLC", 0xF8, 0 }, { "CLD", 0xFC, 0 },
    { "CLI", 0xFA, 0 }, { "CMC", 0xF5, 0 }, { "CMPSB", 0xA6, 0 }, { "CMPSW", 0xA7, 0 }, { "CWD", 0x99, 0 },
    { "DAA", 0x27, 0 }, { "DAS", 0x2F, 0 }, { "HLT", 0xF4, 0 }, { "INT3", 0xCC, 0 }, { "INTO", 0xCE, 0 },
    { "IRET", 0xCF, 0 }, { "LAHF", 0x9F, 0 }, { "LODSB", 0xAC, 0 }, { "LODSW", 0xAD, 0 }, { "MOVSB", 0xA4, 0 },
    { "MOVSW", 0xA5, 0 }, { "NOP", 0x90, 0 }, { "POPF", 0x9D, 0 }, { "PUSHF", 0x9C, 0 }, { "SAHF", 0x9E, 0 },
    { "SCASB", 0xAE, 0 }, { "SCASW", 0xAF, 0 }, { "STC", 0xF9, 0 }, { "STD", 0xFD, 0 }, { "STI", 0xFB, 0 },
    { "STOSB", 0xAA, 0 }, { "STOSW", 0xAB, 0 }, { "WAIT", 0x9B, 0 }, { "XLATB", 0xD7, 0 }, { "XLAT", 0xD7, 0 },
    { "PUSHA", 0x60, 1 }, { "POPA", 0x61, 1 }, { "LEAVE", 0xC9, 1 }, { "INSB", 0x6C, 1 }, { "INSW", 0x6D, 1 },
    { "OUTSB", 0x6E, 1 }, { "OUTSW", 0x6F, 1 },
};

/* prefixes, alone or before an instruction on the same line: rep movsw, es lodsb */
static const struct { const char *mn; int op; } PREFIX[] = {
    { "REP", 0xF3 }, { "REPE", 0xF3 }, { "REPZ", 0xF3 }, { "REPNE", 0xF2 }, { "REPNZ", 0xF2 }, { "LOCK", 0xF0 },
    { "ES", 0x26 }, { "CS", 0x2E }, { "SS", 0x36 }, { "DS", 0x3E },
};

static int index_of(const char *const *t, const char *mn) { int i; for (i = 0; t[i]; i++) if (!strcmp(t[i], mn)) return i; return -1; }

static const char *const ALU[] = { "ADD", "OR", "ADC", "SBB", "AND", "SUB", "XOR", "CMP", NULL };
static const char *const SHIFT[] = { "ROL", "ROR", "RCL", "RCR", "SHL", "SHR", "SAL", "SAR", NULL };
static const char *const UNARY[] = { "?", "??", "NOT", "NEG", "MUL", "IMUL", "DIV", "IDIV", NULL };

static int mov(Asm *a, const char *ops, const Opd *d, const Opd *s)
{
    int z;
    if (d->kind == O_SEG || s->kind == O_SEG) {
        const Opd *seg = d->kind == O_SEG ? d : s, *o = d->kind == O_SEG ? s : d;
        if ((o->kind != O_R16 && o->kind != O_MEM) || o->size == 1 || (d->kind == O_SEG && d->reg == 1)) return bad(a, "MOV", ops);
        modrm(a, d->kind == O_SEG ? 0x8E : 0x8C, seg->reg, o);
        return 1;
    }
    if (!is_rm(d) || (d->kind == O_MEM && s->kind == O_MEM) || s->kind == O_FAR) return bad(a, "MOV", ops);
    if (!(z = op_size(a, d, s, "MOV", ops))) return 1;
    if (s->kind == O_IMM) {
        if (is_reg(d)) asm_byte(a, (z == 2 ? 0xB8 : 0xB0) | d->reg);
        else modrm(a, 0xC6 + z - 1, 0, d);
        imm(a, s->v, z);
    } else if (s->kind == O_MEM && s->plain && d->reg == 0) { prefix(a, s); asm_byte(a, 0xA0 + z - 1); imm16(a, s->v); }
    else if (d->kind == O_MEM && d->plain && s->reg == 0) { prefix(a, d); asm_byte(a, 0xA2 + z - 1); imm16(a, d->v); }
    else if (s->kind == O_MEM) modrm(a, 0x8A + z - 1, d->reg, s);
    else modrm(a, 0x88 + z - 1, s->reg, d);
    return 1;
}

static int push_pop(Asm *a, int push, const char *mn, const char *ops, const Opd *o)
{
    if (o->kind == O_R16) asm_byte(a, (push ? 0x50 : 0x58) | o->reg);
    else if (o->kind == O_SEG && (push || o->reg != 1)) asm_byte(a, (push ? 6 : 7) | o->reg << 3);
    else if (o->kind == O_MEM && o->size != 1) modrm(a, push ? 0xFF : 0x8F, push ? 6 : 0, o);
    else if (push && o->kind == O_IMM && o->size != 1) {
        if (needs186(a, mn, ops)) return 1;
        if (is_short(a, o->v, STICK_IMM)) { asm_byte(a, 0x6A); asm_byte(a, (int)(o->v.v & 0xFF)); }
        else { asm_byte(a, 0x68); imm16(a, o->v); }
    } else return bad(a, mn, ops);
    return 1;
}

static int i86_insn(Asm *a, const char *mn, const char *ops)
{
    static char args[5][ASM_MAX_TEXT + 1];
    Opd o[3];
    int n, i, z;
    size_t k;
    for (k = 0; k < sizeof PREFIX / sizeof PREFIX[0]; k++)
        if (!strcmp(PREFIX[k].mn, mn)) {
            char m2[64];
            size_t w = word_len(ops);
            asm_byte(a, PREFIX[k].op);
            if (!w) return *ops ? bad(a, mn, ops) : 1;
            if (w >= sizeof m2) return bad(a, mn, ops);
            for (i = 0; i < (int)w; i++) m2[i] = (char)toupper((unsigned char)ops[i]);
            m2[w] = 0;
            if (!i86_insn(a, m2, skip(ops + w))) asm_error(a, "unknown instruction: %s", m2);
            return 1;
        }
    for (k = 0; k < sizeof PLAIN / sizeof PLAIN[0]; k++)
        if (!strcmp(PLAIN[k].mn, mn)) {
            if (*ops) return bad(a, mn, ops);
            if (PLAIN[k].l186 && needs186(a, mn, "")) return 1;
            asm_byte(a, PLAIN[k].op);
            return 1;
        }
    if (!strcmp(mn, "BITS")) { if (asm_expr(a, ops).v != 16) asm_error(a, "BITS 16 only"); return 1; }
    if (!strcmp(mn, "CPU")) {                       /* what the source is written for */
        AVal v = asm_expr(a, ops);
        if (v.v != 8086 && v.v != 186) asm_error(a, "CPU 8086 or CPU 186");
        else if (v.v == 186 && !is186(a)) asm_error(a, "this source is for the 80186 (--cpu 80186)");
        return 1;
    }
    n = asm_split(a, ops, args, 4);
    if (n < 0) return 1;
    if (!strcmp(mn, "RESB") || !strcmp(mn, "RESW")) {
        AVal v;
        long long c;
        if (n != 1) return bad(a, mn, ops);
        v = asm_expr(a, args[0]);
        if (v.v < 0 || v.v > 65536) { asm_error(a, "bad count: %lld", v.v); return 1; }
        for (c = mn[3] == 'W' ? 2 * v.v : v.v; c > 0; c--) asm_byte(a, 0);
        return 1;
    }

    /* the mnemonics with operands: checked before the operands are read, so that an unknown
       word is reported as such */
    {
        static const char *const more[] = { "MOV", "XCHG", "TEST", "INC", "DEC", "PUSH", "POP", "LEA", "LDS", "LES",
            "CALL", "JMP", "RET", "RETN", "RETF", "INT", "IN", "OUT", "LOOP", "LOOPE", "LOOPZ", "LOOPNE", "LOOPNZ",
            "JCXZ", "AAM", "AAD", "ENTER", "BOUND", NULL };
        if (index_of(ALU, mn) < 0 && index_of(SHIFT, mn) < 0 && index_of(UNARY, mn) < 0 && index_of(more, mn) < 0
            && !(mn[0] == 'J' && cond(mn + 1) >= 0)) return 0;
    }
    if (n > 3) return bad(a, mn, ops);
    for (i = 0; i < n; i++) if (!operand(a, args[i], &o[i])) return 1;

    if ((i = index_of(ALU, mn)) >= 0) {
        if (n != 2 || !is_rm(&o[0]) || (!is_rm(&o[1]) && o[1].kind != O_IMM) || (o[0].kind == O_MEM && o[1].kind == O_MEM)) return bad(a, mn, ops);
        if (!(z = op_size(a, &o[0], &o[1], mn, ops))) return 1;
        if (o[1].kind == O_IMM) {
            if (z == 2 && is_short(a, o[1].v, STICK_IMM)) { modrm(a, 0x83, i, &o[0]); asm_byte(a, (int)(o[1].v.v & 0xFF)); return 1; }
            if (is_reg(&o[0]) && o[0].reg == 0) asm_byte(a, i << 3 | 4 | (z - 1));
            else modrm(a, 0x80 + z - 1, i, &o[0]);
            imm(a, o[1].v, z);
        } else if (o[1].kind == O_MEM) modrm(a, i << 3 | 2 | (z - 1), o[0].reg, &o[1]);
        else modrm(a, i << 3 | (z - 1), o[1].reg, &o[0]);
        return 1;
    }
    if ((i = index_of(SHIFT, mn)) >= 0) {
        if (i == 6) i = 4;                          /* sal is shl */
        if (n != 2 || !is_rm(&o[0])) return bad(a, mn, ops);
        if (!(z = op_size(a, &o[0], NULL, mn, ops))) return 1;
        if (o[1].kind == O_R8 && o[1].reg == 1) modrm(a, 0xD2 + z - 1, i, &o[0]);
        else if (o[1].kind != O_IMM) return bad(a, mn, ops);
        else if (o[1].v.known && o[1].v.v == 1 && !(asm_flag(a) & STICK_IMM)) modrm(a, 0xD0 + z - 1, i, &o[0]);
        else {
            if (needs186(a, mn, ops)) return 1;
            if (!asm_final(a)) asm_set_flag(a, asm_flag(a) | STICK_IMM);
            modrm(a, 0xC0 + z - 1, i, &o[0]);
            asm_range(a, o[1].v, 0, 31, "shift count");
            asm_byte(a, (int)(o[1].v.v & 0xFF));
        }
        return 1;
    }
    if (!strcmp(mn, "IMUL") && n >= 2) {            /* imul r, r/m, imm; imul r, imm */
        const Opd *src = n == 3 ? &o[1] : &o[0], *c = &o[n - 1];
        if (o[0].kind != O_R16 || (src->kind != O_R16 && src->kind != O_MEM) || src->size == 1 || c->kind != O_IMM) return bad(a, mn, ops);
        if (needs186(a, mn, ops)) return 1;
        if (is_short(a, c->v, STICK_IMM)) { modrm(a, 0x6B, o[0].reg, src); asm_byte(a, (int)(c->v.v & 0xFF)); }
        else { modrm(a, 0x69, o[0].reg, src); imm16(a, c->v); }
        return 1;
    }
    if ((i = index_of(UNARY, mn)) >= 0) {
        if (n != 1 || !is_rm(&o[0])) return bad(a, mn, ops);
        if (!(z = op_size(a, &o[0], NULL, mn, ops))) return 1;
        modrm(a, 0xF6 + z - 1, i, &o[0]);
        return 1;
    }
    if (!strcmp(mn, "MOV")) return n == 2 ? mov(a, ops, &o[0], &o[1]) : bad(a, mn, ops);
    if (!strcmp(mn, "XCHG")) {
        if (n != 2 || !is_rm(&o[0]) || !is_rm(&o[1]) || (o[0].kind == O_MEM && o[1].kind == O_MEM)) return bad(a, mn, ops);
        if (!(z = op_size(a, &o[0], &o[1], mn, ops))) return 1;
        if (z == 2 && o[0].kind == O_R16 && o[1].kind == O_R16 && (!o[0].reg || !o[1].reg)) asm_byte(a, 0x90 | o[0].reg | o[1].reg);
        else if (o[0].kind == O_MEM) modrm(a, 0x86 + z - 1, o[1].reg, &o[0]);
        else modrm(a, 0x86 + z - 1, o[0].reg, &o[1]);
        return 1;
    }
    if (!strcmp(mn, "TEST")) {
        if (n != 2 || !is_rm(&o[0]) || (!is_rm(&o[1]) && o[1].kind != O_IMM) || (o[0].kind == O_MEM && o[1].kind == O_MEM)) return bad(a, mn, ops);
        if (!(z = op_size(a, &o[0], &o[1], mn, ops))) return 1;
        if (o[1].kind == O_IMM) {
            if (is_reg(&o[0]) && o[0].reg == 0) asm_byte(a, 0xA8 + z - 1);
            else modrm(a, 0xF6 + z - 1, 0, &o[0]);
            imm(a, o[1].v, z);
        } else if (o[1].kind == O_MEM) modrm(a, 0x84 + z - 1, o[0].reg, &o[1]);
        else modrm(a, 0x84 + z - 1, o[1].reg, &o[0]);
        return 1;
    }
    if (!strcmp(mn, "INC") || !strcmp(mn, "DEC")) {
        int dec = mn[0] == 'D';
        if (n != 1 || !is_rm(&o[0])) return bad(a, mn, ops);
        if (!(z = op_size(a, &o[0], NULL, mn, ops))) return 1;
        if (o[0].kind == O_R16) asm_byte(a, 0x40 | dec << 3 | o[0].reg);
        else modrm(a, 0xFE + z - 1, dec, &o[0]);
        return 1;
    }
    if (!strcmp(mn, "PUSH") || !strcmp(mn, "POP")) return n == 1 ? push_pop(a, mn[1] == 'U', mn, ops, &o[0]) : bad(a, mn, ops);
    if (!strcmp(mn, "LEA") || !strcmp(mn, "LDS") || !strcmp(mn, "LES") || !strcmp(mn, "BOUND")) {
        if (n != 2 || o[0].kind != O_R16 || o[1].kind != O_MEM) return bad(a, mn, ops);
        if (mn[0] == 'B' && needs186(a, mn, ops)) return 1;
        modrm(a, mn[0] == 'B' ? 0x62 : mn[2] == 'A' ? 0x8D : mn[1] == 'D' ? 0xC5 : 0xC4, o[0].reg, &o[1]);
        return 1;
    }
    if (!strcmp(mn, "CALL") || !strcmp(mn, "JMP")) return n == 1 ? jump_call(a, mn[0] == 'C', mn, ops, &o[0]) : bad(a, mn, ops);
    if (!strcmp(mn, "RET") || !strcmp(mn, "RETN") || !strcmp(mn, "RETF")) {
        int op = mn[3] == 'F' ? 0xCB : 0xC3;
        if (n == 0) { asm_byte(a, op); return 1; }
        if (n != 1 || o[0].kind != O_IMM) return bad(a, mn, ops);
        asm_byte(a, op - 1);
        imm16(a, o[0].v);
        return 1;
    }
    if (!strcmp(mn, "INT")) {
        if (n != 1 || o[0].kind != O_IMM) return bad(a, mn, ops);
        asm_byte(a, 0xCD);
        asm_range(a, o[0].v, 0, 255, "interrupt");
        asm_byte(a, (int)(o[0].v.v & 0xFF));
        return 1;
    }
    if (!strcmp(mn, "IN") || !strcmp(mn, "OUT")) {
        int out = mn[0] == 'O';
        const Opd *acc = &o[out], *port = &o[!out];
        if (n != 2 || !is_reg(acc) || acc->reg != 0) return bad(a, mn, ops);
        if (port->kind == O_R16 && port->reg == 2) { asm_byte(a, 0xEC | out << 1 | (acc->size - 1)); return 1; }
        if (port->kind != O_IMM) return bad(a, mn, ops);
        asm_byte(a, 0xE4 | out << 1 | (acc->size - 1));
        asm_range(a, port->v, 0, 255, "port (others go in dx)");
        asm_byte(a, (int)(port->v.v & 0xFF));
        return 1;
    }
    if (!strcmp(mn, "AAM") || !strcmp(mn, "AAD")) {
        if (n > 1 || (n && o[0].kind != O_IMM)) return bad(a, mn, ops);
        asm_byte(a, mn[2] == 'M' ? 0xD4 : 0xD5);
        if (n) imm8(a, o[0].v); else asm_byte(a, 10);
        return 1;
    }
    if (!strcmp(mn, "ENTER")) {
        if (n != 2 || o[0].kind != O_IMM || o[1].kind != O_IMM) return bad(a, mn, ops);
        if (needs186(a, mn, ops)) return 1;
        asm_byte(a, 0xC8);
        imm16(a, o[0].v);
        asm_range(a, o[1].v, 0, 31, "level");
        asm_byte(a, (int)(o[1].v.v & 0xFF));
        return 1;
    }
    if (n != 1) return bad(a, mn, ops);
    if (!strcmp(mn, "JCXZ") || mn[0] == 'L') {      /* loop loope loopne jcxz: 127 bytes at most */
        int op = mn[0] == 'J' ? 0xE3 : !mn[4] ? 0xE2 : mn[4] == 'N' ? 0xE0 : 0xE1;
        if (o[0].kind != O_IMM) return bad(a, mn, ops);
        short_jump(a, op, o[0].v, mn);
        return 1;
    }
    return jcc(a, cond(mn + 1), mn, ops, &o[0]);
}

const AsmCpu asm_cpu_8086 = { "8086", DIALECT_INTEL, 0, 0xFFFF, i86_insn, NULL };
const AsmCpu asm_cpu_80186 = { "80186", DIALECT_INTEL, 0, 0xFFFF, i86_insn, NULL };
