/* cpu.h - the processors a program can be compiled for.
 *
 * A Cpu says what the front end, the compile-time evaluator and the optimiser need to know
 * about the processor: the width of a cell, the byte order, the alignment of cells, the
 * size of the data space and the code of a DEFER. It also names the back end that writes
 * its assembly. A machine (platform.h) runs on one Cpu; --target picks the machine, and so
 * the Cpu and the cell size.
 *
 * Only the Z80 exists today. Floating point is Forth850's 32-bit format, two cells of 16
 * bits each (fmath.h), whatever the cell width.
 */
#ifndef CPU_H
#define CPU_H

#include "target.h"

typedef struct Cpu {
    const char *name;
    int cell_bits;                  /* 16, 24 or 32: a double cell is twice that */
    int big_endian;                 /* byte order of a cell in memory */
    int align;                      /* alignment of cells (ALIGN, ALIGNED, CREATE): 1 or 2 */
    int data_max;                   /* the largest data space, in bytes */
    unsigned char defer_op[4];      /* a DEFER's code: these bytes, then the address of its action */
    int defer_oplen;
    const Target *backend;          /* writes the assembly */
} Cpu;

extern const Cpu cpu_z80;

/* the selected CPU (by default the Z80); cell.h's functions read its cell width and byte
 * order. Call before compiling anything. */
extern const Cpu *cpu;
void cpu_select(const Cpu *c);

#endif
