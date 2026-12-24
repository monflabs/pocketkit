/* fmath.c - IEEE 754 binary32 in integer C (see fmath.h): the same bits on every host, whatever
 * its own floating point, and the same as every processor's runtime (rt/CPU/fmath*.asm). */
#include <string.h>
#include "fmath.h"

#define SIGN 0x80000000u
#define INF 0x7F800000u
#define F_ONE 0x3F800000u
#define F_TEN 0x41200000u
#define F_1E10 0x501502F9u

static int is_nan(uint32_t a) { return (a & ~SIGN) > INF; }
static int is_inf(uint32_t a) { return (a & ~SIGN) == INF; }
static int is_zero(uint32_t a) { return !(a & ~SIGN); }

/* m * 2^(e-190), m != 0 (bit 63 of m weighs 2^(e-127)), rounded to the nearest float, ties to
 * even: an infinity when too large, a subnormal number or zero when too small */
static uint32_t roundpack(uint32_t sign, int e, uint64_t m)
{
    uint64_t rest, half = UINT64_C(1) << 39;
    uint32_t q;
    while (!(m >> 63)) { m <<= 1; e--; }
    if (e >= 255) return sign | INF;
    if (e < 1) {                                /* below the normal range: shift, keep a sticky bit */
        int sh = 1 - e;
        m = sh >= 64 ? 1 : (m >> sh) | ((m & ((UINT64_C(1) << sh) - 1)) != 0);
        e = 1;
    }
    q = (uint32_t)(m >> 40);
    rest = m & ((UINT64_C(1) << 40) - 1);
    if (rest > half || (rest == half && (q & 1))) q++;
    /* the significand's bit 23 adds 1 to the exponent field: a subnormal (e = 1, bit 23 clear)
     * gets the field 0, and a carry out of the rounding moves up to the next binade or infinity */
    return sign | (((uint32_t)(e - 1) << 23) + q);
}

/* a finite non-zero float: its significand with bit 23 set and its biased exponent (below 1
 * for a subnormal number) */
static void unpack(uint32_t a, int *e, uint32_t *m)
{
    int ex = (int)(a >> 23 & 255);
    uint32_t f = a & 0x7FFFFF;
    if (ex) { *e = ex; *m = f | 0x800000; return; }
    for (ex = 1; !(f & 0x800000); ex--) f <<= 1;
    *e = ex;
    *m = f;
}

uint32_t f32_add(uint32_t a, uint32_t b)
{
    uint32_t sa = a & SIGN, sb = b & SIGN, ma, mb, t;
    int ea, eb, d;
    uint64_t xa, xb, r;
    if (is_nan(a) || is_nan(b)) return F32_NAN;
    if (is_inf(a)) return is_inf(b) && sa != sb ? F32_NAN : a;
    if (is_inf(b)) return b;
    if (is_zero(a)) return is_zero(b) ? (sa & sb) : b;     /* -0 + -0 = -0, else +0 */
    if (is_zero(b)) return a;
    unpack(a, &ea, &ma);
    unpack(b, &eb, &mb);
    if (ea < eb || (ea == eb && ma < mb)) {     /* a: the larger magnitude */
        d = ea; ea = eb; eb = d;
        t = ma; ma = mb; mb = t;
        t = sa; sa = sb; sb = t;
    }
    xa = (uint64_t)ma << 39;
    xb = (uint64_t)mb << 39;
    d = ea - eb;
    if (d >= 63) xb = 1;
    else if (d) xb = (xb >> d) | ((xb & ((UINT64_C(1) << d) - 1)) != 0);
    if (sa == sb) r = xa + xb;
    else if (!(r = xa - xb)) return 0;          /* x - x = +0 */
    return roundpack(sa, ea + 1, r);
}

uint32_t f32_sub(uint32_t a, uint32_t b) { return f32_add(a, b ^ SIGN); }

uint32_t f32_mul(uint32_t a, uint32_t b)
{
    uint32_t s = (a ^ b) & SIGN, ma, mb;
    int ea, eb;
    if (is_nan(a) || is_nan(b)) return F32_NAN;
    if (is_inf(a) || is_inf(b)) return is_zero(a) || is_zero(b) ? F32_NAN : s | INF;
    if (is_zero(a) || is_zero(b)) return s;
    unpack(a, &ea, &ma);
    unpack(b, &eb, &mb);
    return roundpack(s, ea + eb - 126, ((uint64_t)ma * mb) << 16);
}

