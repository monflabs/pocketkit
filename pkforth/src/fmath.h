/* fmath.h - floating point at compile time.
 *
 * pkforth's floats are IEEE 754 single precision (binary32), complete: +-0, subnormal
 * numbers, +-infinity and NaN, every result rounded to the nearest float, ties to even. Every
 * processor's runtime (rt/CPU/fmath*.asm) gives the same bits as this C code, which the
 * compiler uses for float literals and for the float words it computes at compile time.
 * There is one NaN: 7FC00000h (and its negation); an operation on a NaN gives it.
 *
 * A float is 32 bits in two cells of 16 bits each, whatever the cell width: the high cell
 * (sign, exponent, top of the mantissa) is the one on top of the data stack, as for a
 * double. The low cell holds its 16 bits as they are, the high cell sign-extended.
 */
#ifndef FMATH_H
#define FMATH_H

#include <stdint.h>

/* the two cells of a float (cell_of() wraps them to 16-bit cells), and a float from them */
static inline int float_lo(uint32_t f) { return (int)(f & 0xFFFF); }
static inline int float_hi(uint32_t f) { return (int)(f >> 16) - (f >> 31 ? 0x10000 : 0); }
static inline uint32_t float_make(int64_t hi, int64_t lo) { return ((uint32_t)hi & 0xFFFF) << 16 | ((uint32_t)lo & 0xFFFF); }

#define F32_NAN 0x7FC00000u

uint32_t f32_add(uint32_t a, uint32_t b);       /* F+ */
uint32_t f32_sub(uint32_t a, uint32_t b);       /* F-: a - b */
uint32_t f32_mul(uint32_t a, uint32_t b);       /* F* */
uint32_t f32_div(uint32_t a, uint32_t b);       /* F/: a / b */
uint32_t f32_trunc(uint32_t a);                 /* FTRUNC: to an integer value, toward zero */
uint32_t f32_floor(uint32_t a);                 /* FLOOR: toward minus infinity */
uint32_t f32_round(uint32_t a);                 /* FROUND: to the nearest, ties to even */
uint32_t f32_from_i64(int64_t i);               /* D>F, rounded to the nearest */
/* F>D: toward zero, to a signed integer of bits bits (32, 48 or 64: a double of the cell
 * width); 1 if NaN, infinite or out of range */
int f32_to_i64(uint32_t a, int bits, int64_t *r);

/* F.SCALE ( r n -- ud flag ), for REPRESENT: |a| * 10^n rounded to the nearest, ties to even
 * (*up: it was rounded up); 2^32 or more gives 2^32-1 and *up 0. The runtimes (rt/CPU/fscale.asm)
 * do the same steps on the same 36-byte number, described in fmath.c. */
uint32_t f32_scale10(uint32_t a, int n, int *up);

/* >FLOAT, as the prelude's (lib/prelude.fs) to the bit: 0 and *r, or 1 if s is not a number
 * or too large */
int fmath_atof(const char *s, int len, uint32_t *r);

/* >FLOAT of --float f64 (IEEE 754 binary64, lib/float/f64.fs): the first 19 significant
 * digits, the result correctly rounded; 0 and *r, or 1 if s is not a number or too large.
 * A double is four cells of 16 bits, the highest on top (sign-extended), as a float is two. */
int fmath_atod(const char *s, int len, uint64_t *r);
/* --float f64's arithmetic, IEEE 754 binary64, for the processors that have it as routines
 * (cpu.h): every NaN result is D_NAN; f64_cmp gives -1, 0 or 1 as a is below, equal to or
 * above b, 2 if one is a NaN */
#define D_NAN UINT64_C(0x7FF8000000000000)
uint64_t f64_add(uint64_t a, uint64_t b);
uint64_t f64_sub(uint64_t a, uint64_t b);
uint64_t f64_mul(uint64_t a, uint64_t b);
uint64_t f64_div(uint64_t a, uint64_t b);
int f64_cmp(uint64_t a, uint64_t b);
static inline int f64_cell(uint64_t d, int i)  /* cell i (0: the lowest 16 bits) */
{
    int v = (int)(d >> 16 * i & 0xFFFF);
    return i == 3 && v >= 0x8000 ? v - 0x10000 : v;
}

#endif
