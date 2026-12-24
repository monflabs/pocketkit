/* lh5801asm.c - the LH5801 (Sharp PC-1500) in pkforth's assembler: Sharp's mnemonics in the
 * syntax of TASM with Jeff Birt's LH5801 table (TASM5801.TAB, github.com/Jeff-Birt/
 * TASM_vsCode_Extension). The encodings are those of MAME's LH5801 disassembler
 * (src/devices/cpu/lh5801/5801dasm.cpp, Peter Trauner, BSD-3-Clause).
 *
 * Operands:
 *   A XL XH YL YH UL UH X Y U S P    registers: LDA XL, STA YH, INC X, PSH U, LDX S, STX S
 *   (X) (Y) (U), #(X) #(Y) #(U)      memory at a register: ME0, or ME1 with #
 *   (EXPR), #(EXPR)                  memory at an address: LDA ($7875), STA #($F001)
 *   R,EXPR                           an immediate: LDI A,12, LDI XH,(V >> 8), LDI S,$7FFF
 *   (R),EXPR (EXPR),EXPR             a memory immediate: ANI (X),$0F, ADI ($7875),6 (and #(...))
 *   JMP EXPR, SJP EXPR               JMP (EXPR) and SJP (EXPR) are the same
 *   Bcc EXPR, BCH EXPR               cc: CR CS ZR ZS HR HS VR VS. The forward or the backward
 *                                    opcode, as TASM's R4 rule picks it; when the target is
 *                                    more than 255 bytes away, the opposite branch over a JMP
 *                                    (BCH: a JMP), and the source is rewritten so (asm_rewrite)
 *   LOP UL,EXPR                      backward, at most 255 bytes
 *   VEJ (C0)..VEJ (FE), VMJ (n), Vcc (n)   the vectored calls of the table at FF00h */
#include "asm.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

enum { M_IMP, M_REG, M_REGIMM, M_REGIMM16, M_ME0, M_ME1, M_ABS, M_ME1ABS, M_IMM, M_ME0IMM, M_ME1IMM,
       M_ABSIMM, M_ME1ABSIMM, M_IMM16, M_RELP, M_RELM, M_VEC };

typedef struct { const char *mn; int mode; const char *reg; int n; unsigned char op[2]; } Op;

