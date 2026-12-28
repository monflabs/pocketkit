/* hd61700asm.c - Hitachi's HD61700 (Casio's PB-1000, FX-870P, VX-3, VX-4) in pkforth's
 * assembler: the instructions and the syntax of HD61, the cross assembler of Ao, with the names
 * it gives to the instructions that Casio did not document. &H12 and &B101 are numbers, "ab" and
 * 'ab' strings, X.H and X.L the two bytes of a value; ORG, START, EQU, DB, DW, DS.
 * tests/asm_check.py checks every form against HD61's own table of instructions.
 *
 * Operands:
 *   $12, $(EXPR)                    a main register, 0 to 31; two of them ($12, $13) in a word
 *   $SX $SY $SZ                     the main register whose number SX, SY or SZ holds. These hold
 *                                   31, 30 and 0 in Casio's machines, and $31, $30 and $0 as a
 *                                   second operand are written so: a byte shorter (HD61's LEVEL 1)
 *   ($12)                           the memory at the address in $12, $13
 *   (IX+$12) (IX-$12) (IX+5)        the memory at IX or IZ, plus or minus a register's byte or a
 *                                   constant
 *   IX IY IZ US SS KY, PE PD IB UA IA IE TM, SX SY SZ     the other registers
 *   EXPR                            a constant or an address
 *   Z NZ C NC LZ NLZ UZ             the condition of JP, CAL, JR and RTN
 *   JR LABEL                        last, after most operations on registers: a jump after it
 *
 * JR reaches 127 bytes. Further, it becomes JP, and the jump of an operation becomes a JP after
 * it (the source is rewritten so, asm_rewrite). */
#include "asm.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* The operands of a form, a letter each:
 *   r  a register (the low bits of byte 2)      s  a register, through SX, SY, SZ or in full
 *   S  the memory at such a register            T  the same, SX, SY and SZ only
 *   x  (IX+$n), (IZ+$n): IZ is the next opcode  X  the same with a constant
 *   R  the memory at a register (byte 2)        n  a byte     w  a word     5  0 to 31
 *   3  a count of bytes, 2 to 8                 c  a condition (added to the opcode)
 *   a  an address                               i  IX IY IZ US SS KY   p  PE PD IB UA IA IE TM
 *   q  SX SY SZ
 * j: a jump may follow. */
typedef struct { int op, sec; const char *mn, *form; int j; } Form;

#define ALU(o, mn) { o, 0, mn, "rs", 1 }, { (o) + 0x40, 0, mn, "rn", 1 }, { (o) + 0x80, 0, mn "W", "rs", 1 }
#define MULTI(o, mn) { o, 0, mn "M", "rs3", 1 }
#define MEM(o, mn) { o, 0, mn, "rx", 0 }, { (o) + 0x40, 0, mn, "rX", 0 }, { (o) + 0x80, 0, mn "W", "rx", 0 }, \
                   { (o) + 0xC0, 0, mn "M", "rx3", 0 }
#define TOMEM(o, mn) { o, 0, mn, "xr", 0 }, { (o) + 0x40, 0, mn, "Xr", 0 }, { (o) + 0x80, 0, mn "W", "xr", 0 }
#define REG1(o, sec, mn) { o, sec, mn, "r", 1 }, { (o) + 0x80, sec, mn "W", "r", 1 }
#define STACK(o, mn) { o, 0, mn, "r", 0 }, { (o) + 0x80, 0, mn "W", "r", 0 }, { (o) + 0xC0, 0, mn "M", "r3", 0 }