uint32_t f32_div(uint32_t a, uint32_t b)
{
    uint32_t s = (a ^ b) & SIGN, ma, mb;
    int ea, eb;
    uint64_t q, n;
    if (is_nan(a) || is_nan(b)) return F32_NAN;
    if (is_inf(a)) return is_inf(b) ? F32_NAN : s | INF;
    if (is_inf(b)) return s;
    if (is_zero(b)) return is_zero(a) ? F32_NAN : s | INF;
    if (is_zero(a)) return s;
    unpack(a, &ea, &ma);
    unpack(b, &eb, &mb);
    n = (uint64_t)ma << 40;
    q = n / mb;
    q |= (n % mb) != 0;                         /* sticky */
    return roundpack(s, ea - eb + 150, q);
}

/* to an integer value: mode 0 toward zero, 1 down, 2 to the nearest (ties to even) */
static uint32_t to_integral(uint32_t a, int mode)
{
    int e = (int)(a >> 23 & 255);
    uint32_t s = a & SIGN, mask, frac, half;
    if (is_nan(a)) return F32_NAN;
    if (e >= 150 || is_zero(a)) return a;       /* already an integer, or infinite */
    if (e < 127) {                              /* |a| < 1 */
        if (mode == 1) return s ? SIGN | F_ONE : 0;
        if (mode == 2 && e == 126 && (a & 0x7FFFFF)) return s | F_ONE;
        return s;
    }
    mask = (1u << (150 - e)) - 1;               /* the bits of the fraction */
    frac = a & mask;
    if (!frac) return a;
    half = (mask + 1) >> 1;
    if ((mode == 1 && s) || (mode == 2 && (frac > half || (frac == half && (a & (mask + 1))))))
        return (a & ~mask) + mask + 1;          /* one more in magnitude */
    return a & ~mask;
}

uint32_t f32_trunc(uint32_t a) { return to_integral(a, 0); }
uint32_t f32_floor(uint32_t a) { return to_integral(a, 1); }
uint32_t f32_round(uint32_t a) { return to_integral(a, 2); }

uint32_t f32_from_i64(int64_t i)
{
    if (!i) return 0;
    return roundpack(i < 0 ? SIGN : 0, 190, i < 0 ? 0 - (uint64_t)i : (uint64_t)i);
}

int f32_to_i64(uint32_t a, int bits, int64_t *r)
{
    int e = (int)(a >> 23 & 255);
    uint64_t mag, lim = UINT64_C(1) << (bits - 1);  /* -lim .. lim - 1 */
    uint32_t m = (a & 0x7FFFFF) | 0x800000;
    if (is_nan(a) || is_inf(a)) return 1;
    if (e < 127) { *r = 0; return 0; }          /* |a| < 1, and zero */
    if (e > 126 + bits) return 1;               /* |a| >= 2^bits */
    mag = e >= 150 ? (uint64_t)m << (e - 150) : m >> (150 - e);
    if (a & SIGN ? mag > lim : mag >= lim) return 1;
    *r = a & SIGN ? (int64_t)(0 - mag) : (int64_t)mag;
    return 0;
}

/* ---------------------------------------------------------------- >FLOAT */

/* n * 10^e correctly rounded (n < 10^9, e in -54..38), as the prelude's >F.MAKE: with big
 * integers, n * 5^e (or n / 5^-e, a quotient of 31 or 32 bits and a sticky bit) * 2^e */
#define BIGW 8                                  /* 256 bits, 32-bit words, the lowest first */
typedef struct { uint32_t w[BIGW]; } Big;

