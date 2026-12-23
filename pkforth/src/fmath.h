/* fmath.h - floating point at compile time.
 *
 * pkforth's floats are Forth850's: IEEE 754 single precision, computed by Forth850's
 * library (rt/z80/fmath_*.asm, from Robert van Engelen's mathr.asm). To give float
 * literals and floating-point words at compile time exactly the results of the program on
 * the machine, the compiler runs that same machine code (src/fmath_code.c, made by
 * tools/fmath.py) on its Z80 emulator (src/z80/z80cpu.h).
 *
 * A float is 32 bits in two cells of 16 bits each, whatever the cell width: the high cell
 * (sign, exponent, top of the mantissa) is the one on top of the data stack, as for a
 * double. The low cell holds its 16 bits as they are, the high cell sign-extended, so that
 * the comparisons of doubles (D< D0< D=, which the prelude's F< F0< F= use) order floats as
 * they do on 16-bit cells.
 */
#ifndef FMATH_H
#define FMATH_H

#include <stdint.h>

/* the two cells of a float (cell_of() wraps them to 16-bit cells), and a float from them */
static inline int float_lo(uint32_t f) { return (int)(f & 0xFFFF); }
static inline int float_hi(uint32_t f) { return (int)(f >> 16) - (f >> 31 ? 0x10000 : 0); }
static inline uint32_t float_make(int64_t hi, int64_t lo) { return ((uint32_t)hi & 0xFFFF) << 16 | ((uint32_t)lo & 0xFFFF); }

typedef struct { const char *name; unsigned addr; } FmathEntry;

extern const unsigned fmath_org, fmath_size;
extern const unsigned char fmath_code[];
extern const FmathEntry fmath_entries[];

/* Each returns 0, or 1 when the library reports an error (carry set): out of range, or a
 * string that is not a number. */
int fmath_op2(const char *routine, uint32_t r1, uint32_t r2, uint32_t *r);  /* fadd fsuby fmul fdivy: r1 op r2 */
int fmath_op1(const char *routine, uint32_t x, uint32_t *r);    /* fneg fabs ftrunc ffloor fround itof ftoi */
int fmath_atof(const char *s, int len, uint32_t *r);            /* >FLOAT: the low byte of len, as Forth850 */
/* REPRESENT: (len & 255) digits of x into buf (256 bytes); *exp = the decimal exponent as REPRESENT
 * gives it (the ftoa exponent + 1), *neg = 1 if x is negative */
void fmath_ftoa(uint32_t x, char *buf, int len, int *exp, int *neg);

#endif