static const Form FORMS[] = {
    ALU(0x00, "ADC"), ALU(0x01, "SBC"), ALU(0x02, "LD"), ALU(0x03, "LDC"),
    ALU(0x04, "ANC"), ALU(0x05, "NAC"), ALU(0x06, "ORC"), ALU(0x07, "XRC"),
    ALU(0x08, "AD"), ALU(0x09, "SB"), ALU(0x0A, "ADB"), ALU(0x0B, "SBB"),
    ALU(0x0C, "AN"), ALU(0x0D, "NA"), ALU(0x0E, "OR"), ALU(0x0F, "XR"),
    MULTI(0xC0, "ADBC"), MULTI(0xC1, "SBBC"), MULTI(0xC2, "LD"), MULTI(0xC3, "LDC"),
    MULTI(0xC4, "ANC"), MULTI(0xC5, "NAC"), MULTI(0xC6, "ORC"), MULTI(0xC7, "XRC"),
    MULTI(0xC8, "ADB"), MULTI(0xC9, "SBB"),
    { 0xCA, 0, "ADBM", "r53", 1 }, { 0xCB, 0, "SBBM", "r53", 1 },
    MULTI(0xCC, "AN"), MULTI(0xCD, "NA"), MULTI(0xCE, "OR"), MULTI(0xCF, "XR"),

    { 0x10, 0, "ST", "rS", 1 }, { 0x11, 0, "LD", "rS", 1 }, { 0x90, 0, "STW", "rS", 1 }, { 0x91, 0, "LDW", "rS", 1 },
    { 0x50, 0, "ST", "nT", 0 }, { 0x51, 0, "ST", "nr", 0 }, { 0xD0, 0, "STW", "wT", 0 }, { 0xD1, 0, "LDW", "rw", 0 },
    MEM(0x20, "ST"), MEM(0x22, "STI"), MEM(0x24, "STD"), MEM(0x28, "LD"), MEM(0x2A, "LDI"), MEM(0x2C, "LDD"),
    TOMEM(0x38, "ADC"), TOMEM(0x3A, "SBC"), TOMEM(0x3C, "AD"), TOMEM(0x3E, "SB"),
    STACK(0x26, "PHS"), STACK(0x27, "PHU"), STACK(0x2E, "PPS"), STACK(0x2F, "PPU"),

    REG1(0x12, 0, "STL"), REG1(0x13, 0, "LDL"), REG1(0x14, 0, "PPO"), REG1(0x14, 0x40, "PFL"),
    REG1(0x18, 0x00, "ROD"), REG1(0x18, 0x20, "ROU"), REG1(0x18, 0x40, "BID"), REG1(0x18, 0x60, "BIU"),
    REG1(0x1A, 0x00, "DID"), REG1(0x1A, 0x20, "DIU"), REG1(0x1A, 0x40, "BYD"), REG1(0x1A, 0x60, "BYU"),
    REG1(0x1B, 0x00, "CMP"), REG1(0x1B, 0x40, "INV"), REG1(0x1C, 0x00, "GPO"), REG1(0x1C, 0x40, "GFL"),
    { 0xDA, 0x00, "DIDM", "r3", 0 }, { 0xDA, 0x20, "DIUM", "r3", 0 }, { 0xDA, 0x40, "BYDM", "r3", 0 },
    { 0xDA, 0x60, "BYUM", "r3", 0 }, { 0xDB, 0x00, "CMPM", "r3", 0 }, { 0xDB, 0x40, "INVM", "r3", 0 },
    { 0xD2, 0, "STLM", "r3", 0 }, { 0xD3, 0, "LDLM", "r3", 0 }, { 0xD4, 0, "PPOM", "r3", 0 },
    { 0x52, 0, "STL", "n", 0 }, { 0x54, 0, "PPO", "n", 0 }, { 0x54, 0x40, "PFL", "n", 0 },

    { 0x15, 0, "PSR", "qr", 1 }, { 0x55, 0, "PSR", "q5", 0 }, { 0x95, 0, "PSRW", "qr", 1 }, { 0xD5, 0, "PSRM", "qr3", 0 },
    { 0x1D, 0, "GSR", "qr", 1 }, { 0x9D, 0, "GSRW", "qr", 1 },
    { 0x16, 0, "PST", "pr", 1 }, { 0x56, 0, "PST", "pn", 0 }, { 0x1E, 0, "GST", "pr", 1 },
    { 0x96, 0, "PRE", "ir", 1 }, { 0xD6, 0, "PRE", "iw", 0 }, { 0x9E, 0, "GRE", "ir", 1 },

    { 0x58, 0, "BUPS", "n", 0 }, { 0x59, 0, "BDNS", "n", 0 }, { 0xD8, 0, "BUP", "", 0 }, { 0xD9, 0, "BDN", "", 0 },
    { 0x5C, 0, "SUP", "n", 0 }, { 0x5D, 0, "SDN", "n", 0 }, { 0xDC, 0, "SUP", "r", 0 }, { 0xDD, 0, "SDN", "r", 0 },
    { 0x30, 0, "JP", "ca", 0 }, { 0x37, 0, "JP", "a", 0 }, { 0xDE, 0, "JP", "r", 0 }, { 0xDF, 0, "JP", "R", 0 },
    { 0x70, 0, "CAL", "ca", 0 }, { 0x77, 0, "CAL", "a", 0 },
    { 0xF0, 0, "RTN", "c", 0 }, { 0xF7, 0, "RTN", "", 0 }, { 0xF8, 0, "NOP", "", 0 }, { 0xF9, 0, "CLT", "", 0 },
    { 0xFA, 0, "FST", "", 0 }, { 0xFB, 0, "SLW", "", 0 }, { 0xFC, 0, "CANI", "", 0 }, { 0xFD, 0, "RTNI", "", 0 },
    { 0xFE, 0, "OFF", "", 0 }, { 0xFF, 0, "TRP", "", 0 },
};

