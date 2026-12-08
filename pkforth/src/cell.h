/* cell.h - the target's integer types, the same on every host.
 *
 * A Forth cell is 16 bits, a double cell 32. pkforth computes with them at compile time
 * (constant folding, the compile-time evaluator), so their sizes must not depend on the
 * host's C compiler: they come from <stdint.h>, never from short, int, long or char,
 * whose sizes and signedness differ (long is 32 bits on Windows and 64 elsewhere; plain
 * char is unsigned on ARM Linux).
 *
 * cell_of() and dcell_of() wrap any value to the target's width without relying on
 * implementation-defined conversions. The checks at the end stop the build on a host
 * that breaks one of the remaining assumptions.
 */
#ifndef CELL_H
#define CELL_H

#include <stdint.h>
#include <limits.h>

typedef int16_t cell;       /* a Forth cell */
typedef uint16_t ucell;
typedef int32_t dcell;      /* a double cell */
typedef uint32_t udcell;

/* x wrapped to a signed 16-bit cell: -32768 .. 32767 */
static inline cell cell_of(int64_t x)
{
    int64_t u = x & 0xFFFF;
    return (cell)(u >= 0x8000 ? u - 0x10000 : u);
}

/* x wrapped to a signed 32-bit double cell */
static inline dcell dcell_of(int64_t x)
{
    int64_t u = x & INT64_C(0xFFFFFFFF);
    return (dcell)(u >= INT64_C(0x80000000) ? u - INT64_C(0x100000000) : u);
}

/* Host assumptions, checked at compile time (C99 has no static_assert: an array of
 * size -1 is an error). */
#define CELL_CHECK(name, cond) typedef char cell_check_##name[(cond) ? 1 : -1]
CELL_CHECK(byte_is_8_bits, CHAR_BIT == 8);
CELL_CHECK(int_is_32_bits_or_more, INT_MAX >= 2147483647);        /* products of two cells fit in an int */
CELL_CHECK(twos_complement, (-1 & 3) == 3);
CELL_CHECK(arithmetic_right_shift, (-2 >> 1) == -1);              /* >> of a negative int keeps the sign */

#endif
