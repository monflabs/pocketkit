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

/* F.SCALE. With |a| = m * 2^e2 (m < 2^24), and n kept between -64 and 64 (which changes no
 * result): if n >= 0 and e2 + n >= 32, the result is at least 2^32. Otherwise B, an integer of
 * 36 bytes, is m * 2^(e2+n+152) (if e2+n+152 < 0, |a| * 10^n < 1/2: 0), then times 5^n (by 125,
 * then 5; 2^32 * 2^152 or more after a step: 2^32 or more), or divided by 5^-n (by 125, then 5;
 * a remainder sets the sticky bit). B / 2^152 is then the result: bytes 19 to 22 the integer,
 * byte 18 and below (and the sticky bit) the fraction. */
#define SC_N 36
#define SC_P 19                                 /* the integer's first byte: 2^152 */

static int sc_top(const uint8_t *b)              /* a byte at 2^184 or above is not 0 */
{
    int i;
    for (i = SC_P + 4; i < SC_N; i++) if (b[i]) return 1;
    return 0;
}

uint32_t f32_scale10(uint32_t a, int n, int *up)
{
    uint8_t b[SC_N];
    uint32_t m = a & 0x7FFFFF, q, x;
    int field = (int)(a >> 23 & 0xFF), e2, s, i, k, sticky = 0, rest;
    *up = 0;
    if (field) m |= 0x800000; else field = 1;
    if (!m) return 0;
    e2 = field - 150;
    if (n > 64) n = 64;
    if (n < -64) n = -64;
    if (n >= 0 && e2 + n >= 32) return 0xFFFFFFFFu;
    s = e2 + n + 152;
    if (s < 0) return 0;
    memset(b, 0, sizeof b);
    x = m << (s & 7);
    for (i = 0; i < 4; i++) b[(s >> 3) + i] = (uint8_t)(x >> 8 * i);
    for (k = n < 0 ? -n : n; k; ) {
        int d = k >= 3 ? 125 : 5;
        k -= k >= 3 ? 3 : 1;
        if (n > 0) {
            unsigned c = 0;
            for (i = 0; i < SC_N; i++) { c += b[i] * (unsigned)d; b[i] = (uint8_t)c; c >>= 8; }
            if (sc_top(b)) return 0xFFFFFFFFu;
        } else {
            unsigned r = 0;
            for (i = SC_N - 1; i >= 0; i--) { r = r << 8 | b[i]; b[i] = (uint8_t)(r / d); r %= d; }
            if (r) sticky = 1;
        }
    }
    if (sc_top(b)) return 0xFFFFFFFFu;
    q = (uint32_t)b[SC_P] | (uint32_t)b[SC_P + 1] << 8 | (uint32_t)b[SC_P + 2] << 16 | (uint32_t)b[SC_P + 3] << 24;
    rest = sticky | (b[SC_P - 1] & 0x7F);
    for (i = 0; i < SC_P - 1; i++) rest |= b[i];
    if (b[SC_P - 1] & 0x80 && (rest || q & 1)) {
        if (q == 0xFFFFFFFFu) return q;
        q++;
        *up = 1;
    }
    return q;
}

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
#define BIGW 32                                 /* 1024 bits, 32-bit words, the lowest first */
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

/* the forms of >FLOAT: an optional sign, digits with at most one point, then maybe an exponent
 * (E e D d, an optional sign, digits, at most 999). The first maxd significant digits make n,
 * the others count as 0s: the number is n * 10^*e. 1 if s is not one. */