enum { O_REG, O_AT, O_INDEX, O_INDEXN, O_EXPR };

typedef struct {
    int kind;
    int reg;                    /* the register's number: O_REG, O_AT, O_INDEX */
    int sir;                    /* 0 SX, 1 SY, 2 SZ, 3 in full */
    int named;                  /* written $SX, $SY, $SZ */
    int iz, minus;              /* O_INDEX, O_INDEXN */
    const char *text;           /* O_EXPR, O_INDEXN: the expression */
} Opd;

static const char *skip(const char *s) { while (*s == ' ' || *s == '\t') s++; return s; }

/* s is one of the names: its number, else -1 */
static int name_in(const char *s, const char *const *names)
{
    int i;
    for (i = 0; names[i]; i++) if (asm_ieq(s, names[i])) return i;
    return -1;
}

static const char *const SIR[] = { "SX", "SY", "SZ", NULL };
static const char *const REG16[] = { "IX", "IY", "IZ", "US", "SS", "-", "-", "KY", NULL };
static const char *const REG8[] = { "PE", "PD", "IB", "UA", "IA", "IE", "-", "TM", NULL };
static const char *const COND[] = { "Z", "NC", "LZ", "UZ", "NZ", "C", "NLZ", NULL };

static int condition(const char *s) { return asm_ieq(s, "LNZ") ? 6 : name_in(s, COND); }

/* s, after its $: a register */
static int reg(Asm *a, const char *s, Opd *o)
{
    AVal v;
    const char *t = skip(s);
    o->sir = name_in(t, SIR);
    if (o->sir < 0 && asm_wrapped(t)) {
        char in[8];
        size_t n = strlen(t);
        if (n == 4) { memcpy(in, t + 1, 2); in[2] = 0; o->sir = name_in(in, SIR); }
    }
    if (o->sir >= 0) { o->named = 1; o->reg = o->sir == 2 ? 0 : 31 - o->sir; return 1; }
    v = asm_expr(a, t);
    if (!asm_range(a, v, 0, 31, "register number")) return 0;
    o->reg = (int)(v.v & 31);
    o->sir = o->reg == 31 ? 0 : o->reg == 30 ? 1 : o->reg == 0 ? 2 : 3;
    return 1;
}

static int operand(Asm *a, char *s, Opd *o)
{
    memset(o, 0, sizeof *o);
    if (*s == '$') { o->kind = O_REG; return reg(a, s + 1, o); }
    if (asm_wrapped(s)) {
        char *t = (char *)skip(s + 1), *e = s + strlen(s) - 1;
        if (*t == '$') {
            *e = 0;
            o->kind = O_AT;
            return reg(a, t + 1, o);
        }
        if (toupper((unsigned char)t[0]) == 'I' && strchr("XxZz", t[1]) && t[1]) {
            const char *u = skip(t + 2);
            if (*u == '+' || *u == '-') {
                o->iz = toupper((unsigned char)t[1]) == 'Z';
                o->minus = *u == '-';
                u = skip(u + 1);
                *e = 0;
                o->kind = *u == '$' ? O_INDEX : O_INDEXN;
                o->text = u;
                return *u == '$' ? reg(a, u + 1, o) : 1;
            }
        }
    }
    o->kind = O_EXPR;
    o->text = s;
    return 1;
}