static const Op OPS[] = {
    { "ADC", M_ABS, "", 1, { 0xA3 } },
    { "ADC", M_ME0, "U", 1, { 0x23 } },
    { "ADC", M_ME0, "X", 1, { 0x03 } },
    { "ADC", M_ME0, "Y", 1, { 0x13 } },
    { "ADC", M_ME1, "U", 2, { 0xFD, 0x23 } },
    { "ADC", M_ME1, "X", 2, { 0xFD, 0x03 } },
    { "ADC", M_ME1, "Y", 2, { 0xFD, 0x13 } },
    { "ADC", M_ME1ABS, "", 2, { 0xFD, 0xA3 } },
    { "ADC", M_REG, "UH", 1, { 0xA2 } },
    { "ADC", M_REG, "UL", 1, { 0x22 } },
    { "ADC", M_REG, "XH", 1, { 0x82 } },
    { "ADC", M_REG, "XL", 1, { 0x02 } },
    { "ADC", M_REG, "YH", 1, { 0x92 } },
    { "ADC", M_REG, "YL", 1, { 0x12 } },
    { "ADI", M_ABSIMM, "", 1, { 0xEF } },
    { "ADI", M_ME0IMM, "U", 1, { 0x6F } },
    { "ADI", M_ME0IMM, "X", 1, { 0x4F } },
    { "ADI", M_ME0IMM, "Y", 1, { 0x5F } },
    { "ADI", M_ME1ABSIMM, "", 2, { 0xFD, 0xEF } },
    { "ADI", M_ME1IMM, "U", 2, { 0xFD, 0x6F } },
    { "ADI", M_ME1IMM, "X", 2, { 0xFD, 0x4F } },
    { "ADI", M_ME1IMM, "Y", 2, { 0xFD, 0x5F } },
    { "ADI", M_REGIMM, "A", 1, { 0xB3 } },
    { "ADR", M_REG, "U", 2, { 0xFD, 0xEA } },
    { "ADR", M_REG, "X", 2, { 0xFD, 0xCA } },
    { "ADR", M_REG, "Y", 2, { 0xFD, 0xDA } },
    { "AEX", M_IMP, "", 1, { 0xF1 } },
    { "AM0", M_IMP, "", 2, { 0xFD, 0xCE } },
    { "AM1", M_IMP, "", 2, { 0xFD, 0xDE } },
    { "AND", M_ABS, "", 1, { 0xA9 } },
    { "AND", M_ME0, "U", 1, { 0x29 } },
    { "AND", M_ME0, "X", 1, { 0x09 } },
    { "AND", M_ME0, "Y", 1, { 0x19 } },
    { "AND", M_ME1, "U", 2, { 0xFD, 0x29 } },
    { "AND", M_ME1, "X", 2, { 0xFD, 0x09 } },
    { "AND", M_ME1, "Y", 2, { 0xFD, 0x19 } },
    { "AND", M_ME1ABS, "", 2, { 0xFD, 0xA9 } },
    { "ANI", M_ABSIMM, "", 1, { 0xE9 } },
    { "ANI", M_ME0IMM, "U", 1, { 0x69 } },
    { "ANI", M_ME0IMM, "X", 1, { 0x49 } },
    { "ANI", M_ME0IMM, "Y", 1, { 0x59 } },
    { "ANI", M_ME1ABSIMM, "", 2, { 0xFD, 0xE9 } },
    { "ANI", M_ME1IMM, "U", 2, { 0xFD, 0x69 } },
    { "ANI", M_ME1IMM, "X", 2, { 0xFD, 0x49 } },
    { "ANI", M_ME1IMM, "Y", 2, { 0xFD, 0x59 } },
    { "ANI", M_REGIMM, "A", 1, { 0xB9 } },
    { "ATP", M_IMP, "", 2, { 0xFD, 0xCC } },
    { "ATT", M_IMP, "", 2, { 0xFD, 0xEC } },
    { "BCH", M_RELM, "", 1, { 0x9E } },
    { "BCH", M_RELP, "", 1, { 0x8E } },
    { "BCR", M_RELM, "", 1, { 0x91 } },
    { "BCR", M_RELP, "", 1, { 0x81 } },
    { "BCS", M_RELM, "", 1, { 0x93 } },
    { "BCS", M_RELP, "", 1, { 0x83 } },
    { "BHR", M_RELM, "", 1, { 0x95 } },
    { "BHR", M_RELP, "", 1, { 0x85 } },
    { "BHS", M_RELM, "", 1, { 0x97 } },
    { "BHS", M_RELP, "", 1, { 0x87 } },
    { "BII", M_ABSIMM, "", 1, { 0xED } },
    { "BII", M_ME0IMM, "U", 1, { 0x6D } },
    { "BII", M_ME0IMM, "X", 1, { 0x4D } },
    { "BII", M_ME0IMM, "Y", 1, { 0x5D } },
    { "BII", M_ME1ABSIMM, "", 2, { 0xFD, 0xED } },
    { "BII", M_ME1IMM, "U", 2, { 0xFD, 0x6D } },
    { "BII", M_ME1IMM, "X", 2, { 0xFD, 0x4D } },
    { "BII", M_ME1IMM, "Y", 2, { 0xFD, 0x5D } },
    { "BII", M_REGIMM, "A", 1, { 0xBF } },
    { "BIT", M_ABS, "", 1, { 0xAF } },
    { "BIT", M_ME0, "U", 1, { 0x2F } },
    { "BIT", M_ME0, "X", 1, { 0x0F } },
    { "BIT", M_ME0, "Y", 1, { 0x1F } },
    { "BIT", M_ME1, "U", 2, { 0xFD, 0x2F } },
    { "BIT", M_ME1, "X", 2, { 0xFD, 0x0F } },
    { "BIT", M_ME1, "Y", 2, { 0xFD, 0x1F } },
    { "BIT", M_ME1ABS, "", 2, { 0xFD, 0xAF } },
    { "BVR", M_RELM, "", 1, { 0x9D } },
    { "BVR", M_RELP, "", 1, { 0x8D } },
    { "BVS", M_RELM, "", 1, { 0x9F } },
    { "BVS", M_RELP, "", 1, { 0x8F } },
    { "BZR", M_RELM, "", 1, { 0x99 } },
    { "BZR", M_RELP, "", 1, { 0x89 } },
    { "BZS", M_RELM, "", 1, { 0x9B } },
    { "BZS", M_RELP, "", 1, { 0x8B } },
    { "CDV", M_IMP, "", 2, { 0xFD, 0x8E } },
    { "CIN", M_IMP, "", 1, { 0xF7 } },
    { "CPA", M_ABS, "", 1, { 0xA7 } },
    { "CPA", M_ME0, "U", 1, { 0x27 } },
    { "CPA", M_ME0, "X", 1, { 0x07 } },
    { "CPA", M_ME0, "Y", 1, { 0x17 } },
    { "CPA", M_ME1, "U", 2, { 0xFD, 0x27 } },
    { "CPA", M_ME1, "X", 2, { 0xFD, 0x07 } },
    { "CPA", M_ME1, "Y", 2, { 0xFD, 0x17 } },
    { "CPA", M_ME1ABS, "", 2, { 0xFD, 0xA7 } },
    { "CPA", M_REG, "UH", 1, { 0xA6 } },
    { "CPA", M_REG, "UL", 1, { 0x26 } },
    { "CPA", M_REG, "XH", 1, { 0x86 } },
    { "CPA", M_REG, "XL", 1, { 0x06 } },
    { "CPA", M_REG, "YH", 1, { 0x96 } },
    { "CPA", M_REG, "YL", 1, { 0x16 } },
    { "CPI", M_REGIMM, "A", 1, { 0xB7 } },
    { "CPI", M_REGIMM, "UH", 1, { 0x6C } },
    { "CPI", M_REGIMM, "UL", 1, { 0x6E } },
    { "CPI", M_REGIMM, "XH", 1, { 0x4C } },
    { "CPI", M_REGIMM, "XL", 1, { 0x4E } },
    { "CPI", M_REGIMM, "YH", 1, { 0x5C } },
    { "CPI", M_REGIMM, "YL", 1, { 0x5E } },
    { "DCA", M_ME0, "U", 1, { 0xAC } },
    { "DCA", M_ME0, "X", 1, { 0x8C } },
    { "DCA", M_ME0, "Y", 1, { 0x9C } },
    { "DCA", M_ME1, "U", 2, { 0xFD, 0xAC } },
    { "DCA", M_ME1, "X", 2, { 0xFD, 0x8C } },
    { "DCA", M_ME1, "Y", 2, { 0xFD, 0x9C } },
    { "DCS", M_ME0, "U", 1, { 0x2C } },
    { "DCS", M_ME0, "X", 1, { 0x0C } },
    { "DCS", M_ME0, "Y", 1, { 0x1C } },
    { "DCS", M_ME1, "U", 2, { 0xFD, 0x2C } },
    { "DCS", M_ME1, "X", 2, { 0xFD, 0x0C } },
    { "DCS", M_ME1, "Y", 2, { 0xFD, 0x1C } },
    { "DEC", M_REG, "A", 1, { 0xDF } },
    { "DEC", M_REG, "U", 1, { 0x66 } },
    { "DEC", M_REG, "UH", 2, { 0xFD, 0x62 } },
    { "DEC", M_REG, "UL", 1, { 0x62 } },
    { "DEC", M_REG, "X", 1, { 0x46 } },
    { "DEC", M_REG, "XH", 2, { 0xFD, 0x42 } },
    { "DEC", M_REG, "XL", 1, { 0x42 } },
    { "DEC", M_REG, "Y", 1, { 0x56 } },
    { "DEC", M_REG, "YH", 2, { 0xFD, 0x52 } },
    { "DEC", M_REG, "YL", 1, { 0x52 } },
    { "DRL", M_IMP, "", 1, { 0xD7 } },
    { "DRL", M_ME1, "X", 2, { 0xFD, 0xD7 } },
    { "DRR", M_IMP, "", 1, { 0xD3 } },
    { "DRR", M_ME1, "X", 2, { 0xFD, 0xD3 } },
    { "EAI", M_IMM, "", 1, { 0xBD } },
    { "EOR", M_ABS, "", 1, { 0xAD } },
    { "EOR", M_ME0, "U", 1, { 0x2D } },
    { "EOR", M_ME0, "X", 1, { 0x0D } },
    { "EOR", M_ME0, "Y", 1, { 0x1D } },
    { "EOR", M_ME1, "U", 2, { 0xFD, 0x2D } },
    { "EOR", M_ME1, "X", 2, { 0xFD, 0x0D } },
    { "EOR", M_ME1, "Y", 2, { 0xFD, 0x1D } },
    { "EOR", M_ME1ABS, "", 2, { 0xFD, 0xAD } },
    { "HLT", M_IMP, "", 2, { 0xFD, 0xB1 } },
    { "INC", M_REG, "A", 1, { 0xDD } },
    { "INC", M_REG, "U", 1, { 0x64 } },
    { "INC", M_REG, "UH", 2, { 0xFD, 0x60 } },
    { "INC", M_REG, "UL", 1, { 0x60 } },
    { "INC", M_REG, "X", 1, { 0x44 } },
    { "INC", M_REG, "XH", 2, { 0xFD, 0x40 } },
    { "INC", M_REG, "XL", 1, { 0x40 } },
    { "INC", M_REG, "Y", 1, { 0x54 } },
    { "INC", M_REG, "YH", 2, { 0xFD, 0x50 } },
    { "INC", M_REG, "YL", 1, { 0x50 } },
    { "ITA", M_IMP, "", 2, { 0xFD, 0xBA } },
    { "JMP", M_IMM16, "", 1, { 0xBA } },
    { "LDA", M_ABS, "", 1, { 0xA5 } },
    { "LDA", M_ME0, "U", 1, { 0x25 } },
    { "LDA", M_ME0, "X", 1, { 0x05 } },
    { "LDA", M_ME0, "Y", 1, { 0x15 } },
    { "LDA", M_ME1, "U", 2, { 0xFD, 0x25 } },
    { "LDA", M_ME1, "X", 2, { 0xFD, 0x05 } },
    { "LDA", M_ME1, "Y", 2, { 0xFD, 0x15 } },
    { "LDA", M_ME1ABS, "", 2, { 0xFD, 0xA5 } },
    { "LDA", M_REG, "UH", 1, { 0xA4 } },
    { "LDA", M_REG, "UL", 1, { 0x24 } },
    { "LDA", M_REG, "XH", 1, { 0x84 } },
    { "LDA", M_REG, "XL", 1, { 0x04 } },
    { "LDA", M_REG, "YH", 1, { 0x94 } },
    { "LDA", M_REG, "YL", 1, { 0x14 } },
    { "LDE", M_REG, "U", 1, { 0x67 } },
    { "LDE", M_REG, "X", 1, { 0x47 } },
    { "LDE", M_REG, "Y", 1, { 0x57 } },
    { "LDI", M_REGIMM, "A", 1, { 0xB5 } },
    { "LDI", M_REGIMM, "UH", 1, { 0x68 } },
    { "LDI", M_REGIMM, "UL", 1, { 0x6A } },
    { "LDI", M_REGIMM, "XH", 1, { 0x48 } },
    { "LDI", M_REGIMM, "XL", 1, { 0x4A } },
    { "LDI", M_REGIMM, "YH", 1, { 0x58 } },
    { "LDI", M_REGIMM, "YL", 1, { 0x5A } },
    { "LDI", M_REGIMM16, "S", 1, { 0xAA } },
    { "LDX", M_REG, "P", 2, { 0xFD, 0x58 } },
    { "LDX", M_REG, "S", 2, { 0xFD, 0x48 } },
    { "LDX", M_REG, "U", 2, { 0xFD, 0x28 } },
    { "LDX", M_REG, "Y", 2, { 0xFD, 0x18 } },
    { "LIN", M_REG, "U", 1, { 0x65 } },
    { "LIN", M_REG, "X", 1, { 0x45 } },
    { "LIN", M_REG, "Y", 1, { 0x55 } },
    { "LOP", M_RELM, "", 1, { 0x88 } },
    { "NOP", M_IMP, "", 1, { 0x38 } },
    { "OFF", M_IMP, "", 2, { 0xFD, 0x4C } },
    { "ORA", M_ABS, "", 1, { 0xAB } },
    { "ORA", M_ME0, "U", 1, { 0x2B } },
    { "ORA", M_ME0, "X", 1, { 0x0B } },
    { "ORA", M_ME0, "Y", 1, { 0x1B } },
    { "ORA", M_ME1, "U", 2, { 0xFD, 0x2B } },
    { "ORA", M_ME1, "X", 2, { 0xFD, 0x0B } },
    { "ORA", M_ME1, "Y", 2, { 0xFD, 0x1B } },
    { "ORA", M_ME1ABS, "", 2, { 0xFD, 0xAB } },
    { "ORI", M_ABSIMM, "", 1, { 0xEB } },
    { "ORI", M_ME0IMM, "U", 1, { 0x6B } },
    { "ORI", M_ME0IMM, "X", 1, { 0x4B } },
    { "ORI", M_ME0IMM, "Y", 1, { 0x5B } },
    { "ORI", M_ME1ABSIMM, "", 2, { 0xFD, 0xEB } },
    { "ORI", M_ME1IMM, "U", 2, { 0xFD, 0x6B } },
    { "ORI", M_ME1IMM, "X", 2, { 0xFD, 0x4B } },
    { "ORI", M_ME1IMM, "Y", 2, { 0xFD, 0x5B } },
    { "ORI", M_REGIMM, "A", 1, { 0xBB } },
    { "POP", M_REG, "A", 2, { 0xFD, 0x8A } },
    { "POP", M_REG, "U", 2, { 0xFD, 0x2A } },
    { "POP", M_REG, "X", 2, { 0xFD, 0x0A } },
    { "POP", M_REG, "Y", 2, { 0xFD, 0x1A } },
    { "PSH", M_REG, "A", 2, { 0xFD, 0xC8 } },
    { "PSH", M_REG, "U", 2, { 0xFD, 0xA8 } },
    { "PSH", M_REG, "X", 2, { 0xFD, 0x88 } },
    { "PSH", M_REG, "Y", 2, { 0xFD, 0x98 } },
    { "RDP", M_IMP, "", 2, { 0xFD, 0xC0 } },
    { "REC", M_IMP, "", 1, { 0xF9 } },
    { "RIE", M_IMP, "", 2, { 0xFD, 0xBE } },
    { "ROL", M_IMP, "", 1, { 0xDB } },
    { "ROR", M_IMP, "", 1, { 0xD1 } },
    { "RPU", M_IMP, "", 1, { 0xE3 } },
    { "RPV", M_IMP, "", 1, { 0xB8 } },
    { "RTI", M_IMP, "", 1, { 0x8A } },
    { "RTN", M_IMP, "", 1, { 0x9A } },
    { "SBC", M_ABS, "", 1, { 0xA1 } },
    { "SBC", M_ME0, "U", 1, { 0x21 } },
    { "SBC", M_ME0, "X", 1, { 0x01 } },
    { "SBC", M_ME0, "Y", 1, { 0x11 } },
    { "SBC", M_ME1, "U", 2, { 0xFD, 0x21 } },
    { "SBC", M_ME1, "X", 2, { 0xFD, 0x01 } },
    { "SBC", M_ME1, "Y", 2, { 0xFD, 0x11 } },
    { "SBC", M_ME1ABS, "", 2, { 0xFD, 0xA1 } },
    { "SBC", M_REG, "UH", 1, { 0xA0 } },
    { "SBC", M_REG, "UL", 1, { 0x20 } },
    { "SBC", M_REG, "XH", 1, { 0x80 } },
    { "SBC", M_REG, "XL", 1, { 0x00 } },
    { "SBC", M_REG, "YH", 1, { 0x90 } },
    { "SBC", M_REG, "YL", 1, { 0x10 } },
    { "SBI", M_REGIMM, "A", 1, { 0xB1 } },
    { "SDE", M_REG, "U", 1, { 0x63 } },
    { "SDE", M_REG, "X", 1, { 0x43 } },
    { "SDE", M_REG, "Y", 1, { 0x53 } },
    { "SDP", M_IMP, "", 2, { 0xFD, 0xC1 } },
    { "SEC", M_IMP, "", 1, { 0xFB } },
    { "SHL", M_IMP, "", 1, { 0xD9 } },
    { "SHR", M_IMP, "", 1, { 0xD5 } },
    { "SIE", M_IMP, "", 2, { 0xFD, 0x81 } },
    { "SIN", M_REG, "U", 1, { 0x61 } },
    { "SIN", M_REG, "X", 1, { 0x41 } },
    { "SIN", M_REG, "Y", 1, { 0x51 } },
    { "SJP", M_IMM16, "", 1, { 0xBE } },
    { "SPU", M_IMP, "", 1, { 0xE1 } },
    { "SPV", M_IMP, "", 1, { 0xA8 } },
    { "STA", M_ABS, "", 1, { 0xAE } },
    { "STA", M_ME0, "U", 1, { 0x2E } },
    { "STA", M_ME0, "X", 1, { 0x0E } },
    { "STA", M_ME0, "Y", 1, { 0x1E } },
    { "STA", M_ME1, "U", 2, { 0xFD, 0x2E } },
    { "STA", M_ME1, "X", 2, { 0xFD, 0x0E } },
    { "STA", M_ME1, "Y", 2, { 0xFD, 0x1E } },
    { "STA", M_ME1ABS, "", 2, { 0xFD, 0xAE } },
    { "STA", M_REG, "UH", 1, { 0x28 } },
    { "STA", M_REG, "UL", 1, { 0x2A } },
    { "STA", M_REG, "XH", 1, { 0x08 } },
    { "STA", M_REG, "XL", 1, { 0x0A } },
    { "STA", M_REG, "YH", 1, { 0x18 } },
    { "STA", M_REG, "YL", 1, { 0x1A } },
    { "STX", M_REG, "P", 2, { 0xFD, 0x5E } },
    { "STX", M_REG, "S", 2, { 0xFD, 0x4E } },
    { "STX", M_REG, "U", 2, { 0xFD, 0x6A } },
    { "STX", M_REG, "Y", 2, { 0xFD, 0x5A } },
    { "TIN", M_IMP, "", 1, { 0xF5 } },
    { "TTA", M_IMP, "", 2, { 0xFD, 0xAA } },
    { "VCR", M_VEC, "", 1, { 0xC1 } },
    { "VCS", M_VEC, "", 1, { 0xC3 } },
    { "VHR", M_VEC, "", 1, { 0xC5 } },
    { "VHS", M_VEC, "", 1, { 0xC7 } },
    { "VMJ", M_VEC, "", 1, { 0xCD } },
    { "VVS", M_VEC, "", 1, { 0xCF } },
    { "VZR", M_VEC, "", 1, { 0xC9 } },
    { "VZS", M_VEC, "", 1, { 0xCB } },
};

