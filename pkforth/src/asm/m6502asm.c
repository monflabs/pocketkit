/* m6502asm.c - the 6502 in pkforth's assembler: MOS Technology's mnemonics and operands, in
 * the syntax of TASM, the Telemark assembler, with its 6502 table (TASM65.TAB): .ORG, .BYTE,
 * .WORD, .TEXT, .BLOCK, .EQU, expressions evaluated from left to right. The 151 opcodes of
 * the NMOS 6502 (none of the 65C02's), as MOS's programming manual gives them;
 * tests/asm_check.py checks them against Ghidra's SLEIGH description of the 6502.
 *
 * Operands:
 *   (none), A                       implied, accumulator: CLC, ASL A, ASL
 *   #EXPR                           immediate: LDA #12, LDA #V >> 8, LDA #V & $FF
 *   EXPR                            zero page or absolute: LDA $12, STA COUNT
 *   EXPR,X  EXPR,Y                  indexed: LDA TAB,X, LDX $10,Y
 *   (EXPR,X)  (EXPR),Y              indexed indirect, indirect indexed (EXPR in the zero page)
 *   (EXPR)                          JMP's indirect address
 *   Bcc EXPR                        cc: CC CS EQ NE MI PL VC VS. When the target is more than
 *                                   127 bytes away, the opposite branch over a JMP, and the
 *                                   source is rewritten so (asm_rewrite)
 *
 * The zero page: an address operand takes the zero-page form (2 bytes) when its value is
 * known in the pass that first sees it, and below 100h; otherwise, or once it has grown past
 * FFh, the absolute form (3 bytes), which then sticks to the statement so that the passes
 * settle. Equates of zero-page addresses are written before the code that uses them. */
#include "asm.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

enum { M_IMP, M_ACC, M_IMM, M_ZP, M_ZPX, M_ZPY, M_ABS, M_ABX, M_ABY, M_IND, M_IZX, M_IZY, M_REL, M_N };

/* the opcode of each mode, -1 where the instruction has none */
typedef struct { const char *mn; short op[M_N]; } Op;

