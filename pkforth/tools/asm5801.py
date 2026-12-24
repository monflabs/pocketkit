#!/usr/bin/env python3
"""asm5801: a small assembler for Sharp's LH5801 (the PC-1500's processor), for pkforth's
output (--target lh5801, pc1500), in the mnemonics of Sharp's manuals as MAME's disassembler
writes them. Python 3 only.

    python3 pkforth/tools/asm5801.py prog.asm [-o prog.bin] [-l prog.lst]

It writes a flat binary from the lowest address assembled to the highest.

The language:
  label:                       a label (a name, then a colon), alone or before a statement
  name equ EXPR, name = EXPR   a constant
  org EXPR                     where the next byte goes (the first org: the start)
  db ITEMS                     bytes, and "strings"
  dw ITEMS                     16-bit words, high byte first (the LH5801's order)
  ds COUNT                     COUNT zero bytes
  ; comment
Numbers: 123, $7F, 7Fh (starting with a digit), %1010, 'c'. Expressions: + - * / & | ^ << >>,
unary - and ~, ( ), hi(EXPR) and lo(EXPR) for the bytes of a 16-bit value.

Operands, as MAME's disassembler writes them:
  A XL XH YL YH UL UH X Y U S P    registers: LDA XL, STA YH, INC X, PSH U, LDX S, STX S
  (X) (Y) (U), #(X) #(Y) #(U)      memory at a register: ME0, or ME1 with #
  (EXPR), #(EXPR)                  memory at an address: LDA (7875h), STA #(0F001h)
  R,EXPR                           an immediate: LDI A,12, LDI XH,hi(v), CPI YL,0, LDI S,7FFFh
  (R),EXPR (EXPR),EXPR             a memory immediate: ANI (X),0Fh, ADI (7875h),6 (and #(...))
  JMP EXPR, SJP EXPR               a jump, a call; JMP (EXPR) and SJP (EXPR) are the same
  Bcc EXPR, BCH EXPR               a branch: cc is CR CS ZR ZS HR HS VR VS (R: reset, S: set);
                                   the assembler picks the forward or backward opcode and,
                                   when the target is more than 255 bytes away, writes the
                                   opposite branch over a JMP (BCH: a JMP)
  LOP UL,EXPR                      the loop instruction (backward, at most 255 bytes)
  VEJ (n), VMJ (n), Vcc (n)        the vectored calls of the ROM's table at FF00h
The encodings are those of MAME's LH5801 disassembler (src/devices/cpu/lh5801/5801dasm.cpp,
Peter Trauner, BSD-3-Clause).
"""
import re, sys