static const Op *find(const char *mn, int mode, const char *reg)
{
    size_t i;
    for (i = 0; i < sizeof OPS / sizeof OPS[0]; i++)
        if (!strcmp(OPS[i].mn, mn) && OPS[i].mode == mode && !strcmp(OPS[i].reg, reg)) return &OPS[i];
    return NULL;
}

static void emit_op(Asm *a, const Op *o) { int i; for (i = 0; i < o->n; i++) asm_byte(a, o->op[i]); }

static const char *const REGS[] = { "A", "XL", "XH", "YL", "YH", "UL", "UH", "X", "Y", "U", "S", "P", NULL };

static const char *reg_of(const char *s)
{
    int i;
    for (i = 0; REGS[i]; i++) if (asm_ieq(s, REGS[i])) return REGS[i];
    return NULL;
}

static const char *ptr_reg(const char *inner)
{
    if (asm_ieq(inner, "X")) return "X";
    if (asm_ieq(inner, "Y")) return "Y";
    if (asm_ieq(inner, "U")) return "U";
    return NULL;
}

/* the branches and their opposites */
static const char *const BR[][2] = {
    { "BCR", "BCS" }, { "BCS", "BCR" }, { "BZR", "BZS" }, { "BZS", "BZR" }, { "BHR", "BHS" }, { "BHS", "BHR" },
    { "BVR", "BVS" }, { "BVS", "BVR" }, { "BCH", NULL }
};