#define _ -1
static const Op OPS[] = {
    /*            IMP   ACC   IMM   ZP    ZPX   ZPY   ABS   ABX   ABY   IND   IZX   IZY   REL */
    { "ADC", {    _,    _, 0x69, 0x65, 0x75,    _, 0x6D, 0x7D, 0x79,    _, 0x61, 0x71,    _ } },
    { "AND", {    _,    _, 0x29, 0x25, 0x35,    _, 0x2D, 0x3D, 0x39,    _, 0x21, 0x31,    _ } },
    { "ASL", {    _, 0x0A,    _, 0x06, 0x16,    _, 0x0E, 0x1E,    _,    _,    _,    _,    _ } },
    { "BCC", {    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _, 0x90 } },
    { "BCS", {    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _, 0xB0 } },
    { "BEQ", {    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _, 0xF0 } },
    { "BIT", {    _,    _,    _, 0x24,    _,    _, 0x2C,    _,    _,    _,    _,    _,    _ } },
    { "BMI", {    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _, 0x30 } },
    { "BNE", {    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _, 0xD0 } },
    { "BPL", {    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _, 0x10 } },
    { "BRK", { 0x00,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "BVC", {    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _, 0x50 } },
    { "BVS", {    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _, 0x70 } },
    { "CLC", { 0x18,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "CLD", { 0xD8,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "CLI", { 0x58,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "CLV", { 0xB8,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "CMP", {    _,    _, 0xC9, 0xC5, 0xD5,    _, 0xCD, 0xDD, 0xD9,    _, 0xC1, 0xD1,    _ } },
    { "CPX", {    _,    _, 0xE0, 0xE4,    _,    _, 0xEC,    _,    _,    _,    _,    _,    _ } },
    { "CPY", {    _,    _, 0xC0, 0xC4,    _,    _, 0xCC,    _,    _,    _,    _,    _,    _ } },
    { "DEC", {    _,    _,    _, 0xC6, 0xD6,    _, 0xCE, 0xDE,    _,    _,    _,    _,    _ } },
    { "DEX", { 0xCA,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "DEY", { 0x88,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "EOR", {    _,    _, 0x49, 0x45, 0x55,    _, 0x4D, 0x5D, 0x59,    _, 0x41, 0x51,    _ } },
    { "INC", {    _,    _,    _, 0xE6, 0xF6,    _, 0xEE, 0xFE,    _,    _,    _,    _,    _ } },
    { "INX", { 0xE8,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "INY", { 0xC8,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "JMP", {    _,    _,    _,    _,    _,    _, 0x4C,    _,    _, 0x6C,    _,    _,    _ } },
    { "JSR", {    _,    _,    _,    _,    _,    _, 0x20,    _,    _,    _,    _,    _,    _ } },
    { "LDA", {    _,    _, 0xA9, 0xA5, 0xB5,    _, 0xAD, 0xBD, 0xB9,    _, 0xA1, 0xB1,    _ } },
    { "LDX", {    _,    _, 0xA2, 0xA6,    _, 0xB6, 0xAE,    _, 0xBE,    _,    _,    _,    _ } },
    { "LDY", {    _,    _, 0xA0, 0xA4, 0xB4,    _, 0xAC, 0xBC,    _,    _,    _,    _,    _ } },
    { "LSR", {    _, 0x4A,    _, 0x46, 0x56,    _, 0x4E, 0x5E,    _,    _,    _,    _,    _ } },
    { "NOP", { 0xEA,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "ORA", {    _,    _, 0x09, 0x05, 0x15,    _, 0x0D, 0x1D, 0x19,    _, 0x01, 0x11,    _ } },
    { "PHA", { 0x48,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "PHP", { 0x08,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "PLA", { 0x68,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "PLP", { 0x28,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "ROL", {    _, 0x2A,    _, 0x26, 0x36,    _, 0x2E, 0x3E,    _,    _,    _,    _,    _ } },
    { "ROR", {    _, 0x6A,    _, 0x66, 0x76,    _, 0x6E, 0x7E,    _,    _,    _,    _,    _ } },
    { "RTI", { 0x40,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "RTS", { 0x60,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "SBC", {    _,    _, 0xE9, 0xE5, 0xF5,    _, 0xED, 0xFD, 0xF9,    _, 0xE1, 0xF1,    _ } },
    { "SEC", { 0x38,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "SED", { 0xF8,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "SEI", { 0x78,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "STA", {    _,    _,    _, 0x85, 0x95,    _, 0x8D, 0x9D, 0x99,    _, 0x81, 0x91,    _ } },
    { "STX", {    _,    _,    _, 0x86,    _, 0x96, 0x8E,    _,    _,    _,    _,    _,    _ } },
    { "STY", {    _,    _,    _, 0x84, 0x94,    _, 0x8C,    _,    _,    _,    _,    _,    _ } },
    { "TAX", { 0xAA,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "TAY", { 0xA8,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "TSX", { 0xBA,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "TXA", { 0x8A,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "TXS", { 0x9A,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
    { "TYA", { 0x98,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _,    _ } },
};
#undef _

static const Op *find(const char *mn)
{
    size_t i;
    for (i = 0; i < sizeof OPS / sizeof OPS[0]; i++)
        if (!strcmp(OPS[i].mn, mn)) return &OPS[i];
    return NULL;
}

/* the branches and their opposites */
static const char *opposite(const char *mn)
{
    static const char *const pairs[][2] = {
        { "BCC", "BCS" }, { "BEQ", "BNE" }, { "BMI", "BPL" }, { "BVC", "BVS" },
    };
    size_t i;
    for (i = 0; i < sizeof pairs / sizeof pairs[0]; i++) {
        if (!strcmp(mn, pairs[i][0])) return pairs[i][1];
        if (!strcmp(mn, pairs[i][1])) return pairs[i][0];
    }
    return NULL;
}

static void branch(Asm *a, const Op *o, const char *target)
{
    AVal t = asm_expr(a, target);
    long long d = t.v - (long long)(asm_pc(a) + 2);
    if (asm_flag(a)) {                                          /* long: the opposite over a JMP */
        char text[600];
        const char *opp = opposite(o->mn);
        asm_byte(a, find(opp)->op[M_REL]);
        asm_byte(a, 3);
        asm_byte(a, 0x4C);
        asm_range(a, t, 0, 0xFFFF, "address");
        asm_word(a, t.v, 0, 2);
        snprintf(text, sizeof text, "%-7s *+5\nJMP     %s", opp, target);
        asm_rewrite(a, text);
        return;
    }
    if (d >= -128 && d <= 127) { asm_byte(a, o->op[M_REL]); asm_byte(a, (int)(d & 0xFF)); return; }
    if (!t.known || asm_final(a)) {
        if (asm_final(a)) asm_error(a, "branch out of range: %lld", d);
        asm_byte(a, o->op[M_REL]);
        asm_byte(a, 0);
        return;
    }
    asm_set_flag(a, 1);                                         /* from the next pass on: 5 bytes */
    asm_byte(a, o->op[M_REL]);
    asm_byte(a, 0);
}

/* "X" or "Y" after a comma: the index register, else 0 */
static int index_reg(const char *s)
{
    while (*s == ' ') s++;
    if ((*s == 'X' || *s == 'x' || *s == 'Y' || *s == 'y') && !isalnum((unsigned char)s[1]) && s[1] != '_') {
        const char *e = s + 1;
        while (*e == ' ') e++;
        if (!*e) return toupper((unsigned char)*s);
    }
    return 0;
}

/* (A,B): parentheses around two operands, (EXPR,X) */
static int wrapped_pair(Asm *a, const char *s)
{
    static char in2[3][ASM_MAX_TEXT + 1];
    char inner[ASM_MAX_TEXT + 1];
    size_t m = strlen(s);
    memcpy(inner, s + 1, m - 2);
    inner[m - 2] = 0;
    return asm_split(a, inner, in2, 2) == 2;
}

static int m6502_insn(Asm *a, const char *mn, const char *ops)
{
    static char args[4][ASM_MAX_TEXT + 1];
    const Op *o = find(mn);
    int n, mode = -1, zp_mode = -1, abs_mode = -1, k;
    const char *e = NULL;
    char inner[ASM_MAX_TEXT + 1];
    AVal v;
    if (!o) return 0;
    if (o->op[M_REL] >= 0) {
        n = asm_split(a, ops, args, 3);
        if (n < 0) return 1;
        if (n != 1) { asm_error(a, "%s takes a target", mn); return 1; }
        branch(a, o, args[0]);
        return 1;
    }
    n = asm_split(a, ops, args, 3);
    if (n < 0) return 1;
    if (n == 0 || (n == 1 && asm_ieq(args[0], "A") && o->op[M_ACC] >= 0)) {
        mode = o->op[M_IMP] >= 0 ? M_IMP : o->op[M_ACC] >= 0 ? M_ACC : -1;
        if (mode < 0) { asm_error(a, "%s needs an operand", mn); return 1; }
        asm_byte(a, o->op[mode]);
        return 1;
    }
    if (n == 1 && args[0][0] == '#') {
        if (o->op[M_IMM] < 0) { asm_error(a, "%s does not take an immediate: %s", mn, ops); return 1; }
        asm_byte(a, o->op[M_IMM]);
        v = asm_expr(a, args[0] + 1);
        asm_range(a, v, -128, 255, "byte");
        asm_byte(a, (int)(v.v & 0xFF));
        return 1;
    }
    if (n == 1 && asm_wrapped(args[0]) && !wrapped_pair(a, args[0])) {   /* (EXPR): JMP (ind) */
        size_t m = strlen(args[0]);
        memcpy(inner, args[0] + 1, m - 2);
        inner[m - 2] = 0;
        if (o->op[M_IND] < 0) { asm_error(a, "%s does not take an indirect address: %s", mn, ops); return 1; }
        asm_byte(a, o->op[M_IND]);
        v = asm_expr(a, inner);
        asm_range(a, v, 0, 0xFFFF, "address");
        asm_word(a, v.v, 0, 2);
        return 1;
    }
    if (n == 2 && asm_wrapped(args[0]) && index_reg(args[1]) == 'Y') {     /* (EXPR),Y */
        size_t m = strlen(args[0]);
        memcpy(inner, args[0] + 1, m - 2);
        inner[m - 2] = 0;
        mode = M_IZY;
        e = inner;
    } else if (n == 1 && args[0][0] == '(') {                 /* (EXPR,X) */
        static char in2[3][ASM_MAX_TEXT + 1];
        size_t m = strlen(args[0]);
        if (args[0][m - 1] != ')') { asm_error(a, "bad operand: %s", ops); return 1; }
        memcpy(inner, args[0] + 1, m - 2);
        inner[m - 2] = 0;
        k = asm_split(a, inner, in2, 2);
        if (k < 0) return 1;
        if (k != 2 || index_reg(in2[1]) != 'X') { asm_error(a, "bad operand: %s", ops); return 1; }
        mode = M_IZX;
        strcpy(inner, in2[0]);
        e = inner;
    } else if (n == 2) {                                      /* EXPR,X  EXPR,Y */
        int r = index_reg(args[1]);
        if (!r) { asm_error(a, "bad index: %s", args[1]); return 1; }
        zp_mode = r == 'X' ? M_ZPX : M_ZPY;
        abs_mode = r == 'X' ? M_ABX : M_ABY;
        e = args[0];
    } else if (n == 1) {                                      /* EXPR */
        zp_mode = M_ZP;
        abs_mode = M_ABS;
        e = args[0];
    } else { asm_error(a, "too many operands: %s", ops); return 1; }
    v = asm_expr(a, e);
    if (mode == M_IZX || mode == M_IZY) {
        if (o->op[mode] < 0) { asm_error(a, "%s does not take this operand: %s", mn, ops); return 1; }
        asm_byte(a, o->op[mode]);
        asm_range(a, v, 0, 255, "zero-page address");
        asm_byte(a, (int)(v.v & 0xFF));
        return 1;
    }
    /* the zero-page form when the instruction has one, the value is known and below 100h, and
       the statement has not grown before */
    if (o->op[zp_mode] >= 0 && !asm_flag(a)) {
        if (v.known && v.v >= 0 && v.v <= 0xFF) {
            asm_byte(a, o->op[zp_mode]);
            asm_byte(a, (int)v.v);
            return 1;
        }
        if (o->op[abs_mode] < 0) {                            /* STX zp,Y and STY zp,X: none longer */
            if (asm_final(a) || v.known) asm_error(a, "%s takes a zero-page address here: %s", mn, ops);
            asm_byte(a, o->op[zp_mode]);
            asm_byte(a, 0);
            return 1;
        }
        if (!asm_final(a)) asm_set_flag(a, 1);
    }
    if (o->op[abs_mode] < 0) { asm_error(a, "%s does not take this operand: %s", mn, ops); return 1; }
    asm_byte(a, o->op[abs_mode]);
    asm_range(a, v, 0, 0xFFFF, "address");
    asm_word(a, v.v, 0, 2);
    return 1;
}

const AsmCpu asm_cpu_6502 = { "6502", DIALECT_TASM, 0, 0xFFFF, m6502_insn, NULL };