# (mnemonic, addressing mode, register) -> opcode bytes
OPS = {
    ('ADC', 'Abs', ''): bytes((0xA3,)),
    ('ADC', 'ME0', 'U'): bytes((0x23,)),
    ('ADC', 'ME0', 'X'): bytes((0x03,)),
    ('ADC', 'ME0', 'Y'): bytes((0x13,)),
    ('ADC', 'ME1', 'U'): bytes((0xFD, 0x23)),
    ('ADC', 'ME1', 'X'): bytes((0xFD, 0x03)),
    ('ADC', 'ME1', 'Y'): bytes((0xFD, 0x13)),
    ('ADC', 'ME1Abs', ''): bytes((0xFD, 0xA3)),
    ('ADC', 'Reg', 'UH'): bytes((0xA2,)),
    ('ADC', 'Reg', 'UL'): bytes((0x22,)),
    ('ADC', 'Reg', 'XH'): bytes((0x82,)),
    ('ADC', 'Reg', 'XL'): bytes((0x02,)),
    ('ADC', 'Reg', 'YH'): bytes((0x92,)),
    ('ADC', 'Reg', 'YL'): bytes((0x12,)),
    ('ADI', 'AbsImm', ''): bytes((0xEF,)),
    ('ADI', 'ME0Imm', 'U'): bytes((0x6F,)),
    ('ADI', 'ME0Imm', 'X'): bytes((0x4F,)),
    ('ADI', 'ME0Imm', 'Y'): bytes((0x5F,)),
    ('ADI', 'ME1AbsImm', ''): bytes((0xFD, 0xEF)),
    ('ADI', 'ME1Imm', 'U'): bytes((0xFD, 0x6F)),
    ('ADI', 'ME1Imm', 'X'): bytes((0xFD, 0x4F)),
    ('ADI', 'ME1Imm', 'Y'): bytes((0xFD, 0x5F)),
    ('ADI', 'RegImm', 'A'): bytes((0xB3,)),
    ('ADR', 'Reg', 'U'): bytes((0xFD, 0xEA)),
    ('ADR', 'Reg', 'X'): bytes((0xFD, 0xCA)),
    ('ADR', 'Reg', 'Y'): bytes((0xFD, 0xDA)),
    ('AEX', 'Imp', ''): bytes((0xF1,)),
    ('AM0', 'Imp', ''): bytes((0xFD, 0xCE)),
    ('AM1', 'Imp', ''): bytes((0xFD, 0xDE)),
    ('AND', 'Abs', ''): bytes((0xA9,)),
    ('AND', 'ME0', 'U'): bytes((0x29,)),
    ('AND', 'ME0', 'X'): bytes((0x09,)),
    ('AND', 'ME0', 'Y'): bytes((0x19,)),
    ('AND', 'ME1', 'U'): bytes((0xFD, 0x29)),
    ('AND', 'ME1', 'X'): bytes((0xFD, 0x09)),
    ('AND', 'ME1', 'Y'): bytes((0xFD, 0x19)),
    ('AND', 'ME1Abs', ''): bytes((0xFD, 0xA9)),
    ('ANI', 'AbsImm', ''): bytes((0xE9,)),
    ('ANI', 'ME0Imm', 'U'): bytes((0x69,)),
    ('ANI', 'ME0Imm', 'X'): bytes((0x49,)),
    ('ANI', 'ME0Imm', 'Y'): bytes((0x59,)),
    ('ANI', 'ME1AbsImm', ''): bytes((0xFD, 0xE9)),
    ('ANI', 'ME1Imm', 'U'): bytes((0xFD, 0x69)),
    ('ANI', 'ME1Imm', 'X'): bytes((0xFD, 0x49)),
    ('ANI', 'ME1Imm', 'Y'): bytes((0xFD, 0x59)),
    ('ANI', 'RegImm', 'A'): bytes((0xB9,)),
    ('ATP', 'Imp', ''): bytes((0xFD, 0xCC)),
    ('ATT', 'Imp', ''): bytes((0xFD, 0xEC)),
    ('BCH', 'RelM', ''): bytes((0x9E,)),
    ('BCH', 'RelP', ''): bytes((0x8E,)),
    ('BCR', 'RelM', ''): bytes((0x91,)),
    ('BCR', 'RelP', ''): bytes((0x81,)),
    ('BCS', 'RelM', ''): bytes((0x93,)),
    ('BCS', 'RelP', ''): bytes((0x83,)),
    ('BHR', 'RelM', ''): bytes((0x95,)),
    ('BHR', 'RelP', ''): bytes((0x85,)),
    ('BHS', 'RelM', ''): bytes((0x97,)),
    ('BHS', 'RelP', ''): bytes((0x87,)),
    ('BII', 'AbsImm', ''): bytes((0xED,)),
    ('BII', 'ME0Imm', 'U'): bytes((0x6D,)),
    ('BII', 'ME0Imm', 'X'): bytes((0x4D,)),
    ('BII', 'ME0Imm', 'Y'): bytes((0x5D,)),
    ('BII', 'ME1AbsImm', ''): bytes((0xFD, 0xED)),
    ('BII', 'ME1Imm', 'U'): bytes((0xFD, 0x6D)),
    ('BII', 'ME1Imm', 'X'): bytes((0xFD, 0x4D)),
    ('BII', 'ME1Imm', 'Y'): bytes((0xFD, 0x5D)),
    ('BII', 'RegImm', 'A'): bytes((0xBF,)),
    ('BIT', 'Abs', ''): bytes((0xAF,)),
    ('BIT', 'ME0', 'U'): bytes((0x2F,)),
    ('BIT', 'ME0', 'X'): bytes((0x0F,)),
    ('BIT', 'ME0', 'Y'): bytes((0x1F,)),
    ('BIT', 'ME1', 'U'): bytes((0xFD, 0x2F)),
    ('BIT', 'ME1', 'X'): bytes((0xFD, 0x0F)),
    ('BIT', 'ME1', 'Y'): bytes((0xFD, 0x1F)),
    ('BIT', 'ME1Abs', ''): bytes((0xFD, 0xAF)),
    ('BVR', 'RelM', ''): bytes((0x9D,)),
    ('BVR', 'RelP', ''): bytes((0x8D,)),
    ('BVS', 'RelM', ''): bytes((0x9F,)),
    ('BVS', 'RelP', ''): bytes((0x8F,)),
    ('BZR', 'RelM', ''): bytes((0x99,)),
    ('BZR', 'RelP', ''): bytes((0x89,)),
    ('BZS', 'RelM', ''): bytes((0x9B,)),
    ('BZS', 'RelP', ''): bytes((0x8B,)),
    ('CDV', 'Imp', ''): bytes((0xFD, 0x8E)),
    ('CIN', 'Imp', ''): bytes((0xF7,)),
    ('CPA', 'Abs', ''): bytes((0xA7,)),
    ('CPA', 'ME0', 'U'): bytes((0x27,)),
    ('CPA', 'ME0', 'X'): bytes((0x07,)),
    ('CPA', 'ME0', 'Y'): bytes((0x17,)),
    ('CPA', 'ME1', 'U'): bytes((0xFD, 0x27)),
    ('CPA', 'ME1', 'X'): bytes((0xFD, 0x07)),
    ('CPA', 'ME1', 'Y'): bytes((0xFD, 0x17)),
    ('CPA', 'ME1Abs', ''): bytes((0xFD, 0xA7)),
    ('CPA', 'Reg', 'UH'): bytes((0xA6,)),
    ('CPA', 'Reg', 'UL'): bytes((0x26,)),
    ('CPA', 'Reg', 'XH'): bytes((0x86,)),
    ('CPA', 'Reg', 'XL'): bytes((0x06,)),
    ('CPA', 'Reg', 'YH'): bytes((0x96,)),
    ('CPA', 'Reg', 'YL'): bytes((0x16,)),
    ('CPI', 'RegImm', 'A'): bytes((0xB7,)),
    ('CPI', 'RegImm', 'UH'): bytes((0x6C,)),
    ('CPI', 'RegImm', 'UL'): bytes((0x6E,)),
    ('CPI', 'RegImm', 'XH'): bytes((0x4C,)),
    ('CPI', 'RegImm', 'XL'): bytes((0x4E,)),
    ('CPI', 'RegImm', 'YH'): bytes((0x5C,)),
    ('CPI', 'RegImm', 'YL'): bytes((0x5E,)),
    ('DCA', 'ME0', 'U'): bytes((0xAC,)),
    ('DCA', 'ME0', 'X'): bytes((0x8C,)),
    ('DCA', 'ME0', 'Y'): bytes((0x9C,)),
    ('DCA', 'ME1', 'U'): bytes((0xFD, 0xAC)),
    ('DCA', 'ME1', 'X'): bytes((0xFD, 0x8C)),
    ('DCA', 'ME1', 'Y'): bytes((0xFD, 0x9C)),
    ('DCS', 'ME0', 'U'): bytes((0x2C,)),
    ('DCS', 'ME0', 'X'): bytes((0x0C,)),
    ('DCS', 'ME0', 'Y'): bytes((0x1C,)),
    ('DCS', 'ME1', 'U'): bytes((0xFD, 0x2C)),
    ('DCS', 'ME1', 'X'): bytes((0xFD, 0x0C)),
    ('DCS', 'ME1', 'Y'): bytes((0xFD, 0x1C)),
    ('DEC', 'Reg', 'A'): bytes((0xDF,)),
    ('DEC', 'Reg', 'U'): bytes((0x66,)),
    ('DEC', 'Reg', 'UH'): bytes((0xFD, 0x62)),
    ('DEC', 'Reg', 'UL'): bytes((0x62,)),
    ('DEC', 'Reg', 'X'): bytes((0x46,)),
    ('DEC', 'Reg', 'XH'): bytes((0xFD, 0x42)),
    ('DEC', 'Reg', 'XL'): bytes((0x42,)),
    ('DEC', 'Reg', 'Y'): bytes((0x56,)),
    ('DEC', 'Reg', 'YH'): bytes((0xFD, 0x52)),
    ('DEC', 'Reg', 'YL'): bytes((0x52,)),
    ('DRL', 'Imp', ''): bytes((0xD7,)),
    ('DRL', 'ME1', 'X'): bytes((0xFD, 0xD7)),
    ('DRR', 'Imp', ''): bytes((0xD3,)),
    ('DRR', 'ME1', 'X'): bytes((0xFD, 0xD3)),
    ('EAI', 'Imm', ''): bytes((0xBD,)),
    ('EOR', 'Abs', ''): bytes((0xAD,)),
    ('EOR', 'ME0', 'U'): bytes((0x2D,)),
    ('EOR', 'ME0', 'X'): bytes((0x0D,)),
    ('EOR', 'ME0', 'Y'): bytes((0x1D,)),
    ('EOR', 'ME1', 'U'): bytes((0xFD, 0x2D)),
    ('EOR', 'ME1', 'X'): bytes((0xFD, 0x0D)),
    ('EOR', 'ME1', 'Y'): bytes((0xFD, 0x1D)),
    ('EOR', 'ME1Abs', ''): bytes((0xFD, 0xAD)),
    ('HLT', 'Imp', ''): bytes((0xFD, 0xB1)),
    ('INC', 'Reg', 'A'): bytes((0xDD,)),
    ('INC', 'Reg', 'U'): bytes((0x64,)),
    ('INC', 'Reg', 'UH'): bytes((0xFD, 0x60)),
    ('INC', 'Reg', 'UL'): bytes((0x60,)),
    ('INC', 'Reg', 'X'): bytes((0x44,)),
    ('INC', 'Reg', 'XH'): bytes((0xFD, 0x40)),
    ('INC', 'Reg', 'XL'): bytes((0x40,)),
    ('INC', 'Reg', 'Y'): bytes((0x54,)),
    ('INC', 'Reg', 'YH'): bytes((0xFD, 0x50)),
    ('INC', 'Reg', 'YL'): bytes((0x50,)),
    ('ITA', 'Imp', ''): bytes((0xFD, 0xBA)),
    ('JMP', 'Imm16', ''): bytes((0xBA,)),
    ('LDA', 'Abs', ''): bytes((0xA5,)),
    ('LDA', 'ME0', 'U'): bytes((0x25,)),
    ('LDA', 'ME0', 'X'): bytes((0x05,)),
    ('LDA', 'ME0', 'Y'): bytes((0x15,)),
    ('LDA', 'ME1', 'U'): bytes((0xFD, 0x25)),
    ('LDA', 'ME1', 'X'): bytes((0xFD, 0x05)),
    ('LDA', 'ME1', 'Y'): bytes((0xFD, 0x15)),
    ('LDA', 'ME1Abs', ''): bytes((0xFD, 0xA5)),
    ('LDA', 'Reg', 'UH'): bytes((0xA4,)),
    ('LDA', 'Reg', 'UL'): bytes((0x24,)),
    ('LDA', 'Reg', 'XH'): bytes((0x84,)),
    ('LDA', 'Reg', 'XL'): bytes((0x04,)),
    ('LDA', 'Reg', 'YH'): bytes((0x94,)),
    ('LDA', 'Reg', 'YL'): bytes((0x14,)),
    ('LDE', 'Reg', 'U'): bytes((0x67,)),
    ('LDE', 'Reg', 'X'): bytes((0x47,)),
    ('LDE', 'Reg', 'Y'): bytes((0x57,)),
    ('LDI', 'RegImm', 'A'): bytes((0xB5,)),
    ('LDI', 'RegImm', 'UH'): bytes((0x68,)),
    ('LDI', 'RegImm', 'UL'): bytes((0x6A,)),
    ('LDI', 'RegImm', 'XH'): bytes((0x48,)),
    ('LDI', 'RegImm', 'XL'): bytes((0x4A,)),
    ('LDI', 'RegImm', 'YH'): bytes((0x58,)),
    ('LDI', 'RegImm', 'YL'): bytes((0x5A,)),
    ('LDI', 'RegImm16', 'S'): bytes((0xAA,)),
    ('LDX', 'Reg', 'P'): bytes((0xFD, 0x58)),
    ('LDX', 'Reg', 'S'): bytes((0xFD, 0x48)),
    ('LDX', 'Reg', 'U'): bytes((0xFD, 0x28)),
    ('LDX', 'Reg', 'Y'): bytes((0xFD, 0x18)),
    ('LIN', 'Reg', 'U'): bytes((0x65,)),
    ('LIN', 'Reg', 'X'): bytes((0x45,)),
    ('LIN', 'Reg', 'Y'): bytes((0x55,)),
    ('LOP', 'RelM', ''): bytes((0x88,)),
    ('NOP', 'Imp', ''): bytes((0x38,)),
    ('OFF', 'Imp', ''): bytes((0xFD, 0x4C)),
    ('ORA', 'Abs', ''): bytes((0xAB,)),
    ('ORA', 'ME0', 'U'): bytes((0x2B,)),
    ('ORA', 'ME0', 'X'): bytes((0x0B,)),
    ('ORA', 'ME0', 'Y'): bytes((0x1B,)),
    ('ORA', 'ME1', 'U'): bytes((0xFD, 0x2B)),
    ('ORA', 'ME1', 'X'): bytes((0xFD, 0x0B)),
    ('ORA', 'ME1', 'Y'): bytes((0xFD, 0x1B)),
    ('ORA', 'ME1Abs', ''): bytes((0xFD, 0xAB)),
    ('ORI', 'AbsImm', ''): bytes((0xEB,)),
    ('ORI', 'ME0Imm', 'U'): bytes((0x6B,)),
    ('ORI', 'ME0Imm', 'X'): bytes((0x4B,)),
    ('ORI', 'ME0Imm', 'Y'): bytes((0x5B,)),
    ('ORI', 'ME1AbsImm', ''): bytes((0xFD, 0xEB)),
    ('ORI', 'ME1Imm', 'U'): bytes((0xFD, 0x6B)),
    ('ORI', 'ME1Imm', 'X'): bytes((0xFD, 0x4B)),
    ('ORI', 'ME1Imm', 'Y'): bytes((0xFD, 0x5B)),
    ('ORI', 'RegImm', 'A'): bytes((0xBB,)),
    ('POP', 'Reg', 'A'): bytes((0xFD, 0x8A)),
    ('POP', 'Reg', 'U'): bytes((0xFD, 0x2A)),
    ('POP', 'Reg', 'X'): bytes((0xFD, 0x0A)),
    ('POP', 'Reg', 'Y'): bytes((0xFD, 0x1A)),
    ('PSH', 'Reg', 'A'): bytes((0xFD, 0xC8)),
    ('PSH', 'Reg', 'U'): bytes((0xFD, 0xA8)),
    ('PSH', 'Reg', 'X'): bytes((0xFD, 0x88)),
    ('PSH', 'Reg', 'Y'): bytes((0xFD, 0x98)),
    ('RDP', 'Imp', ''): bytes((0xFD, 0xC0)),
    ('REC', 'Imp', ''): bytes((0xF9,)),
    ('RIE', 'Imp', ''): bytes((0xFD, 0xBE)),
    ('ROL', 'Imp', ''): bytes((0xDB,)),
    ('ROR', 'Imp', ''): bytes((0xD1,)),
    ('RPU', 'Imp', ''): bytes((0xE3,)),
    ('RPV', 'Imp', ''): bytes((0xB8,)),
    ('RTI', 'Imp', ''): bytes((0x8A,)),
    ('RTN', 'Imp', ''): bytes((0x9A,)),
    ('SBC', 'Abs', ''): bytes((0xA1,)),
    ('SBC', 'ME0', 'U'): bytes((0x21,)),
    ('SBC', 'ME0', 'X'): bytes((0x01,)),
    ('SBC', 'ME0', 'Y'): bytes((0x11,)),
    ('SBC', 'ME1', 'U'): bytes((0xFD, 0x21)),
    ('SBC', 'ME1', 'X'): bytes((0xFD, 0x01)),
    ('SBC', 'ME1', 'Y'): bytes((0xFD, 0x11)),
    ('SBC', 'ME1Abs', ''): bytes((0xFD, 0xA1)),
    ('SBC', 'Reg', 'UH'): bytes((0xA0,)),
    ('SBC', 'Reg', 'UL'): bytes((0x20,)),
    ('SBC', 'Reg', 'XH'): bytes((0x80,)),
    ('SBC', 'Reg', 'XL'): bytes((0x00,)),
    ('SBC', 'Reg', 'YH'): bytes((0x90,)),
    ('SBC', 'Reg', 'YL'): bytes((0x10,)),
    ('SBI', 'RegImm', 'A'): bytes((0xB1,)),
    ('SDE', 'Reg', 'U'): bytes((0x63,)),
    ('SDE', 'Reg', 'X'): bytes((0x43,)),
    ('SDE', 'Reg', 'Y'): bytes((0x53,)),
    ('SDP', 'Imp', ''): bytes((0xFD, 0xC1)),
    ('SEC', 'Imp', ''): bytes((0xFB,)),
    ('SHL', 'Imp', ''): bytes((0xD9,)),
    ('SHR', 'Imp', ''): bytes((0xD5,)),
    ('SIE', 'Imp', ''): bytes((0xFD, 0x81)),
    ('SIN', 'Reg', 'U'): bytes((0x61,)),
    ('SIN', 'Reg', 'X'): bytes((0x41,)),
    ('SIN', 'Reg', 'Y'): bytes((0x51,)),
    ('SJP', 'Imm16', ''): bytes((0xBE,)),
    ('SPU', 'Imp', ''): bytes((0xE1,)),
    ('SPV', 'Imp', ''): bytes((0xA8,)),
    ('STA', 'Abs', ''): bytes((0xAE,)),
    ('STA', 'ME0', 'U'): bytes((0x2E,)),
    ('STA', 'ME0', 'X'): bytes((0x0E,)),
    ('STA', 'ME0', 'Y'): bytes((0x1E,)),
    ('STA', 'ME1', 'U'): bytes((0xFD, 0x2E)),
    ('STA', 'ME1', 'X'): bytes((0xFD, 0x0E)),
    ('STA', 'ME1', 'Y'): bytes((0xFD, 0x1E)),
    ('STA', 'ME1Abs', ''): bytes((0xFD, 0xAE)),
    ('STA', 'Reg', 'UH'): bytes((0x28,)),
    ('STA', 'Reg', 'UL'): bytes((0x2A,)),
    ('STA', 'Reg', 'XH'): bytes((0x08,)),
    ('STA', 'Reg', 'XL'): bytes((0x0A,)),
    ('STA', 'Reg', 'YH'): bytes((0x18,)),
    ('STA', 'Reg', 'YL'): bytes((0x1A,)),
    ('STX', 'Reg', 'P'): bytes((0xFD, 0x5E)),
    ('STX', 'Reg', 'S'): bytes((0xFD, 0x4E)),
    ('STX', 'Reg', 'U'): bytes((0xFD, 0x6A)),
    ('STX', 'Reg', 'Y'): bytes((0xFD, 0x5A)),
    ('TIN', 'Imp', ''): bytes((0xF5,)),
    ('TTA', 'Imp', ''): bytes((0xFD, 0xAA)),
    ('VCR', 'Vec', ''): bytes((0xC1,)),
    ('VCS', 'Vec', ''): bytes((0xC3,)),
    ('VHR', 'Vec', ''): bytes((0xC5,)),
    ('VHS', 'Vec', ''): bytes((0xC7,)),
    ('VMJ', 'Vec', ''): bytes((0xCD,)),
    ('VVS', 'Vec', ''): bytes((0xCF,)),
    ('VZR', 'Vec', ''): bytes((0xC9,)),
    ('VZS', 'Vec', ''): bytes((0xCB,)),
}

