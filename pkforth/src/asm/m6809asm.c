/* m6809asm.c - the 6809 in pkforth's assembler: Motorola's mnemonics, operands and directives
 * (FCB, FDB, FCC, RMB, EQU, ORG, SETDP), as lwasm and asm6809 take them. The documented
 * instructions, as Motorola's programming manual gives them; tests/asm_check.py checks them
 * against Ghidra's SLEIGH description of the 6809.
 *
 * Operands:
 *   #EXPR                           immediate: LDA #12, LDD #$1234
 *   EXPR  <EXPR  >EXPR              an address: direct or extended, <EXPR direct, >EXPR extended
 *   ,R  EXPR,R  A,R  B,R  D,R       indexed by R = X, Y, U or S
 *   ,R+  ,R++  ,-R  ,--R            with R counting up after, or down before
 *   EXPR,PCR                        relative to the program counter
 *   [...]                           indirect: [,X] [4,S] [,X++] [EXPR]
 *   D,X,PC                          registers: PSHS, PULU...; X,D: TFR, EXG
 *   Bcc EXPR                        a branch. When its target is more than 127 bytes away, it
 *                                   becomes its long form, LBcc (BRA: JMP, BSR: JSR, as short and
 *                                   faster than LBRA and LBSR), and the source is rewritten so
 *                                   (asm_rewrite)
 *
 * Sizes that depend on a value: an address takes the direct form (2 bytes) when it is known in
 * the pass that first sees it and is in the page of SETDP (0 at first); an offset takes the
 * shortest of its forms (none for 0, 5, 8 or 16 bits). A form that has grown stays so, for its
 * statement, and the passes settle. */
#include "asm.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* the ways an instruction takes its operands */
enum {
    K_INH,                      /* none: the opcode alone */
    K_R8, K_R16,                /* a register and memory: op the immediate's opcode; +10h direct,
                                   +20h indexed, +30h extended */
    K_ST,                       /* the same without the immediate */
    K_RMW,                      /* memory: op the direct form's; +60h indexed, +70h extended */
    K_LEA, K_STACK, K_PAIR, K_CC, K_BRANCH, K_LBRANCH
};

typedef struct { const char *mn; int op, kind; } Op;