static void byte_val(Asm *a, AVal v, const char *what) { asm_range(a, v, -128, 255, what); asm_byte(a, (int)v.v); }
static void word_val(Asm *a, AVal v) { asm_range(a, v, -32768, 65535, "address"); asm_word(a, v.v, 1, 2); }

static void branch(Asm *a, int k, const char *target)
{
    AVal t = asm_expr(a, target);
    long long d = t.v - (long long)(asm_pc(a) + 2);
    if (asm_flag(a)) {                                          /* long */
        char text[600];
        if (!BR[k][1]) {
            emit_op(a, find("JMP", M_IMM16, ""));
            snprintf(text, sizeof text, "JMP     %s", target);
        } else {
            emit_op(a, find(BR[k][1], M_RELP, ""));
            asm_byte(a, 3);
            snprintf(text, sizeof text, "%-7s $+5\nJMP     %s", BR[k][1], target);
        }
        emit_op(a, find("JMP", M_IMM16, ""));
        word_val(a, t);
        asm_rewrite(a, text);
        return;
    }
    if (d >= 0 && d <= 255) { emit_op(a, find(BR[k][0], M_RELP, "")); asm_byte(a, (int)d); return; }
    if (d < 0 && d >= -255) { emit_op(a, find(BR[k][0], M_RELM, "")); asm_byte(a, (int)-d); return; }
    if (!t.known || asm_final(a)) {
        asm_error(a, "branch out of range: %lld", d);
        asm_byte(a, 0);
        asm_byte(a, 0);
        return;
    }
    asm_set_flag(a, 1);
    asm_byte(a, 0);
    asm_byte(a, 0);
}

