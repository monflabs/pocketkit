/* fmath_check.c - src/fmath.c against the host's own IEEE 754 single and double precision:
 * random operands of every kind (zeros, subnormal numbers, infinities, NaNs, the normal range),
 * every operation, the same bits (any NaN for a NaN). Built and run by fmath_check.py.
 *
 *   fmath_check [N] [SEED]
 *
 * The host must compute in single precision (FLT_EVAL_METHOD 0: SSE, NEON...) with
 * subnormal numbers; the program checks that it does and gives up (exit 3) otherwise. */
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fmath.h"

static unsigned long long seed = 88172645463325252ULL;
static uint32_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return (uint32_t)(seed >> 11); }
static float f(uint32_t u) { float x; memcpy(&x, &u, 4); return x; }
static uint32_t u(float x) { uint32_t v; memcpy(&v, &x, 4); return v; }

static uint32_t any(void)
{
    uint32_t s = (rnd() & 1) << 31;
    switch (rnd() % 16) {
    case 0: return s;
    case 1: return s | 0x7F800000;
    case 2: return s | 0x7F800000 | (rnd() & 0x7FFFFF) | 1;
    case 3: case 4: return s | (rnd() & 0x7FFFFF);
    case 5: return s | (rnd() % 8) << 23 | (rnd() & 0x7FFFFF);
    case 6: return s | (247u + rnd() % 8) << 23 | (rnd() & 0x7FFFFF);
    case 7: case 8: return s | (110u + rnd() % 40) << 23 | (rnd() & (rnd() % 2 ? 0x7FFFFF : 0x7F0000));
    default: return rnd() | s;
    }
}

/* a double of every kind, as any() */
static uint64_t any64(void)
{
    uint64_t s = (uint64_t)(rnd() & 1) << 63, f = (uint64_t)rnd() << 32 | rnd();
    f &= UINT64_C(0xFFFFFFFFFFFFF);
    switch (rnd() % 16) {
    case 0: return s;
    case 1: return s | UINT64_C(0x7FF0000000000000);
    case 2: return s | UINT64_C(0x7FF0000000000000) | f | 1;
    case 3: case 4: return s | f;
    case 5: return s | (uint64_t)(rnd() % 8) << 52 | f;
    case 6: return s | (uint64_t)(2039 + rnd() % 8) << 52 | f;
    case 7: case 8: return s | (uint64_t)(1000 + rnd() % 100) << 52 | (rnd() % 2 ? f : f & UINT64_C(0xFF00000000000));
    default: return s | (uint64_t)rnd() << 32 | rnd();
    }
}
static double d(uint64_t v) { double x; memcpy(&x, &v, 8); return x; }
static uint64_t ud(double x) { uint64_t v; memcpy(&v, &x, 8); return v; }

static long bad;
static void check64(const char *what, uint64_t a, uint64_t b, uint64_t got, uint64_t want)
{
    if (isnan(d(want)) ? got == D_NAN : got == want) return;
    if (bad++ < 20) printf("%s %016llX %016llX: %016llX, the host %016llX\n", what, (unsigned long long)a,
                           (unsigned long long)b, (unsigned long long)got, (unsigned long long)want);
}
static void check(const char *what, uint32_t a, uint32_t b, uint32_t got, uint32_t want)
{
    if (isnan(f(want)) ? isnan(f(got)) && (got & 0x7FFFFFFF) == 0x7FC00000 : got == want) return;
    if (bad++ < 20) printf("%s %08X %08X: %08X, the host %08X\n", what, a, b, got, want);
}

