/* cpu.h - the processors a program can be compiled for.
 *
 * A Cpu says what the front end, the compile-time evaluator and the optimiser need to know
 * about the processor: the width of a cell, the byte order, the alignment of cells, the
 * size of the data space and the code of a DEFER. It also names the back end that writes
 * its assembly. A family of processors that share a back end and a runtime has one Cpu per
 * level of its instruction set (the 8086 and the 80186). A machine (platform.h) runs on one Cpu; --target picks the machine, and so
 * the Cpu and the cell size.
 *
 * There are eight families: the Z80, the eZ80, the 68000, the LH5801, the 6502, the 6809, the 8086
 * and the HD61700 (cpu.c). A float is IEEE 754,
 * in cells of 16 bits each whatever the cell width (fmath.h).
 */
#ifndef CPU_H
#define CPU_H

#include "target.h"

typedef struct Cpu {
    const char *name;
    const char *family;             /* the processors that share its back end and runtime: rt/<family>/ */
    int level;                      /* the instructions it adds to the family's first: 0 none */
    int cell_bits;                  /* 16, 24 or 32: a double cell is twice that */
    int big_endian;                 /* byte order of a cell in memory */
    int align;                      /* alignment of cells (ALIGN, ALIGNED, CREATE): 1 or 2 */
    int data_max;                   /* the largest data space, in bytes */
    unsigned char defer_op[4];      /* a DEFER's code: these bytes, then the address of its action */
    int defer_oplen;                /* 0: a DEFER is its action's address alone, in the data space;
                                       its execution token is code that the back end writes, a jump
                                       through it (a processor whose code and data may be apart) */
    const Target *backend;          /* writes the assembly; NULL: only the evaluator (--run) */
    int segments;                   /* its addresses are a segment and an offset: a cell holds the
                                       offset, and programs can have long addresses too (@L !L) */
    int f64_native;                 /* --float f64's F+ F- F* F/ and comparison are routines of its
                                       runtime (the (F64...) primitives), not lib/float/f64-ops.fs */
    int slow_frames;                /* >R values and loop indexes cost much more in a recursive word's
                                       frame than in the static cells of the other words */
} Cpu;
/* its runtime modules are the embedded files of rt/<family>/ (cpu_rt in platform.h) */

extern const Cpu cpu_z80;
extern const Cpu cpu_ez80;
extern const Cpu cpu_m68k;
extern const Cpu cpu_lh5801;
extern const Cpu cpu_6502;
extern const Cpu cpu_6809;
extern const Cpu cpu_8086;
extern const Cpu cpu_80186;
extern const Cpu cpu_hd61700;

/* every CPU (NULL-terminated), and one by name (NULL if unknown, case-insensitive). Besides
 * the real ones are test CPUs with no back end, for --run --cpu NAME: they run a program in
 * the compile-time evaluator with another cell width and byte order, to test the front end
 * for processors that have no back end yet (eval24: 24 bits, low byte first, as an eZ80 in
 * ADL mode; eval32: 32 bits, high byte first, cells aligned on 2, as a 68000). */
extern const Cpu *const cpus[];
const Cpu *cpu_find(const char *name);

/* the selected CPU (by default the Z80); cell.h's functions read its cell width and byte
 * order. Call before compiling anything. */
extern const Cpu *cpu;
void cpu_select(const Cpu *c);

#endif