REG8 = ("A", "XL", "XH", "YL", "YH", "UL", "UH")
REG16 = ("X", "Y", "U", "S", "P")
REGS = REG8 + REG16
BRANCHES = {"BCR": "BCS", "BCS": "BCR", "BZR": "BZS", "BZS": "BZR", "BHR": "BHS", "BHS": "BHR",
            "BVR": "BVS", "BVS": "BVR", "BCH": None}


class AsmError(Exception):
    pass


def split_args(s):
    """split on commas outside quotes and parentheses"""
    out, depth, q, cur = [], 0, None, ""
    for ch in s:
        if q:
            cur += ch
            if ch == q:
                q = None
            continue
        if ch in "\"'":
            q = ch
        elif ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
        elif ch == "," and depth == 0:
            out.append(cur.strip())
            cur = ""
            continue
        cur += ch
    if cur.strip():
        out.append(cur.strip())
    return out


def strip_comment(line):
    q = None
    for i, ch in enumerate(line):
        if q:
            if ch == q:
                q = None
        elif ch in "\"'":
            if ch == "'" and i + 2 < len(line) and line[i + 2] == "'":
                q = "'"
            elif ch == '"':
                q = ch
        elif ch == ";":
            return line[:i]
    return line


def wrapped(s):
    """s is "(...)" with the outer parentheses matching each other"""
    if not (s.startswith("(") and s.endswith(")")):
        return False
    depth = 0
    for i, ch in enumerate(s):
        depth += ch == "("
        depth -= ch == ")"
        if depth == 0 and i < len(s) - 1:
            return False
    return True