/* (a 10h or 11h in the high byte is the prefix) */
static const Op OPS[] = {
    { "ABX", 0x3A, K_INH }, { "ADCA", 0x89, K_R8 }, { "ADCB", 0xC9, K_R8 }, { "ADDA", 0x8B, K_R8 },
    { "ADDB", 0xCB, K_R8 }, { "ADDD", 0xC3, K_R16 }, { "ANDA", 0x84, K_R8 }, { "ANDB", 0xC4, K_R8 },
    { "ANDCC", 0x1C, K_CC }, { "ASL", 0x08, K_RMW }, { "ASLA", 0x48, K_INH }, { "ASLB", 0x58, K_INH },
    { "ASR", 0x07, K_RMW }, { "ASRA", 0x47, K_INH }, { "ASRB", 0x57, K_INH }, { "BITA", 0x85, K_R8 },
    { "BITB", 0xC5, K_R8 }, { "BSR", 0x8D, K_BRANCH }, { "CLR", 0x0F, K_RMW }, { "CLRA", 0x4F, K_INH },
    { "CLRB", 0x5F, K_INH }, { "CMPA", 0x81, K_R8 }, { "CMPB", 0xC1, K_R8 }, { "CMPD", 0x1083, K_R16 },
    { "CMPS", 0x118C, K_R16 }, { "CMPU", 0x1183, K_R16 }, { "CMPX", 0x8C, K_R16 }, { "CMPY", 0x108C, K_R16 },
    { "COM", 0x03, K_RMW }, { "COMA", 0x43, K_INH }, { "COMB", 0x53, K_INH }, { "CWAI", 0x3C, K_CC },
    { "DAA", 0x19, K_INH }, { "DEC", 0x0A, K_RMW }, { "DECA", 0x4A, K_INH }, { "DECB", 0x5A, K_INH },
    { "EORA", 0x88, K_R8 }, { "EORB", 0xC8, K_R8 }, { "EXG", 0x1E, K_PAIR }, { "INC", 0x0C, K_RMW },
    { "INCA", 0x4C, K_INH }, { "INCB", 0x5C, K_INH }, { "JMP", 0x0E, K_RMW }, { "JSR", 0x8D, K_ST },
    { "LBRA", 0x16, K_LBRANCH }, { "LBSR", 0x17, K_LBRANCH }, { "LDA", 0x86, K_R8 }, { "LDB", 0xC6, K_R8 },
    { "LDD", 0xCC, K_R16 }, { "LDS", 0x10CE, K_R16 }, { "LDU", 0xCE, K_R16 }, { "LDX", 0x8E, K_R16 },
    { "LDY", 0x108E, K_R16 }, { "LEAS", 0x32, K_LEA }, { "LEAU", 0x33, K_LEA }, { "LEAX", 0x30, K_LEA },
    { "LEAY", 0x31, K_LEA }, { "LSL", 0x08, K_RMW }, { "LSLA", 0x48, K_INH }, { "LSLB", 0x58, K_INH },
    { "LSR", 0x04, K_RMW }, { "LSRA", 0x44, K_INH }, { "LSRB", 0x54, K_INH }, { "MUL", 0x3D, K_INH },
    { "NEG", 0x00, K_RMW }, { "NEGA", 0x40, K_INH }, { "NEGB", 0x50, K_INH }, { "NOP", 0x12, K_INH },
    { "ORA", 0x8A, K_R8 }, { "ORB", 0xCA, K_R8 }, { "ORCC", 0x1A, K_CC }, { "PSHS", 0x34, K_STACK },
    { "PSHU", 0x36, K_STACK }, { "PULS", 0x35, K_STACK }, { "PULU", 0x37, K_STACK }, { "ROL", 0x09, K_RMW },
    { "ROLA", 0x49, K_INH }, { "ROLB", 0x59, K_INH }, { "ROR", 0x06, K_RMW }, { "RORA", 0x46, K_INH },
    { "RORB", 0x56, K_INH }, { "RTI", 0x3B, K_INH }, { "RTS", 0x39, K_INH }, { "SBCA", 0x82, K_R8 },
    { "SBCB", 0xC2, K_R8 }, { "SEX", 0x1D, K_INH }, { "STA", 0x87, K_ST }, { "STB", 0xC7, K_ST },
    { "STD", 0xCD, K_ST }, { "STS", 0x10CF, K_ST }, { "STU", 0xCF, K_ST }, { "STX", 0x8F, K_ST },
    { "STY", 0x108F, K_ST }, { "SUBA", 0x80, K_R8 }, { "SUBB", 0xC0, K_R8 }, { "SUBD", 0x83, K_R16 },
    { "SWI", 0x3F, K_INH }, { "SWI2", 0x103F, K_INH }, { "SWI3", 0x113F, K_INH }, { "SYNC", 0x13, K_INH },
    { "TFR", 0x1F, K_PAIR }, { "TST", 0x0D, K_RMW }, { "TSTA", 0x4D, K_INH }, { "TSTB", 0x5D, K_INH },
};

/* the conditions of the branches: 2xh, and 10h 2xh for the long ones */
static const struct { const char *cc; int op; } CC[] = {
    { "RA", 0x20 }, { "RN", 0x21 }, { "HI", 0x22 }, { "LS", 0x23 }, { "CC", 0x24 }, { "HS", 0x24 }, { "CS", 0x25 },
    { "LO", 0x25 }, { "NE", 0x26 }, { "EQ", 0x27 }, { "VC", 0x28 }, { "VS", 0x29 }, { "PL", 0x2A }, { "MI", 0x2B },
    { "GE", 0x2C }, { "LT", 0x2D }, { "GT", 0x2E }, { "LE", 0x2F },
};