int main(int argc, char **argv)
{
    long n = argc > 1 ? atol(argv[1]) : 1000000, k;
    volatile float x, y, r;
    if (argc > 2) seed ^= (unsigned long long)atoll(argv[2]) * 2654435761ULL;
    x = 1e-30f; y = 1e-10f; r = x * y;
    if (FLT_EVAL_METHOD != 0 || u(r) == 0) { printf("skip  the host has no plain single precision\n"); return 3; }
    for (k = 0; k < n; k++) {
        uint32_t a = any(), b = rnd() % 4 ? any() : a ^ (rnd() & 0x8000000F);
        x = f(a); y = f(b);
        r = x + y; check("F+", a, b, f32_add(a, b), u(r));
        r = x - y; check("F-", a, b, f32_sub(a, b), u(r));
        r = x * y; check("F*", a, b, f32_mul(a, b), u(r));
        r = x / y; check("F/", a, b, f32_div(a, b), u(r));
        r = truncf(x); check("FTRUNC", a, 0, f32_trunc(a), u(r));
        r = floorf(x); check("FLOOR", a, 0, f32_floor(a), u(r));
        r = rintf(x); check("FROUND", a, 0, f32_round(a), u(r));
        {                                       /* D>F and F>D, doubles of 32, 48 and 64 bits */
            static const int widths[3] = { 32, 48, 64 };
            int bits = widths[k % 3];
            int64_t d = (int64_t)((uint64_t)rnd() << 32 | rnd()), got;
            d >>= rnd() % 63;
            if (k % 5 == 0) d = (int64_t)(rnd() & 1 ? -1 : 1) * (int64_t)(rnd() % 1000);
            r = (float)d; check("D>F", (uint32_t)d, (uint32_t)(d >> 32), f32_from_i64(d), u(r));
            if (!isnan(x) && x >= -ldexpf(1, bits - 1) && x < ldexpf(1, bits - 1)) {
                int64_t want = (int64_t)x;      /* in range: the cast truncates */
                if (f32_to_i64(a, bits, &got) || got != want) {
                    if (bad++ < 20) printf("F>D/%d %08X: %lld, the host %lld\n", bits, a, (long long)got, (long long)want);
                }
            } else if (!f32_to_i64(a, bits, &got) && bad++ < 20) {
                printf("F>D/%d %08X: %lld, out of range for the host\n", bits, a, (long long)got);
            }
        }
    }
    if (DBL_MANT_DIG == 53 && FLT_EVAL_METHOD == 0)
        for (k = 0; k < n; k++) {               /* double precision: f64_add()... (the 68000's) */
            uint64_t a = any64(), b = rnd() % 4 ? any64() : a ^ (rnd() & 0x8000000F);
            volatile double p = d(a), q = d(b), s;
            int want;
            s = p + q; check64("F+ (f64)", a, b, f64_add(a, b), ud(s));
            s = p - q; check64("F- (f64)", a, b, f64_sub(a, b), ud(s));
            s = p * q; check64("F* (f64)", a, b, f64_mul(a, b), ud(s));
            s = p / q; check64("F/ (f64)", a, b, f64_div(a, b), ud(s));
            want = isnan(p) || isnan(q) ? 2 : p < q ? -1 : p > q;
            if (f64_cmp(a, b) != want && bad++ < 20)
                printf("(CMP) (f64) %016llX %016llX: %d, the host %d\n", (unsigned long long)a, (unsigned long long)b,
                       f64_cmp(a, b), want);
        }
    for (k = 0; k < n; k++) {                  /* literals: up to 9 digits, any exponent */
        char t[48];
        uint32_t got = 0, want;
        float h;
        unsigned long m = rnd() % (k % 2 ? 1000000000u : 100000u);
        int e = (int)(rnd() % 110) - 62, fail;
        snprintf(t, sizeof t, k % 3 ? "%lue%d" : "-%lu.E%d", m, e);
        fail = fmath_atof(t, (int)strlen(t), &got);
        h = strtof(t, NULL);
        want = u(h);
        if (isinf(h) ? !fail : fail || got != want) {
            if (bad++ < 20) printf(">FLOAT %s: %08X%s, the host %08X\n", t, got, fail ? " (refused)" : "", want);
        }
    }
    printf("%s %ld random operands, every operation: %ld differ%s\n", bad ? "FAIL " : "ok   ", n, bad,
           bad ? "" : " from the host's IEEE arithmetic and strtof");
    return bad ? 1 : 0;
}