static int parse_dec(const char *s, int len, int maxd, int *neg, uint64_t *n, int *e)
{
    int i = 0, nd = 0, sc = 0, pt = 0, dg = 0, ex = 0, eneg = 0;
    *neg = 0;
    *n = 0;
    if (i < len && (s[i] == '+' || s[i] == '-')) *neg = s[i++] == '-';
    for (; i < len; i++) {                      /* the significand: its first maxd significant digits */
        char c = s[i];
        if (c == '.' && !pt) { pt = 1; continue; }
        if (c < '0' || c > '9') break;
        dg = 1;
        if (nd < maxd) {
            *n = *n * 10 + (uint64_t)(c - '0');
            if (*n) nd++;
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
    *e = sc + (eneg ? -ex : ex);
    return 0;
}

int fmath_atof(const char *s, int len, uint32_t *r)
{
    int neg, ex;
    uint64_t n;
    uint32_t x;
    if (parse_dec(s, len, 9, &neg, &n, &ex)) return 1;
    x = !n || ex < -54 ? 0 : ex > 38 ? INF : exact10((uint32_t)n, ex);
    if (neg) x ^= SIGN;
    if ((x & INF) == INF) return 1;             /* too large */
    *r = x;
    return 0;
}

/* ---------------------------------------------------------------- binary64 (--float f64) */

#define D_SIGN (UINT64_C(1) << 63)
#define D_INF UINT64_C(0x7FF0000000000000)

/* m * 2^(b-1086), m != 0 (bit 63 of m weighs 2^(b-1023)), rounded to the nearest double, ties
 * to even, as (PACK) in lib/float/f64.fs: an infinity when too large, a subnormal number or
 * zero when too small */
static uint64_t roundpack64(uint64_t sign, int b, uint64_t m)
{
    uint64_t q, rest, half = 1u << 10;
    while (!(m >> 63)) { m <<= 1; b--; }
    if (b >= 2047) return sign | D_INF;
    if (b < 1) {                                /* below the normal range: shift, keep a sticky bit */
        int sh = 1 - b;
        m = sh >= 64 ? 1 : (m >> sh) | ((m & ((UINT64_C(1) << sh) - 1)) != 0);
        b = 1;
    }
    q = m >> 11;
    rest = m & 0x7FF;
    if (rest > half || (rest == half && (q & 1))) q++;
    return sign | (((uint64_t)(b - 1) << 52) + q);
}

/* the arithmetic of --float f64 on the processors that have it as routines (cpu.h's f64_native:
 * rt/m68k/f64.asm), the same bits as lib/float/f64-ops.fs gives on the others */
static int is_nan64(uint64_t a) { return (a & ~D_SIGN) > D_INF; }
static int is_inf64(uint64_t a) { return (a & ~D_SIGN) == D_INF; }
static int is_zero64(uint64_t a) { return !(a & ~D_SIGN); }

/* a finite non-zero double: its significand with bit 52 set and its biased exponent (below 1
 * for a subnormal number), a = m * 2^(e-1075) */
static void unpack64(uint64_t a, int *e, uint64_t *m)
{
    int ex = (int)(a >> 52 & 0x7FF);
    uint64_t f = a & ((UINT64_C(1) << 52) - 1);
    if (ex) { *e = ex; *m = f | UINT64_C(1) << 52; return; }
    for (ex = 1; !(f >> 52); ex--) f <<= 1;
    *e = ex;
    *m = f;
}

uint64_t f64_add(uint64_t a, uint64_t b)
{
    uint64_t sa = a & D_SIGN, sb = b & D_SIGN, ma, mb, t, r;
    int ea, eb, d;
    if (is_nan64(a) || is_nan64(b)) return D_NAN;
    if (is_inf64(a)) return is_inf64(b) && sa != sb ? D_NAN : a;
    if (is_inf64(b)) return b;
    if (is_zero64(a)) return is_zero64(b) ? (sa & sb) : b;  /* -0 + -0 = -0, else +0 */
    if (is_zero64(b)) return a;
    unpack64(a, &ea, &ma);
    unpack64(b, &eb, &mb);
    if (ea < eb || (ea == eb && ma < mb)) {     /* a: the larger magnitude */
        d = ea; ea = eb; eb = d;
        t = ma; ma = mb; mb = t;
        t = sa; sa = sb; sb = t;
    }
    ma <<= 10;                                  /* the leading bit at 62 */
    mb <<= 10;
    d = ea - eb;
    if (d >= 63) mb = 1;
    else if (d) mb = (mb >> d) | ((mb & ((UINT64_C(1) << d) - 1)) != 0);
    if (sa == sb) r = ma + mb;
    else if (!(r = ma - mb)) return 0;          /* x - x = +0 */
    return roundpack64(sa, ea + 1, r);
}

uint64_t f64_sub(uint64_t a, uint64_t b) { return f64_add(a, b ^ D_SIGN); }

uint64_t f64_mul(uint64_t a, uint64_t b)
{
    uint64_t s = (a ^ b) & D_SIGN, ma, mb, ll, lh, hl, hh, mid, lo, hi;
    int ea, eb;
    if (is_nan64(a) || is_nan64(b)) return D_NAN;
    if (is_inf64(a) || is_inf64(b)) return is_zero64(a) || is_zero64(b) ? D_NAN : s | D_INF;
    if (is_zero64(a) || is_zero64(b)) return s;
    unpack64(a, &ea, &ma);
    unpack64(b, &eb, &mb);
    /* the 106-bit product hi:lo from 32-bit halves */
    ll = (ma & 0xFFFFFFFFu) * (mb & 0xFFFFFFFFu);
    lh = (ma & 0xFFFFFFFFu) * (mb >> 32);
    hl = (ma >> 32) * (mb & 0xFFFFFFFFu);
    hh = (ma >> 32) * (mb >> 32);
    mid = lh + hl;                              /* below 2^54: no carry out */
    lo = ll + (mid << 32);
    hi = hh + (mid >> 32) + (lo < ll);
    /* its bits 105..42, and a sticky bit for the rest: m * 2^(ea+eb-2108) */
    return roundpack64(s, ea + eb - 1022, hi << 22 | lo >> 42 | ((lo & ((UINT64_C(1) << 42) - 1)) != 0));
}

uint64_t f64_div(uint64_t a, uint64_t b)
{
    uint64_t s = (a ^ b) & D_SIGN, ma, mb, q = 0;
    int ea, eb, i;
    if (is_nan64(a) || is_nan64(b)) return D_NAN;
    if (is_inf64(a)) return is_inf64(b) ? D_NAN : s | D_INF;
    if (is_inf64(b)) return s;
    if (is_zero64(b)) return is_zero64(a) ? D_NAN : s | D_INF;
    if (is_zero64(a)) return s;
    unpack64(a, &ea, &ma);
    unpack64(b, &eb, &mb);
    for (i = 63; i >= 0; i--) {                 /* ma / mb * 2^63, bit by bit (below 2^64) */
        if (ma >= mb) { ma -= mb; q |= UINT64_C(1) << i; }
        ma <<= 1;
    }
    return roundpack64(s, ea - eb + 1023, q | (ma != 0));
}

int f64_cmp(uint64_t a, uint64_t b)
{
    int64_t ka, kb;
    if (is_nan64(a) || is_nan64(b)) return 2;
    ka = a >> 63 ? -(int64_t)(a & ~D_SIGN) : (int64_t)a;
    kb = b >> 63 ? -(int64_t)(b & ~D_SIGN) : (int64_t)b;
    return ka < kb ? -1 : ka > kb;
}

/* n * 10^e correctly rounded (n < 10^19, e in -343..309), as f64.fs's >FLOAT: n * 5^e (or n
 * / 5^-e, a quotient of 63 or 64 bits and a sticky bit) * 2^e */
static uint64_t exact10_64(uint64_t n, int e)
{
    Big a, b;
    int i, k;
    uint64_t q = 0;
    memset(&a, 0, sizeof a);
    a.w[0] = (uint32_t)n;
    a.w[1] = (uint32_t)(n >> 32);
    if (e >= 0) {
        uint64_t m;
        int sh;
        for (i = 0; i < e; i++) big_mul(&a, 5);
        sh = big_bits(&a) - 64;                 /* its top 64 bits, and a sticky bit */
        if (sh <= 0) return roundpack64(0, e + 1086, (uint64_t)a.w[1] << 32 | a.w[0]);
        m = 0;
        for (i = BIGW * 32 - 1; i >= 0; i--) {
            int bit = (int)(a.w[i / 32] >> (i % 32) & 1);
            if (!bit) continue;
            if (i >= sh) m |= (uint64_t)1 << (i - sh); else m |= 1;
        }
        return roundpack64(0, e + sh + 1086, m);
    }
    memset(&b, 0, sizeof b);
    b.w[0] = 1;
    for (i = 0; i < -e; i++) big_mul(&b, 5);
    k = 63 - (big_bits(&a) - big_bits(&b));     /* a * 2^k / b: 63 or 64 bits */
    if (k >= 0) big_shl(&a, k); else big_shl(&b, -k);
    big_shl(&b, 64);
    for (i = 0; i < 65; i++) {                  /* the quotient, bit by bit */
        q <<= 1;
        if (big_cmp(&a, &b) >= 0) { big_sub(&a, &b); q |= 1; }
        if (i < 64) {
            int j;
            for (j = 0; j < BIGW - 1; j++) b.w[j] = b.w[j] >> 1 | b.w[j + 1] << 31;
            b.w[BIGW - 1] >>= 1;
        }
    }
    for (i = 0; i < BIGW && !a.w[i]; i++) ;     /* the remainder: a sticky bit */
    return roundpack64(0, e - k + 1086, q | (i < BIGW));
}

int fmath_atod(const char *s, int len, uint64_t *r)
{
    int neg, ex;
    uint64_t n, x;
    if (parse_dec(s, len, 19, &neg, &n, &ex)) return 1;
    x = !n || ex < -343 ? 0 : ex > 309 ? D_INF : exact10_64(n, ex);
    if ((x & D_INF) == D_INF) return 1;         /* too large */
    if (neg) x ^= D_SIGN;
    *r = x;
    return 0;
}