static int find(const char *mn, Op *o)
{
    size_t i;
    int l = mn[0] == 'L' && mn[1] == 'B';
    for (i = 0; i < sizeof OPS / sizeof OPS[0]; i++)
        if (!strcmp(OPS[i].mn, mn)) { *o = OPS[i]; return 1; }
    if (mn[l] != 'B') return 0;
    for (i = 0; i < sizeof CC / sizeof CC[0]; i++)
        if (!strcmp(CC[i].cc, mn + l + 1)) {
            o->mn = mn;
            o->op = CC[i].op | (l ? 0x1000 : 0);
            o->kind = l ? K_LBRANCH : K_BRANCH;
            return 1;
        }
    return 0;
}

static void opcode(Asm *a, int op) { if (op > 0xFF) asm_byte(a, op >> 8); asm_byte(a, op & 0xFF); }

/* a register's number in TFR and EXG, and its bit in PSHS...; -1: none */
static int reg_number(const char *s, int *bit)
{
    static const struct { const char *n; int r, bit; } R[] = {
        { "D", 0, 0x06 }, { "X", 1, 0x10 }, { "Y", 2, 0x20 }, { "U", 3, 0x40 }, { "S", 4, 0x40 }, { "PC", 5, 0x80 },
        { "A", 8, 0x02 }, { "B", 9, 0x04 }, { "CC", 10, 0x01 }, { "DP", 11, 0x08 },
    };
    size_t i;
    for (i = 0; i < sizeof R / sizeof R[0]; i++)
        if (asm_ieq(s, R[i].n)) { if (bit) *bit = R[i].bit; return R[i].r; }
    return -1;
}

/* X Y U S, as the postbyte has them; -1: none */
static int index_reg(int c)
{
    const char *s = "XYUS", *p = c ? strchr(s, toupper(c)) : NULL;
    return p ? (int)(p - s) : -1;
}

/* the form of a value that may only grow from pass to pass: 0 for the shortest */
static int grown(Asm *a, int form)
{
    if (asm_flag(a) > form) return asm_flag(a);
    if (!asm_final(a) && asm_flag(a) != form) asm_set_flag(a, form);
    return form;
}

/* the offset of OFF,R: post the postbyte's bits 5-7 and 4, for a 16-bit offset 9 and an 8-bit
 * one 8 are added; pcr: from the address after the operand, whose first byte is at asm_here() */
static void offset(Asm *a, const char *text, int post, int pcr)
{
    int force = *text == '<' ? 2 : *text == '>' ? 3 : 0, form;
    AVal v = asm_expr(a, force ? text + 1 : text);
    long long d = v.v;
    if (pcr) {
        d = v.v - (long long)(asm_here(a) + 2);
        form = force ? force : v.known && d >= -128 && d <= 127 ? 2 : 3;
    } else if (force) form = force;
    else if (!v.known) form = 3;
    else form = d == 0 ? 0 : d >= -16 && d <= 15 && !(post & 0x10) ? 1 : d >= -128 && d <= 127 ? 2 : 3;
    if (!force) form = grown(a, form);
    if (form == 1 && post & 0x10) form = 2;
    if (form == 0) asm_byte(a, post | 0x84);
    else if (form == 1) asm_byte(a, (post & 0x60) | (int)(d & 0x1F));
    else if (form == 2) {
        asm_byte(a, post | (pcr ? 0x8C : 0x88));
        v.v = d;
        asm_range(a, v, -128, 127, "offset");
        asm_byte(a, (int)(d & 0xFF));
    } else {
        if (pcr) d = v.v - (long long)(asm_here(a) + 3);
        asm_byte(a, post | (pcr ? 0x8D : 0x89));
        if (!pcr) asm_range(a, v, -32768, 65535, "offset");
        asm_word(a, d & 0xFFFF, 1, 2);
    }
}

/* an indexed or indirect operand, its postbyte and what follows it; 0 if it is neither.
 * op: the opcode of the indexed form, written first */