static int matches(char f, const Opd *o)
{
    switch (f) {
    case 'r': return o->kind == O_REG && !o->named;
    case 's': return o->kind == O_REG;
    case 'S': return o->kind == O_AT;
    case 'T': return o->kind == O_AT && o->sir < 3;
    case 'R': return o->kind == O_AT && !o->named;
    case 'x': return o->kind == O_INDEX;
    case 'X': return o->kind == O_INDEXN;
    case 'c': return o->kind == O_EXPR && condition(o->text) >= 0;
    case 'i': return o->kind == O_EXPR && name_in(o->text, REG16) >= 0;
    case 'p': return o->kind == O_EXPR && name_in(o->text, REG8) >= 0;
    case 'q': return o->kind == O_EXPR && name_in(o->text, SIR) >= 0;
    default: return o->kind == O_EXPR;
    }
}

/* the byte of a jump whose place is at: its distance to v; 0 when it is too far */
static int distance(AVal v, long long at, int *b)
{
    long long d = v.v - at;
    if (d > 127 || d < -127) return 0;
    *b = d >= 0 ? (int)d : 0x80 | (int)-d;
    return 1;
}

/* JR [cc,] target */
static void jump(Asm *a, int cc, const char *target, const char *cond)
{
    AVal v = asm_expr(a, target);
    int b = 0;
    if (!asm_flag(a)) {
        if (distance(v, (long long)asm_pc(a) + 1, &b) || !v.known) {
            asm_byte(a, 0xB0 + cc);
            asm_byte(a, b);
            return;
        }
        asm_set_flag(a, 1);                                 /* too far: JP from now on */
    }
    asm_byte(a, 0x30 + cc);
    asm_range(a, v, 0, 0xFFFF, "address");
    asm_word(a, v.v, 0, 2);
    if (asm_final(a)) {
        char text[2 * ASM_MAX_TEXT + 16];
        snprintf(text, sizeof text, "JP      %s%s%s", cond ? cond : "", cond ? "," : "", target);
        asm_rewrite(a, text);
    }
}

/* the bytes of a form */
static void encode(Asm *a, const Form *f, Opd *o, int n, const char *jr, const char *mn, char args[][ASM_MAX_TEXT + 1])
{
    int op = f->op, b2 = f->sec, two = f->form[0] != 0, more[2], nm = 0, i, far = 0, b = 0;
    AVal v;
    for (i = 0; i < n; i++) {
        char c = f->form[i];
        switch (c) {
        case 'r': case 'R': b2 |= o[i].reg; break;
        case 's': case 'S': case 'T': case 'x':
            b2 |= o[i].sir << 5;
            if (c == 'x') { op += o[i].iz; b2 |= o[i].minus << 7; }
            if (o[i].sir == 3) more[nm++] = o[i].reg;
            else if (f->form[2] == '3') more[nm++] = 0;     /* the count's byte */
            break;
        case 'X':
            v = asm_expr(a, o[i].text);
            asm_range(a, v, 0, 255, "offset");
            op += o[i].iz;
            b2 |= o[i].minus << 7;
            more[nm++] = (int)(v.v & 255);
            break;
        case 'n': case '5':
            v = asm_expr(a, o[i].text);
            asm_range(a, v, c == '5' ? 0 : -128, c == '5' ? 31 : 255, c == '5' ? "constant" : "byte");
            if (c == '5' && f->form[0] == 'q') b2 |= (int)(v.v & 31);
            else more[nm++] = (int)(v.v & 255);
            break;
        case 'w': case 'a':
            v = asm_expr(a, o[i].text);
            asm_range(a, v, c == 'w' ? -32768 : 0, 65535, c == 'w' ? "word" : "address");
            more[nm++] = (int)(v.v & 255);
            more[nm++] = (int)(v.v >> 8 & 255);
            if (c == 'a') two = 0;
            break;
        case '3':
            v = asm_expr(a, o[i].text);
            asm_range(a, v, 2, 8, "count of bytes");
            if (nm == 0) more[nm++] = 0;
            more[nm - 1] |= (int)((v.v - 1) & 7) << 5;
            break;
        case 'c':
            op += condition(o[i].text);
            two = 0;
            break;
        case 'i': case 'p': {
            int k = name_in(o[i].text, c == 'i' ? REG16 : REG8);
            op += k >> 2;
            b2 |= (k & 3) << 5;
            break;
        }
        case 'q': b2 |= name_in(o[i].text, SIR) << 5; break;
        }
    }
    /* these take their byte right after the opcode */
    if (op == 0x52 || op == 0x58 || op == 0x59 || op == 0x5C || op == 0x5D) two = 0;
    if (jr) {
        int len = 2 + nm;
        v = asm_expr(a, jr);
        if (asm_flag(a)) far = 1;
        else if (!distance(v, (long long)asm_pc(a) + len, &b) && v.known) { asm_set_flag(a, 1); far = 1; }
        if (!far) b2 |= 0x80;
    }
    asm_byte(a, op);
    if (two) asm_byte(a, b2);
    for (i = 0; i < nm; i++) asm_byte(a, more[i]);
    if (jr && !far) asm_byte(a, b);
    if (jr && far) {
        asm_byte(a, 0x37);
        asm_range(a, v, 0, 0xFFFF, "address");
        asm_word(a, v.v, 0, 2);
        if (asm_final(a)) {
            char text[5 * ASM_MAX_TEXT + 32];
            size_t k = (size_t)snprintf(text, sizeof text, "%-7s ", mn);
            for (i = 0; i < n; i++) k += (size_t)snprintf(text + k, sizeof text - k, "%s%s", i ? "," : "", args[i]);
            snprintf(text + k, sizeof text - k, "\nJP      %s", jr);
            asm_rewrite(a, text);
        }
    }
}