class Asm:
    def __init__(self):
        self.syms = {}
        self.long = set()           # lines whose branch is long

    # -- expressions
    def eval(self, text):
        toks = re.findall(r"\$[0-9A-Fa-f]+|%[01]+|[0-9][0-9A-Fa-f]*[hH]\b|\d+|'.'|<<|>>|[A-Za-z_][\w.]*|[-+*/&|^~()]", text)
        if "".join(toks) != re.sub(r"\s+", "", text):
            raise AsmError("bad expression: " + text)
        self.toks, self.k = toks, 0
        v = self.e_or()
        if self.k != len(toks):
            raise AsmError("bad expression: " + text)
        return v

    def peek(self):
        return self.toks[self.k] if self.k < len(self.toks) else None

    def take(self):
        self.k += 1
        return self.toks[self.k - 1]

    def e_or(self):
        v = self.e_xor()
        while self.peek() == "|":
            self.take(); v |= self.e_xor()
        return v

    def e_xor(self):
        v = self.e_and()
        while self.peek() == "^":
            self.take(); v ^= self.e_and()
        return v

    def e_and(self):
        v = self.e_shift()
        while self.peek() == "&":
            self.take(); v &= self.e_shift()
        return v

    def e_shift(self):
        v = self.e_add()
        while self.peek() in ("<<", ">>"):
            op = self.take(); w = self.e_add()
            v = v << w if op == "<<" else v >> w
        return v

    def e_add(self):
        v = self.e_mul()
        while self.peek() in ("+", "-"):
            op = self.take(); w = self.e_mul()
            v = v + w if op == "+" else v - w
        return v

    def e_mul(self):
        v = self.e_un()
        while self.peek() in ("*", "/"):
            op = self.take(); w = self.e_un()
            v = v * w if op == "*" else (v // w if w else 0)
        return v

    def e_un(self):
        t = self.peek()
        if t == "-":
            self.take(); return -self.e_un()
        if t == "~":
            self.take(); return ~self.e_un()
        if t == "+":
            self.take(); return self.e_un()
        return self.e_atom()

    def e_atom(self):
        t = self.take() if self.peek() is not None else None
        if t is None:
            raise AsmError("expression expected")
        if t == "(":
            v = self.e_or()
            if self.take() != ")":
                raise AsmError("missing )")
            return v
        if t.lower() in ("hi", "lo") and self.peek() == "(":
            self.take(); v = self.e_or()
            if self.take() != ")":
                raise AsmError("missing )")
            return (v >> 8) & 0xFF if t.lower() == "hi" else v & 0xFF
        if t[0] == "$":
            return int(t[1:], 16)
        if t[0] == "%":
            return int(t[1:], 2)
        if t[0] == "'":
            return ord(t[1])
        if t[0].isdigit():
            return int(t[:-1], 16) if t[-1] in "hH" else int(t)
        if t in self.syms:
            return self.syms[t]
        if self.final:
            raise AsmError("undefined: " + t)
        return 0

    # -- one statement
    def operand(self, args):
        """(mode, register, expressions) of an instruction's operands"""
        if not args:
            return "Imp", "", []
        a0 = args[0]
        me1 = a0.startswith("#")
        body = a0[1:].strip() if me1 else a0
        if len(args) == 1:
            if a0.upper() in REGS:
                return "Reg", a0.upper(), []
            if wrapped(body):
                inner = body[1:-1].strip()
                if inner.upper() in ("X", "Y", "U"):
                    return ("ME1" if me1 else "ME0"), inner.upper(), []
                return ("ME1Abs" if me1 else "Abs"), "", [inner]
            return "Imm", "", [a0]
        if len(args) == 2:
            if a0.upper() in REGS:
                return ("RegImm16" if a0.upper() == "S" else "RegImm"), a0.upper(), [args[1]]
            if wrapped(body):
                inner = body[1:-1].strip()
                if inner.upper() in ("X", "Y", "U"):
                    return ("ME1Imm" if me1 else "ME0Imm"), inner.upper(), [args[1]]
                return ("ME1AbsImm" if me1 else "AbsImm"), "", [inner, args[1]]
        raise AsmError("bad operands: " + ", ".join(args))

    def emit_op(self, mn, mode, reg, exprs):
        key = (mn, mode, reg)
        if mn in ("JMP", "SJP") and mode in ("Abs", "Imm"):
            key = (mn, "Imm16", "")
        if mn in ("VEJ",) and mode == "Abs":
            n = self.eval(exprs[0])
            if not (0xC0 <= n <= 0xFE and n % 2 == 0):
                raise AsmError("VEJ (C0h..FEh, even)")
            self.out += bytes((n,))
            return
        if mn[0] == "V" and mode == "Abs":
            key = (mn, "Vec", "")
        if key not in OPS:
            raise AsmError("no such instruction: %s %s %s" % (mn, mode, reg))
        self.out += OPS[key]
        m = key[1]
        if m in ("RegImm", "ME0Imm", "ME1Imm", "Imm", "Vec"):
            self.out.append(self.byte(exprs[-1]))
        elif m in ("RegImm16", "Imm16", "Abs", "ME1Abs"):
            self.out += self.word(exprs[0])
        elif m in ("AbsImm", "ME1AbsImm"):
            self.out += self.word(exprs[0])
            self.out.append(self.byte(exprs[1]))

    def byte(self, e):
        v = self.eval(e)
        if self.final and not -128 <= v <= 255:
            raise AsmError("byte out of range: %d" % v)
        return v & 0xFF

    def word(self, e):
        v = self.eval(e)
        if self.final and not -32768 <= v <= 65535:
            raise AsmError("word out of range: %d" % v)
        return bytes(((v >> 8) & 0xFF, v & 0xFF))

    def branch(self, no, mn, target_expr):
        t = self.eval(target_expr)
        here = self.pc + len(self.out)
        if no in self.long:
            if mn == "BCH":
                self.out += OPS[("JMP", "Imm16", "")] + bytes(((t >> 8) & 0xFF, t & 0xFF))
            else:
                self.out += OPS[(BRANCHES[mn], "RelP", "")] + bytes((3,))
                self.out += OPS[("JMP", "Imm16", "")] + bytes(((t >> 8) & 0xFF, t & 0xFF))
            return
        d = t - (here + 2)
        if 0 <= d <= 255:
            self.out += OPS[(mn, "RelP", "")] + bytes((d,))
        elif -255 <= d < 0:
            self.out += OPS[(mn, "RelM", "")] + bytes((-d,))
        else:
            if self.final:
                raise AsmError("internal: a branch out of range")
            self.grow.add(no)
            self.out += bytes(2)

    def statement(self, no, mn, rest):
        args = split_args(rest)
        up = mn.upper()
        if up == "ORG":
            v = self.eval(rest)
            self.flush()
            self.pc = v
            return
        if up == "DB":
            for a in args:
                if a.startswith('"'):
                    self.out += a[1:-1].encode("latin-1")
                else:
                    self.out.append(self.byte(a))
            return
        if up == "DW":
            for a in args:
                self.out += self.word(a)
            return
        if up == "DS":
            self.out += bytes(self.eval(rest))
            return
        if up in BRANCHES:
            if len(args) != 1:
                raise AsmError("a branch takes a target")
            self.branch(no, up, args[0])
            return
        if up == "LOP":
            if len(args) != 2 or args[0].upper() != "UL":
                raise AsmError("LOP UL,target")
            t = self.eval(args[1])
            d = self.pc + len(self.out) + 2 - t
            if self.final and not 0 <= d <= 255:
                raise AsmError("LOP out of range: %d" % d)
            self.out += OPS[("LOP", "RelM", "")] + bytes((d & 0xFF,))
            return
        mode, reg, exprs = self.operand(args)
        self.emit_op(up, mode, reg, exprs)

    def flush(self):
        if self.out:
            self.chunks.append((self.pc, bytes(self.out)))
            self.pc += len(self.out)
        self.out = bytearray()

    def run_pass(self, lines):
        self.pc, self.chunks, self.out, self.grow, self.listing = 0, [], bytearray(), set(), []
        for no, text in lines:
            line = strip_comment(text).rstrip()
            if not line.strip():
                continue
            start = self.pc + len(self.out)
            try:
                m = re.match(r"\s*([A-Za-z_][\w.]*):\s*(.*)$", line)
                if m:
                    self.define(m.group(1), self.pc + len(self.out))
                    line = m.group(2)
                    if not line.strip():
                        continue
                m = re.match(r"\s*([A-Za-z_][\w.]*)\s+(equ|=)\s*(.*)$", line, re.I) or \
                    re.match(r"\s*([A-Za-z_][\w.]*)\s*(=)\s*(.*)$", line)
                if m:
                    self.define(m.group(1), self.eval(m.group(3)))
                    continue
                parts = line.strip().split(None, 1)
                self.statement(no, parts[0], parts[1] if len(parts) > 1 else "")
            except AsmError as e:
                raise AsmError("line %d: %s" % (no, e))
            end = self.pc + len(self.out)
            if self.final:
                self.listing.append((start, end, no, text))
        self.flush()
        return self.grow

    def define(self, name, v):
        if self.final and name in self.defined and self.syms.get(name) != v:
            raise AsmError("%s: defined twice, or moved in the last pass" % name)
        self.syms[name] = v
        self.defined.add(name)

    def assemble(self, src):
        lines = list(enumerate(src.split("\n"), 1))
        for _ in range(50):
            self.final, self.defined = False, set()
            before = dict(self.syms)
            grow = self.run_pass(lines)
            if grow:
                self.long |= grow
                continue
            if self.syms == before:
                break
        end = max((a + len(b) for a, b in self.chunks), default=0)
        if end > 0x10000:
            raise AsmError("program too large: it ends at %Xh, past FFFFh" % end)
        self.final, self.defined = True, set()
        self.run_pass(lines)
        if not self.chunks:
            return 0, b""
        lo = min(a for a, _ in self.chunks)
        hi = max(a + len(b) for a, b in self.chunks)
        img = bytearray(hi - lo)
        for a, b in self.chunks:
            img[a - lo:a - lo + len(b)] = b
        self.image = bytes(img)
        self.lo = lo
        return lo, self.image


def main(argv):
    args, out, lst = [], None, None
    i = 0
    while i < len(argv):
        if argv[i] in ("-o", "-l") and i + 1 < len(argv):
            if argv[i] == "-o":
                out = argv[i + 1]
            else:
                lst = argv[i + 1]
            i += 2
            continue
        args.append(argv[i])
        i += 1
    if len(args) != 1:
        sys.exit(__doc__.split("\n\n")[1])
    src = open(args[0], encoding="latin-1").read()
    a = Asm()
    try:
        lo, img = a.assemble(src)
    except AsmError as e:
        sys.exit("%s:%s" % (args[0], e))
    out = out or args[0].rsplit(".", 1)[0] + ".bin"
    open(out, "wb").write(img)
    if lst:
        with open(lst, "w") as f:
            for start, end, no, text in a.listing:
                bs = a.image[start - lo:end - lo] if end > start else b""
                f.write("%04X  %-16s %5d  %s\n" % (start, bs[:8].hex(" ").upper(), no, text))


if __name__ == "__main__":
    main(sys.argv[1:])