static int indexed(Asm *a, const char *ops, int op)
{
    static char part[3][ASM_MAX_TEXT + 1];
    char text[ASM_MAX_TEXT + 1];
    size_t len = strlen(ops);
    int ind = 0, n, r, up = 0, down = 0, c;
    const char *s;
    if (len > ASM_MAX_TEXT) { asm_error(a, "an operand is too long (more than %d characters)", ASM_MAX_TEXT); return 1; }
    strcpy(text, ops);
    if (text[0] == '[') {
        if (text[len - 1] != ']') { asm_error(a, "] expected: %s", ops); return 1; }
        text[len - 1] = 0;
        memmove(text, text + 1, len - 1);
        ind = 0x10;
    }
    n = asm_split(a, text, part, 3);
    if (n < 0) return 1;
    if (n == 1 && ind) {                                    /* [EXPR] */
        AVal v;
        opcode(a, op);
        asm_byte(a, 0x9F);
        v = asm_expr(a, part[0][0] == '>' ? part[0] + 1 : part[0]);
        asm_range(a, v, -32768, 65535, "address");
        asm_word(a, v.v, 1, 2);
        return 1;
    }
    if (n != 2) {
        if (n < 2) return 0;
        asm_error(a, "too many operands: %s", ops);
        return 1;
    }
    opcode(a, op);
    s = part[1];
    if (asm_ieq(s, "PCR") || asm_ieq(s, "PC")) { offset(a, part[0], ind, 1); return 1; }
    while (*s == '-') { s++; down++; }
    r = index_reg((unsigned char)*s);
    if (r >= 0) s++;
    while (*s == '+') { s++; up++; }
    if (r < 0 || *s || up > 2 || down > 2 || (up && down)) { asm_error(a, "bad index: %s", part[1]); return 1; }
    r = r << 5 | ind;
    if (up || down) {
        if (*part[0]) { asm_error(a, "no offset with %s", part[1]); return 1; }
        if (ind && up + down == 1) { asm_error(a, "[%s] counts by 2: %s%s", part[1], up ? "" : "--", up ? "++" : ""); return 1; }
        asm_byte(a, 0x80 | r | (up == 1 ? 0 : up == 2 ? 1 : down == 1 ? 2 : 3));
        return 1;
    }
    c = part[0][0] && !part[0][1] ? toupper((unsigned char)part[0][0]) : 0;
    if (!part[0][0]) asm_byte(a, 0x84 | r);
    else if (c == 'A' || c == 'B' || c == 'D') asm_byte(a, 0x80 | r | (c == 'B' ? 5 : c == 'A' ? 6 : 11));
    else offset(a, part[0], r, 0);
    return 1;
}

static void memory(Asm *a, const char *ops, int direct, int index, int extended)
{
    int dp = asm_page(a);
    int force = *ops == '<' ? 1 : *ops == '>' ? 2 : 0, ext;
    AVal v;
    if (!*ops) { asm_error(a, "an operand expected"); return; }
    if (indexed(a, ops, index)) return;
    v = asm_expr(a, force ? ops + 1 : ops);
    ext = force ? force == 2 : grown(a, !(v.known && v.v >= 0 && v.v >> 8 == dp));
    opcode(a, ext ? extended : direct);
    if (ext) { asm_range(a, v, -32768, 65535, "address"); asm_word(a, v.v, 1, 2); }
    else {
        if (v.v < 0 || (v.v >> 8 != dp && v.v > 0xFF)) asm_error(a, "%s is not in the direct page", ops);
        asm_byte(a, (int)(v.v & 0xFF));
    }
}