static int hd61700_insn(Asm *a, const char *mn, const char *ops)
{
    static char args[5][ASM_MAX_TEXT + 1], work[5][ASM_MAX_TEXT + 1];
    Opd o[4];
    const char *jr = NULL;
    int n, i, known = 0;
    size_t k;
    if (!strcmp(mn, "LEVEL") || !strcmp(mn, "START")) {
        AVal v = asm_expr(a, ops);
        if (mn[0] == 'L' && v.v != 1) asm_error(a, "LEVEL 1 only: write $SX, $SY and $SZ where SX, SY or SZ changed");
        return 1;
    }
    n = asm_split(a, ops, args, 5);
    if (n < 0) return 1;
    if (n > 5) { asm_error(a, "too many operands: %s", ops); return 1; }
    memcpy(work, args, sizeof work);
    if (!strcmp(mn, "JR")) {
        int cc = n == 2 ? condition(args[0]) : 7;
        if (n < 1 || n > 2 || cc < 0) asm_error(a, "JR takes a condition and a target: %s", ops);
        else jump(a, cc, args[n - 1], n == 2 ? args[0] : NULL);
        return 1;
    }
    if (n > 1 && toupper((unsigned char)args[n - 1][0]) == 'J' && toupper((unsigned char)args[n - 1][1]) == 'R' &&
        (args[n - 1][2] == ' ' || args[n - 1][2] == '\t')) {
        jr = skip(args[n - 1] + 2);
        n--;
    }
    if (n > 4) { asm_error(a, "too many operands: %s", ops); return 1; }
    for (i = 0; i < n; i++) if (!operand(a, work[i], &o[i])) return 1;
    for (k = 0; k < sizeof FORMS / sizeof FORMS[0]; k++) {
        const Form *f = &FORMS[k];
        int nf = (int)strlen(f->form), nr = n;
        const char *j = jr;
        if (strcmp(f->mn, mn)) continue;
        known = 1;
        if (!j && f->j && n == nf + 1 && o[n - 1].kind == O_EXPR) { j = args[n - 1]; nr = n - 1; }  /* JR left out */
        if (nr != nf || (j && !f->j)) continue;
        for (i = 0; i < nf && matches(f->form[i], &o[i]); i++) { }
        if (i < nf) continue;
        encode(a, f, o, nf, j, mn, args);
        return 1;
    }
    if (!known) return 0;
    asm_error(a, "%s does not take these operands: %s", mn, ops);
    return 1;
}

const AsmCpu asm_cpu_hd61700 = { "hd61700", DIALECT_CASIO, 0, 0xFFFF, hd61700_insn, NULL };
