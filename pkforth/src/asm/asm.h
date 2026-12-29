/* asm.h - pkforth's assembler: one engine for its processors, each in the syntax of
 * the one who defined it, so that the source pkforth writes also goes through that
 * processor's usual tools:
 *   Z80, eZ80   Zilog's mnemonics and directives (DEFB, DEFW, DEFM, DEFS, DB, DW, DS, EQU,
 *               ORG; DW24 and .ASSUME ADL=1 for the eZ80), as Zilog's assemblers take them
 *               (z88dk's z80asm takes the Z80's too);
 *   68000       Motorola's syntax (DC.B/W/L, DS.B/W/L, EVEN, ORG, EQU, $hex, * for here),
 *               as vasm, Devpac and A68k take it;
 *   LH5801      Sharp's mnemonics in the syntax of TASM, the Telemark assembler, with the
 *               LH5801 table of Jeff Birt (TASM5801.TAB): .ORG, .BYTE, .WORD, .TEXT,
 *               .BLOCK, .EQU, .MSFIRST, expressions evaluated from left to right;
 *   6502        MOS Technology's mnemonics, in TASM's syntax too;
 *   6809        Motorola's syntax for its 8-bit processors (FCB, FDB, FCC, RMB, SETDP, ORG, EQU,
 *               $hex, * for here), as lwasm and asm6809 take it;
 *   8086, 80186 Intel's mnemonics in the syntax of NASM: DB, DW, RESB, EQU, ORG, 0FFh, $ for
 *               here, and SECTION .text and .data (see below);
 *   HD61700     the instructions and syntax of HD61, Ao's cross assembler: $12 is a register,
 *               &H12 a number, X.H and X.L a value's bytes, ORG, EQU, DB, DW, DS.
 *
 * SECTION .data [align=N] [vstart=ADDR] switches to the program's data, SECTION .text back to its
 * code. The data goes in the file after all the code, at a multiple of N bytes; its addresses
 * go on from the code's, or start at ADDR (a segment of its own).
 *
 * The engine runs passes until every address is stable (a processor may make an
 * instruction longer, once, when its short form does not reach), then a last pass that
 * writes the bytes and reports the errors. */
#ifndef ASM_H
#define ASM_H

#include "../util.h"

typedef enum { DIALECT_ZILOG, DIALECT_MOTOROLA, DIALECT_TASM, DIALECT_INTEL, DIALECT_CASIO } AsmDialect;

typedef struct Asm Asm;

/* the value of an expression */
typedef struct {
    long long v;
    int rel;        /* addresses in it: +1 for each label of the program added, -1 subtracted
                       (a label minus a label is 0: a distance); ASM_REL_BAD if mixed otherwise */
    int known;      /* 0: it uses a symbol not defined yet (possible before the last pass) */
} AVal;
#define ASM_REL_BAD 1000

typedef struct AsmCpu {
    const char *name;
    AsmDialect dialect;
    int big_endian;
    unsigned long addr_max;         /* the largest address: FFFFh, FFFFFFh */
    /* one instruction: mn is the mnemonic in upper case, with its suffix (MOVE.L, LD.LIL),
     * ops the operands (trimmed, without the comment). Returns 0 if mn is no instruction
     * of the processor; reports its errors with asm_error(). */
    int (*insn)(Asm *a, const char *mn, const char *ops);
    /* NULL, or called at the end of each pass but the last: the labels have this pass's
     * addresses (a processor that sizes its branches from them, with asm_set_flag_at) */
    void (*end_pass)(Asm *a);
} AsmCpu;

extern const AsmCpu asm_cpu_z80, asm_cpu_ez80, asm_cpu_m68k, asm_cpu_lh5801, asm_cpu_6502, asm_cpu_6809,
    asm_cpu_8086, asm_cpu_80186, asm_cpu_hd61700;
const AsmCpu *asm_cpu_for(const char *cpu);         /* by src/cpu.c's name; NULL: none yet */

/* the result of asm_run() */
typedef struct {
    unsigned long org;              /* the address of bin[0] */
    unsigned char *bin;
    size_t size;
    unsigned long *relocs;          /* the addresses of the 32-bit fields that hold an address */
    int nrelocs;
    int unmovable;                  /* 32-bit fields with an address the loader cannot move (label*2) */
    char *text;                     /* the source, with the processor's rewrites (see asm_rewrite) */
    char *listing;                  /* when asked for */
    int code_errors;                /* errors in pkforth's CODE blocks (given at their Forth lines) */
} AsmResult;

/* Assemble text (name: for the messages). Returns the number of errors, which go to stderr
 * as "name:line: message". */
int asm_run(const AsmCpu *cpu, const char *name, const char *text, int listing, AsmResult *r);
void asm_result_free(AsmResult *r);

/* ---- for the processors */

AVal asm_expr(Asm *a, const char *text);            /* the whole text is one expression */
void asm_error(Asm *a, const char *fmt, ...);       /* reported in the last pass only */
int asm_final(Asm *a);                              /* the last pass: values are right */
const char *asm_cpu_name(Asm *a);
unsigned long asm_pc(Asm *a);                       /* the address of the statement */
unsigned long asm_here(Asm *a);                     /* the address of the next byte */
void asm_byte(Asm *a, int b);
void asm_word(Asm *a, long long v, int big_endian, int bytes);   /* bytes 2, 3 or 4 */
void asm_reloc(Asm *a, AVal v);     /* the next 4 bytes are an address: listed if v.rel is 1 */
/* a choice that sticks to a statement for the passes that follow (a long branch); 0 at first */
int asm_flag(Asm *a);
void asm_set_flag(Asm *a, int f);
/* the 6809's direct page, as SETDP gives it: 0 at the start of a pass */
int asm_page(Asm *a);
void asm_set_page(Asm *a, int page);
int asm_stmt(Asm *a);                               /* the statement's number, for: */
int asm_flag_at(Asm *a, int stmt);
void asm_set_flag_at(Asm *a, int stmt, int f);
/* the last pass: the statement's line is written as this text in AsmResult.text */
void asm_rewrite(Asm *a, const char *text);
/* check a value for a field, in the last pass: lo <= v <= hi */
int asm_range(Asm *a, AVal v, long long lo, long long hi, const char *what);

/* helpers */
/* the longest operand, label, mnemonic or name: a longer one is an error, never cut short */
#define ASM_MAX_TEXT 255
/* operands at commas outside () and quotes, into out[max][ASM_MAX_TEXT + 1]; returns their
 * count (more than max if there are more), or -1 when an operand is too long, which is
 * reported (a): the caller then stops. */
int asm_split(Asm *a, const char *s, char out[][ASM_MAX_TEXT + 1], int max);
int asm_wrapped(const char *s);                     /* "(...)" whose outer parentheses match */
int asm_ieq(const char *a, const char *b);

#endif