static void branch(Asm *a, const Op *o, const char *ops)
{
    AVal t = asm_expr(a, ops);
    long long d = t.v - (long long)(asm_pc(a) + 2);
    int far = o->kind == K_LBRANCH;
    if (far) {
        opcode(a, o->op);
        d = t.v - (long long)(asm_here(a) + 2);
        asm_word(a, d & 0xFFFF, 1, 2);
        return;
    }
    if (asm_flag(a)) {
        char text[ASM_MAX_TEXT + 64];
        if (o->op == 0x20 || o->op == 0x8D) {
            asm_byte(a, o->op == 0x20 ? 0x7E : 0xBD);
            asm_word(a, t.v, 1, 2);
            snprintf(text, sizeof text, "%s     %s", o->op == 0x20 ? "jmp" : "jsr", ops);
        } else {
            size_t i;
            opcode(a, 0x1000 | o->op);
            asm_word(a, (d - 2) & 0xFFFF, 1, 2);
            for (i = 0; CC[i].op != o->op; i++) { }
            snprintf(text, sizeof text, "lb%c%c    %s", tolower((unsigned char)CC[i].cc[0]), tolower((unsigned char)CC[i].cc[1]), ops);
        }
        asm_rewrite(a, text);
        return;
    }
    asm_byte(a, o->op);
    asm_byte(a, (int)(d & 0xFF));
    if (d >= -128 && d <= 127) return;
    if (asm_final(a)) asm_error(a, "branch out of range: %lld", d);
    else if (t.known) asm_set_flag(a, 1);                   /* from the next pass on */
}

static int m6809_insn(Asm *a, const char *mn, const char *ops)
{
    static char args[9][ASM_MAX_TEXT + 1];
    int n, i, mask = 0, r, r2;
    AVal v;
    Op o;
    if (!strcmp(mn, "SETDP")) {
        v = asm_expr(a, ops);
        asm_range(a, v, 0, 255, "page");
        asm_set_page(a, (int)(v.v & 255));
        return 1;
    }
    if (!find(mn, &o)) return 0;
    switch (o.kind) {
    case K_INH:
        if (*ops) asm_error(a, "%s takes no operand: %s", mn, ops);
        opcode(a, o.op);
        return 1;
    case K_R8: case K_R16: case K_ST: case K_CC:
        if (*ops == '#') {
            int word = o.kind == K_R16;
            if (o.kind == K_ST) { asm_error(a, "%s does not take an immediate: %s", mn, ops); return 1; }
            opcode(a, o.op);
            v = asm_expr(a, ops + 1);
            asm_range(a, v, word ? -32768 : -128, word ? 65535 : 255, word ? "word" : "byte");
            asm_word(a, v.v, 1, word ? 2 : 1);
            return 1;
        }
        if (o.kind == K_CC) { asm_error(a, "%s takes an immediate: %s", mn, ops); return 1; }
        memory(a, ops, o.op + 0x10, o.op + 0x20, o.op + 0x30);
        return 1;
    case K_RMW:
        if (*ops == '#') { asm_error(a, "%s does not take an immediate: %s", mn, ops); return 1; }
        memory(a, ops, o.op, o.op + 0x60, o.op + 0x70);
        return 1;
    case K_LEA:
        if (!indexed(a, ops, o.op)) asm_error(a, "%s takes an indexed operand: %s", mn, ops);
        return 1;
    case K_STACK:
        n = asm_split(a, ops, args, 8);
        if (n < 0) return 1;
        for (i = 0; i < n && i < 8; i++) {
            int bit = 0;
            r = reg_number(args[i], &bit);
            if (r < 0 || r == (mn[3] == 'S' ? 4 : 3)) { asm_error(a, "%s does not take %s", mn, args[i]); return 1; }
            mask |= bit;
        }
        if (!mask || n > 8) asm_error(a, "%s takes registers: %s", mn, ops);
        asm_byte(a, o.op);
        asm_byte(a, mask);
        return 1;
    case K_PAIR:
        n = asm_split(a, ops, args, 2);
        if (n < 0) return 1;
        r = n == 2 ? reg_number(args[0], NULL) : -1;
        r2 = n == 2 ? reg_number(args[1], NULL) : -1;
        if (r < 0 || r2 < 0 || (r < 8) != (r2 < 8)) { asm_error(a, "%s takes two registers of one size: %s", mn, ops); return 1; }
        asm_byte(a, o.op);
        asm_byte(a, r << 4 | r2);
        return 1;
    default:
        branch(a, &o, ops);
        return 1;
    }
}

const AsmCpu asm_cpu_6809 = { "6809", DIALECT_MOTOROLA, 1, 0xFFFF, m6809_insn, NULL };