static void big_mul(Big *a, uint32_t k)
{
    uint64_t c = 0;
    int i;
    for (i = 0; i < BIGW; i++) { c += (uint64_t)a->w[i] * k; a->w[i] = (uint32_t)c; c >>= 32; }
}
static int big_bits(const Big *a)
{
    int i, n;
    for (i = BIGW - 1; i >= 0; i--)
        if (a->w[i]) {
            uint32_t w = a->w[i];
            for (n = 0; w; n++) w >>= 1;
            return i * 32 + n;
        }
    return 0;
}
static void big_shl(Big *a, int n)
{
    int i;
    for (; n > 0; n--) {
        for (i = BIGW - 1; i > 0; i--) a->w[i] = a->w[i] << 1 | a->w[i - 1] >> 31;
        a->w[0] <<= 1;
    }
}
static int big_cmp(const Big *a, const Big *b)
{
    int i;
    for (i = BIGW - 1; i >= 0; i--) if (a->w[i] != b->w[i]) return a->w[i] < b->w[i] ? -1 : 1;
    return 0;
}
static void big_sub(Big *a, const Big *b)
{
    uint64_t borrow = 0;
    int i;
    for (i = 0; i < BIGW; i++) {
        uint64_t d = (uint64_t)a->w[i] - b->w[i] - borrow;
        a->w[i] = (uint32_t)d;
        borrow = d >> 63;
    }
}

static uint32_t exact10(uint32_t n, int e)
{
    Big a, b;
    int i, k;
    uint64_t q = 0;
    memset(&a, 0, sizeof a);
    a.w[0] = n;
    if (e >= 0) {
        uint64_t m;
        int sh;
        for (i = 0; i < e; i++) big_mul(&a, 5);
        sh = big_bits(&a) - 63;                 /* its top 63 bits, and a sticky bit */
        if (sh <= 0) return roundpack(0, e + 190, (uint64_t)a.w[1] << 32 | a.w[0]);
        m = 0;
        for (i = BIGW * 32 - 1; i >= 0; i--) {
            int bit = (int)(a.w[i / 32] >> (i % 32) & 1);
            if (!bit) continue;                 /* a set bit is below bit sh + 63 */
            if (i >= sh) m |= (uint64_t)1 << (i - sh); else m |= 1;
        }
        return roundpack(0, e + sh + 190, m);
    }
    memset(&b, 0, sizeof b);
    b.w[0] = 1;
    for (i = 0; i < -e; i++) big_mul(&b, 5);
    k = 31 - (big_bits(&a) - big_bits(&b));     /* a * 2^k / b: 31 or 32 bits */
    if (k >= 0) big_shl(&a, k); else big_shl(&b, -k);
    big_shl(&b, 32);
    for (i = 0; i < 33; i++) {                  /* the quotient, bit by bit */
        q <<= 1;
        if (big_cmp(&a, &b) >= 0) { big_sub(&a, &b); q |= 1; }
        if (i < 32) {
            int j;
            for (j = 0; j < BIGW - 1; j++) b.w[j] = b.w[j] >> 1 | b.w[j + 1] << 31;
            b.w[BIGW - 1] >>= 1;
        }
    }
    /* q * 2^(e-k), and a sticky bit for the remainder, below every bit that rounding looks at */
    for (i = 0; i < BIGW && !a.w[i]; i++) ;
    return roundpack(0, e - k - 31 + 190, q << 31 | (i < BIGW));
}

int fmath_atof(const char *s, int len, uint32_t *r)
{
    int i = 0, neg = 0, nd = 0, sc = 0, pt = 0, dg = 0, ex = 0, eneg = 0;
    uint32_t n = 0, x;
    if (i < len && (s[i] == '+' || s[i] == '-')) neg = s[i++] == '-';
    for (; i < len; i++) {                      /* the significand: its first 9 significant digits */
        char c = s[i];
        if (c == '.' && !pt) { pt = 1; continue; }
        if (c < '0' || c > '9') break;
        dg = 1;
        if (nd < 9) {
            n = n * 10 + (uint32_t)(c - '0');
            if (n) nd++;
            if (pt) sc--;
        } else if (!pt) {
            sc++;
        }
    }
    if (!dg) return 1;
    if (i < len && (s[i] == 'E' || s[i] == 'e' || s[i] == 'D' || s[i] == 'd')) {
        i++;
        if (i < len && (s[i] == '+' || s[i] == '-')) eneg = s[i++] == '-';
        for (; i < len && s[i] >= '0' && s[i] <= '9'; i++)
            if ((ex = ex * 10 + (s[i] - '0')) > 999) ex = 999;
    }
    if (i != len) return 1;
    ex = sc + (eneg ? -ex : ex);
    x = !n || ex < -54 ? 0 : ex > 38 ? INF : exact10(n, ex);
    if (neg) x ^= SIGN;
    if ((x & INF) == INF) return 1;             /* too large */
    *r = x;
    return 0;
}
