/* fscale_check.c - f32_scale10() (src/fmath.c, F.SCALE) on the operands read from stdin, a float's
 * bits in hex and n a line: prints the result and the flag, for fmath_check.py to compare
 * with Python's exact fractions. */
#include <stdio.h>
#include <stdint.h>
#include "fmath.h"

int main(void)
{
    unsigned a;
    int n, up;
    while (scanf("%x %d", &a, &n) == 2) {
        uint32_t q = f32_scale10(a, n, &up);
        printf("%lu %d\n", (unsigned long)q, up);
    }
    return 0;
}
