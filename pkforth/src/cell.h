/* cell.h - the target's integer types, the same on every host.
 *
 * A Forth cell is as wide as the selected CPU says (cpu.h): 16, 24 or 32 bits, and a double
 * cell twice that. pkforth computes with them at compile time (constant folding, the
 * compile-time evaluator), so the host types that hold them are fixed-size types from
 * <stdint.h>, wide enough for every CPU: a cell is held in 32 bits, a double in 64. They
 * never come from short, int, long or char, whose sizes and signedness differ (long is 32
 * bits on Windows and 64 elsewhere; plain char is unsigned on ARM Linux).
 *
 * cell_of() and dcell_of() wrap any value to the target's width, sign-extended, without
 * relying on implementation-defined conversions; ucell_of() and udcell_of() give the same
 * bits unsigned. Arithmetic that can overflow 64 bits is done on unsigned values (doubles
 * of a 32-bit CPU are 64 bits wide). cell_get() and cell_put() read and write a cell in the
 * target's byte order. The checks at the end stop the build on a host that breaks one of
 * the remaining assumptions.
 */
#ifndef CELL_H
#define CELL_H

#include <stdint.h>
#include <limits.h>

typedef int32_t cell;       /* a Forth cell, sign-extended to 32 bits */
typedef uint32_t ucell;
typedef int64_t dcell;      /* a double cell, sign-extended to 64 bits */
typedef uint64_t udcell;

extern int cell_bits;       /* the selected CPU's cell width (cpu_select in cpu.h) */
extern int cell_big_endian;

static inline int cell_bytes(void) { return cell_bits / 8; }

/* u wrapped to bits (1..64), as a signed value */
static inline int64_t wrap_signed(uint64_t u, int bits)
{
    uint64_t m = bits >= 64 ? UINT64_MAX : (UINT64_C(1) << bits) - 1;
    u &= m;
    if (u >> (bits - 1)) return -(int64_t)(m - u) - 1;     /* u - 2^bits, without overflow */
    return (int64_t)u;
}

static inline uint64_t cell_mask(void) { return (UINT64_C(1) << cell_bits) - 1; }
static inline uint64_t dcell_mask(void) { return 2 * cell_bits >= 64 ? UINT64_MAX : (UINT64_C(1) << 2 * cell_bits) - 1; }

/* x wrapped to a cell: -32768 .. 32767 with 16-bit cells */
static inline cell cell_of(int64_t x) { return (cell)wrap_signed((uint64_t)x, cell_bits); }
static inline ucell ucell_of(int64_t x) { return (ucell)((uint64_t)x & cell_mask()); }
/* x wrapped to a double cell */
static inline dcell dcell_of(uint64_t x) { return wrap_signed(x, 2 * cell_bits); }
static inline udcell udcell_of(uint64_t x) { return x & dcell_mask(); }

/* the smallest signed and the largest unsigned cell */
static inline int64_t cell_min(void) { return -(int64_t)(UINT64_C(1) << (cell_bits - 1)); }
static inline int64_t ucell_max(void) { return (int64_t)cell_mask(); }

/* the two cells of a double, and a double from its two cells */
static inline cell dcell_lo(uint64_t d) { return cell_of((int64_t)(d & cell_mask())); }
static inline cell dcell_hi(uint64_t d) { return cell_of((int64_t)((d >> cell_bits) & cell_mask())); }
static inline dcell dcell_make(int64_t hi, int64_t lo) { return dcell_of((uint64_t)ucell_of(hi) << cell_bits | ucell_of(lo)); }

/* a cell in memory, in the target's byte order */
static inline cell cell_get(const unsigned char *m)
{
    uint64_t u = 0;
    int i, n = cell_bytes();
    for (i = 0; i < n; i++) u |= (uint64_t)m[cell_big_endian ? n - 1 - i : i] << (8 * i);
    return cell_of((int64_t)u);
}

static inline void cell_put(unsigned char *m, int64_t x)
{
    uint64_t u = (uint64_t)x;
    int i, n = cell_bytes();
    for (i = 0; i < n; i++) m[cell_big_endian ? n - 1 - i : i] = (unsigned char)(u >> (8 * i) & 0xFF);
}

/* Host assumptions, checked at compile time (C99 has no static_assert: an array of
 * size -1 is an error). */
#define CELL_CHECK(name, cond) typedef char cell_check_##name[(cond) ? 1 : -1]
CELL_CHECK(byte_is_8_bits, CHAR_BIT == 8);
CELL_CHECK(int_is_32_bits_or_more, INT_MAX >= 2147483647);        /* an int holds any cell */
CELL_CHECK(twos_complement, (-1 & 3) == 3);
CELL_CHECK(arithmetic_right_shift, (-2 >> 1) == -1 && (INT64_C(-2) >> 1) == -1);  /* >> keeps the sign */

#endif