static int lh5801_insn(Asm *a, const char *mn, const char *ops)
{
    static char args[5][ASM_MAX_TEXT + 1];
    int n = asm_split(a, ops, args, 4), mode, k, me1;
    const char *reg = "", *body;
    const Op *o;
    char inner[ASM_MAX_TEXT + 1];
    const char *e1 = NULL, *e2 = NULL;
    if (n < 0) return 1;
    for (k = 0; k < (int)(sizeof BR / sizeof BR[0]); k++)
        if (!strcmp(mn, BR[k][0])) {
            if (n != 1) { asm_error(a, "%s takes a target", mn); return 1; }
            branch(a, k, args[0]);
            return 1;
        }
    if (!strcmp(mn, "LOP")) {
        AVal t;
        long long d;
        if (n != 2 || !asm_ieq(args[0], "UL")) { asm_error(a, "LOP UL,target"); return 1; }
        t = asm_expr(a, args[1]);
        d = (long long)asm_pc(a) + 2 - t.v;
        if (asm_final(a) && (d < 0 || d > 255)) asm_error(a, "LOP out of range: %lld", d);
        emit_op(a, find("LOP", M_RELM, ""));
        asm_byte(a, (int)d);
        return 1;
    }
    if (n > 2) { asm_error(a, "too many operands"); return 1; }
    /* the addressing mode */
    if (n == 0) mode = M_IMP;
    else {
        me1 = args[0][0] == '#';
        body = me1 ? args[0] + 1 : args[0];
        while (*body == ' ') body++;
        if (asm_wrapped(body)) {
            size_t m = strlen(body);
            memcpy(inner, body + 1, m - 2);
            inner[m - 2] = 0;
        } else inner[0] = 0;
        if (n == 1) {
            if (!me1 && reg_of(args[0])) { mode = M_REG; reg = reg_of(args[0]); }
            else if (asm_wrapped(body) && ptr_reg(inner)) { mode = me1 ? M_ME1 : M_ME0; reg = ptr_reg(inner); }
            else if (asm_wrapped(body)) { mode = me1 ? M_ME1ABS : M_ABS; e1 = inner; }
            else if (!me1) { mode = M_IMM; e1 = args[0]; }
            else { asm_error(a, "bad operand: %s", args[0]); return 1; }
        } else {
            if (!me1 && reg_of(args[0])) { reg = reg_of(args[0]); mode = !strcmp(reg, "S") ? M_REGIMM16 : M_REGIMM; e1 = args[1]; }
            else if (asm_wrapped(body) && ptr_reg(inner)) { mode = me1 ? M_ME1IMM : M_ME0IMM; reg = ptr_reg(inner); e1 = args[1]; }
            else if (asm_wrapped(body)) { mode = me1 ? M_ME1ABSIMM : M_ABSIMM; e1 = inner; e2 = args[1]; }
            else { asm_error(a, "bad operands: %s", ops); return 1; }
        }
    }
    if ((!strcmp(mn, "JMP") || !strcmp(mn, "SJP")) && (mode == M_ABS || mode == M_IMM)) {
        emit_op(a, find(mn, M_IMM16, ""));
        word_val(a, asm_expr(a, e1));
        return 1;
    }
    if (!strcmp(mn, "VEJ") && mode == M_ABS) {
        /* TASM's table spells the vector as two hex digits: VEJ (C0) */
        AVal v;
        if (strlen(inner) == 2 && isxdigit((unsigned char)inner[0]) && isxdigit((unsigned char)inner[1])) {
            unsigned x;
            sscanf(inner, "%x", &x);
            v.v = x; v.rel = 0; v.known = 1;
        } else v = asm_expr(a, inner);
        if (v.v < 0xC0 || v.v > 0xFE || (v.v & 1)) asm_error(a, "VEJ takes C0h..FEh, even: %lld", v.v);
        asm_byte(a, (int)v.v);
        return 1;
    }
    if (mn[0] == 'V' && mode == M_ABS && find(mn, M_VEC, "")) {
        emit_op(a, find(mn, M_VEC, ""));
        byte_val(a, asm_expr(a, inner), "vector");
        return 1;
    }
    o = find(mn, mode, reg);
    if (!o) {
        size_t i;
        for (i = 0; i < sizeof OPS / sizeof OPS[0]; i++) if (!strcmp(OPS[i].mn, mn)) break;
        if (i == sizeof OPS / sizeof OPS[0]) return 0;
        asm_error(a, "%s does not take these operands: %s", mn, ops);
        return 1;
    }
    emit_op(a, o);
    switch (mode) {
    case M_REGIMM: case M_ME0IMM: case M_ME1IMM: case M_IMM: byte_val(a, asm_expr(a, e1), "byte"); break;
    case M_REGIMM16: case M_ABS: case M_ME1ABS: word_val(a, asm_expr(a, e1)); break;
    case M_ABSIMM: case M_ME1ABSIMM: word_val(a, asm_expr(a, e1)); byte_val(a, asm_expr(a, e2), "byte"); break;
    default: break;
    }
    return 1;
}

const AsmCpu asm_cpu_lh5801 = { "lh5801", DIALECT_TASM, 1, 0xFFFF, lh5801_insn, NULL };
