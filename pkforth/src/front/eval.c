/* eval.c - the compile-time evaluator.
 *
 * Runs Forth on the host while the program is being compiled: code outside definitions,
 * IMMEDIATE words, defining words with CREATE ... DOES>. Cells are Values, so an address
 * of the data space, of a string or of a word stays symbolic and is emitted as a label
 * expression. Plain numeric addresses go to a scratch 64 KB RAM that is not emitted.
 * Cells are as wide as the CPU says (cell.h); arithmetic that can overflow is done in 64
 * bits, or unsigned for doubles.
 */
#include "compile.h"
#include "../platform.h"
#include "../fmath.h"
#include <string.h>
#include <stdlib.h>
#include <setjmp.h>

/* ---------------------------------------------------------------- data stack */

void ds_push(Compiler *c, Value v)
{
    if (c->dsp >= DSTACK_MAX) diag_fatal(c->loc, "compile-time stack overflow");
    v.n = cell_of(v.n);
    c->ds[c->dsp++] = v;
}

Value ds_pop(Compiler *c)
{
    if (c->dsp <= 0) diag_fatal(c->loc, "compile-time stack underflow");
    return c->ds[--c->dsp];
}

static int num(Compiler *c, Value v)
{
    if (v.sym) diag_fatal(c->loc, "an address cannot be used as a number at compile time");
    return cell_of(v.n);
}

static int pop_n(Compiler *c) { return num(c, ds_pop(c)); }
static ucell pop_u(Compiler *c) { return ucell_of(pop_n(c)); }
static void push_n(Compiler *c, int64_t n) { ds_push(c, val_num(cell_of(n))); }
static void push_flag(Compiler *c, int f) { push_n(c, f ? -1 : 0); }

static dcell pop_d(Compiler *c)         /* double: high cell on top */
{
    int hi = pop_n(c), lo = pop_n(c);
    return dcell_make(hi, lo);
}

/* any value wrapped to a double (unsigned arithmetic wraps without overflow) */
static void push_d(Compiler *c, uint64_t d)
{
    push_n(c, dcell_lo(d));
    push_n(c, dcell_hi(d));
}

/* a float: Forth850's 32 bits, two cells of 16 bits each, the high one on top */
static uint32_t pop_f(Compiler *c)
{
    int hi = pop_n(c), lo = pop_n(c);
    return float_make(hi, lo);
}
/* f32's comparison: -1, 0 or 1 as a is below, equal to or above b; 2 if one is a NaN */
static int f32_cmp(uint32_t a, uint32_t b)
{
    int64_t ka, kb;
    if ((a & 0x7FFFFFFFu) > 0x7F800000u || (b & 0x7FFFFFFFu) > 0x7F800000u) return 2;
    ka = a >> 31 ? -(int64_t)(a & 0x7FFFFFFFu) : (int64_t)a;
    kb = b >> 31 ? -(int64_t)(b & 0x7FFFFFFFu) : (int64_t)b;
    return ka < kb ? -1 : ka > kb;
}
static void push_f(Compiler *c, uint32_t f) { push_n(c, float_lo(f)); push_n(c, float_hi(f)); }
/* an f64: four cells of 16 bits, the highest on top */
static uint64_t pop_f64(Compiler *c)
{
    uint64_t d = 0;
    int i;
    for (i = 3; i >= 0; i--) d |= (uint64_t)(pop_n(c) & 0xFFFF) << 16 * i;
    return d;
}
static void push_f64(Compiler *c, uint64_t d)
{
    int i;
    for (i = 0; i < 4; i++) push_n(c, f64_cell(d, i));
}


/* ---------------------------------------------------------------- memory */

static int rt_base_cell(Compiler *c, Value a)
{
    return a.sym && a.sym->kind == SYM_RT && strcmp(a.sym->name, "rt_base") == 0 && a.n == 0;
    (void)c;
}

static unsigned char *mem_ptr(Compiler *c, Value a, int n, int write)
{
    Program *p = c->p;
    if (!a.sym) {
        unsigned long u = (unsigned long)ucell_of(a.n);
        unsigned char *m = hram_at(c, u, n);
        if (!m) diag_fatal(c->loc, "address %lXh: the compile-time RAM has at most %d banks of 64 KB, and a cell cannot cross from one to the next",
                           u, HRAM_BANKS);
        return m;
    }
    switch (a.sym->kind) {
    case SYM_DATA:
        if (a.n < 0 || a.n + n > p->dcap) diag_fatal(c->loc, "data space address out of range");
        return &p->dmem[a.n];
    case SYM_STR:
        if (write) diag_fatal(c->loc, "cannot write into a string literal at compile time");
        if (a.n < 0 || a.n + n > a.sym->len + 1) diag_fatal(c->loc, "string address out of range");
        return &a.sym->bytes[a.n];
    default:
        diag_fatal(c->loc, "this address cannot be read or written at compile time");
    }
    return NULL;
}

Value eval_fetch(Compiler *c, Value a)
{
    unsigned char *m;
    Value v;
    if (rt_base_cell(c, a)) return val_num(c->base);
    m = mem_ptr(c, a, cell_bytes(), 0);
    v = val_num(cell_get(m));
    if (a.sym && a.sym->kind == SYM_DATA && c->p->dreloc[a.n]) v.sym = c->p->dreloc[a.n];
    return v;
}

void eval_store(Compiler *c, Value a, Value x)
{
    unsigned char *m;
    if (rt_base_cell(c, a)) {
        c->base = num(c, x);
        if (c->base < 2 || c->base > 36) diag_fatal(c->loc, "BASE out of range");
        return;
    }
    m = mem_ptr(c, a, cell_bytes(), 1);
    cell_put(m, x.n);
    if (a.sym && a.sym->kind == SYM_DATA) {         /* no cell that overlaps this one is an address now */
        Sym **r = c->p->dreloc;
        int k;
        for (k = 1; k < cell_bytes(); k++) {
            if (a.n - k >= 0) r[a.n - k] = NULL;
            r[a.n + k] = NULL;
        }
        r[a.n] = x.sym;
        if (x.sym) x.sym->used = 1;
    } else if (x.sym) diag_fatal(c->loc, "an address can only be stored in the data space at compile time");
}

int eval_cfetch(Compiler *c, Value a) { return *mem_ptr(c, a, 1, 0); }

void eval_cstore(Compiler *c, Value a, int x)
{
    *mem_ptr(c, a, 1, 1) = (unsigned char)x;
    if (a.sym && a.sym->kind == SYM_DATA) {         /* the cells that hold this byte */
        int k;
        for (k = 0; k < cell_bytes() && a.n - k >= 0; k++) c->p->dreloc[a.n - k] = NULL;
    }
}

static Value addr_add(Compiler *c, Value a, int n)
{
    (void)c;
    a.n += n;
    if (!a.sym) a.n = cell_of(a.n);
    return a;
}

/* ---------------------------------------------------------------- CATCH / THROW */

typedef struct Catch { jmp_buf jb; int dsp, depth; Loc loc; struct Catch *prev; } Catch;
static Catch *catch_top;
static int thrown;

static void do_throw(Compiler *c, int n)
{
    if (!n) return;
    if (!catch_top) diag_fatal(c->loc, "uncaught THROW %d at compile time", n);
    thrown = n;
    longjmp(catch_top->jb, 1);
}

/* ---------------------------------------------------------------- output (to stderr) */

FILE *eval_out;

static void host_emit(int ch)
{
    FILE *f = eval_out ? eval_out : stderr;
    if (ch == 10 || ch == 13) fputc('\n', f);
    else if (ch >= 32) fputc(ch, f);
}

/* ---------------------------------------------------------------- primitives */

/* the name the program used for the primitive that eval_word runs (an F word of --float bcd
 * names a primitive of BASIC's numbers) */
static const char *prim_as;

static void too_early(Compiler *c, Prim p)
{
    const char *nm = prim_as ? prim_as : prim_info[p].name;
    if (prim_info[p].flags & PF_MACHINE) {
        char buf[200];
        if (!platform_provides(c->p->plat, prim_needs(p)))
            diag_fatal(c->loc, "%s is only available with %s", nm,
                       platforms_providing(prim_needs(p), buf, sizeof buf));
        if (c->p->fmode == FM_BCD && p >= P_BDUP && p <= P_BCLEAR)
            diag_fatal(c->loc, "%s: with --float bcd, the float words compute only in compiled code (BASIC's routines)", nm);
        diag_fatal(c->loc, "%s is a machine word: it runs only in compiled code, not at compile time", nm);
    }
    if ((prim_info[p].flags & PF_SEGMENTS) && !cpu->segments)
        diag_fatal(c->loc, "%s is only available with a processor of the 8086 family", nm);
    diag_fatal(c->loc, "%s is not available at compile time (it needs the machine)", nm);
}

/* --float bcd at compile time: the float stack's own words, on numbers that are 8-byte
 * strings (c->fbcd); the arithmetic needs the ROM. 1 if p is one of them. */
static int eval_bcd(Compiler *c, Prim p)
{
    Sym *a, *b;
    Value addr;
    unsigned char t[8];
    int i;
    switch (p) {
    case P_BLIT:                    /* a literal, or F@ */
        addr = ds_pop(c);
        if (addr.sym && addr.sym->kind == SYM_STR && addr.n == 0 && addr.sym->len == 8) { fbcd_push(c, addr.sym); return 1; }
        for (i = 0; i < 8; i++) t[i] = (unsigned char)eval_cfetch(c, addr_add(c, addr, i));
        fbcd_push(c, sym_str(c->p, t, 8));
        return 1;
    case P_BFSTORE:                 /* F! */
        addr = ds_pop(c);
        a = fbcd_pop(c);
        for (i = 0; i < 8; i++) eval_cstore(c, addr_add(c, addr, i), a->bytes[i]);
        return 1;
    case P_BDUP: a = fbcd_pop(c); fbcd_push(c, a); fbcd_push(c, a); return 1;
    case P_BDROP: fbcd_pop(c); return 1;
    case P_BSWAP: a = fbcd_pop(c); b = fbcd_pop(c); fbcd_push(c, a); fbcd_push(c, b); return 1;
    case P_BOVER: a = fbcd_pop(c); b = fbcd_pop(c); fbcd_push(c, b); fbcd_push(c, a); fbcd_push(c, b); return 1;
    default: return 0;
    }
}

void eval_prim(Compiler *c, Prim p)
{
    Value a, b, x;
    int n, m;
    ucell u, v;
    dcell d, e;
    switch (p) {
    case P_DUP: a = ds_pop(c); ds_push(c, a); ds_push(c, a); break;
    case P_DROP: ds_pop(c); break;
    case P_SWAP: b = ds_pop(c); a = ds_pop(c); ds_push(c, b); ds_push(c, a); break;
    case P_OVER: b = ds_pop(c); a = ds_pop(c); ds_push(c, a); ds_push(c, b); ds_push(c, a); break;
    case P_ROT: x = ds_pop(c); b = ds_pop(c); a = ds_pop(c); ds_push(c, b); ds_push(c, x); ds_push(c, a); break;
    case P_MROT: x = ds_pop(c); b = ds_pop(c); a = ds_pop(c); ds_push(c, x); ds_push(c, a); ds_push(c, b); break;
    case P_NIP: b = ds_pop(c); ds_pop(c); ds_push(c, b); break;
    case P_TUCK: b = ds_pop(c); a = ds_pop(c); ds_push(c, b); ds_push(c, a); ds_push(c, b); break;
    case P_QDUP: a = ds_pop(c); ds_push(c, a); if (a.sym || a.n) ds_push(c, a); break;
    case P_TWODUP: b = ds_pop(c); a = ds_pop(c); ds_push(c, a); ds_push(c, b); ds_push(c, a); ds_push(c, b); break;
    case P_TWODROP: ds_pop(c); ds_pop(c); break;
    case P_TWOSWAP: {
        Value d4 = ds_pop(c), d3 = ds_pop(c), d2 = ds_pop(c), d1 = ds_pop(c);
        ds_push(c, d3); ds_push(c, d4); ds_push(c, d1); ds_push(c, d2);
        break;
    }
    case P_TWOOVER: {
        Value d4 = ds_pop(c), d3 = ds_pop(c), d2 = ds_pop(c), d1 = ds_pop(c);
        ds_push(c, d1); ds_push(c, d2); ds_push(c, d3); ds_push(c, d4); ds_push(c, d1); ds_push(c, d2);
        break;
    }
    case P_PICK:
        n = pop_n(c);
        if (n < 0 || n >= c->dsp) diag_fatal(c->loc, "PICK out of range");
        ds_push(c, c->ds[c->dsp - 1 - n]);
        break;
    case P_DEPTH: push_n(c, c->dsp); break;
    case P_CLEAR: c->dsp = 0; break;

    case P_PLUS:
        b = ds_pop(c); a = ds_pop(c);
        if (a.sym && b.sym) diag_fatal(c->loc, "cannot add two addresses");
        if (b.sym) { x = a; a = b; b = x; }
        ds_push(c, addr_add(c, a, b.n));
        break;
    case P_MINUS:
        b = ds_pop(c); a = ds_pop(c);
        if (a.sym && b.sym) {
            if (a.sym != b.sym) diag_fatal(c->loc, "cannot subtract addresses of different areas");
            push_n(c, a.n - b.n);
        } else if (b.sym) diag_fatal(c->loc, "cannot subtract an address from a number");
        else ds_push(c, addr_add(c, a, -b.n));
        break;
    case P_STAR: b = ds_pop(c); a = ds_pop(c); push_n(c, (int64_t)num(c, a) * num(c, b)); break;
    case P_SLASH: case P_MOD: case P_SLMOD:
        m = pop_n(c); n = pop_n(c);
        if (!m) diag_fatal(c->loc, "division by zero at compile time");
        if (p != P_SLASH) push_n(c, (int64_t)n % m);
        if (p != P_MOD) push_n(c, (int64_t)n / m);
        break;
    case P_STARSLASH: case P_STARSLMOD:
        m = pop_n(c); n = pop_n(c); d = (int64_t)pop_n(c) * n;
        if (!m) diag_fatal(c->loc, "division by zero at compile time");
        if (p == P_STARSLMOD) push_n(c, d % m);
        push_n(c, d / m);
        break;
    case P_NEGATE: push_n(c, -(int64_t)pop_n(c)); break;
    case P_ABS: n = pop_n(c); push_n(c, n < 0 ? -(int64_t)n : n); break;
    case P_MAX: m = pop_n(c); n = pop_n(c); push_n(c, n > m ? n : m); break;
    case P_MIN: m = pop_n(c); n = pop_n(c); push_n(c, n < m ? n : m); break;
    case P_UMAX: v = pop_u(c); u = pop_u(c); push_n(c, u > v ? u : v); break;
    case P_UMIN: v = pop_u(c); u = pop_u(c); push_n(c, u < v ? u : v); break;
    case P_INC: ds_push(c, addr_add(c, ds_pop(c), 1)); break;
    case P_DEC: ds_push(c, addr_add(c, ds_pop(c), -1)); break;
    case P_INC2: ds_push(c, addr_add(c, ds_pop(c), 2)); break;
    case P_CELLPLUS: ds_push(c, addr_add(c, ds_pop(c), cell_bytes())); break;
    case P_DEC2: ds_push(c, addr_add(c, ds_pop(c), -2)); break;
    case P_CHARPLUS: ds_push(c, addr_add(c, ds_pop(c), 1)); break;
    case P_CHARS: break;
    case P_ALIGNED:
        a = ds_pop(c);
        if (cpu->align > 1 && a.sym && a.sym->kind != SYM_DATA)
            diag_fatal(c->loc, "ALIGNED: only an address of the data space can be aligned at compile time");
        ds_push(c, addr_add(c, a, (cpu->align - (int)(ucell_of(a.n) % (ucell)cpu->align)) % cpu->align));
        break;
    case P_TWOSTAR: push_n(c, (int64_t)pop_n(c) * 2); break;
    case P_CELLS: push_n(c, (int64_t)pop_n(c) * cell_bytes()); break;
    case P_TWOSLASH: n = pop_n(c); push_n(c, n < 0 ? ~(~n >> 1) : n >> 1); break;
    case P_LSHIFT: m = pop_n(c); u = pop_u(c); push_n(c, m >= cell_bits || m < 0 ? 0 : (int64_t)((uint64_t)u << m)); break;
    case P_RSHIFT: m = pop_n(c); u = pop_u(c); push_n(c, m >= cell_bits || m < 0 ? 0 : (int64_t)(u >> m)); break;
    case P_MSTAR: m = pop_n(c); n = pop_n(c); push_d(c, (uint64_t)((int64_t)n * m)); break;
    case P_UMSTAR: v = pop_u(c); u = pop_u(c); push_d(c, (uint64_t)u * v); break;
    case P_UMSLMOD: {
        uint64_t ud;
        v = pop_u(c);
        ud = udcell_of((uint64_t)pop_d(c));
        if (!v) diag_fatal(c->loc, "division by zero at compile time");
        push_n(c, (int64_t)(ud % v));
        push_n(c, (int64_t)(ud / v));
        break;
    }
    case P_SMREM: case P_FMMOD:
        m = pop_n(c); d = pop_d(c);
        if (!m) diag_fatal(c->loc, "division by zero at compile time");
        e = m == -1 ? dcell_of(0 - (uint64_t)d) : d / m;        /* the smallest double / -1 wraps */
        if (p == P_FMMOD && m != -1 && (d % m) != 0 && ((d < 0) != (m < 0))) e--;
        push_n(c, (int64_t)dcell_of((uint64_t)d - (uint64_t)e * (uint64_t)(int64_t)m));
        push_n(c, e);
        break;
    case P_MPLUS: n = pop_n(c); push_d(c, (uint64_t)pop_d(c) + (uint64_t)(int64_t)n); break;
    case P_STOD: push_d(c, (uint64_t)(int64_t)pop_n(c)); break;
    case P_DPLUS: e = pop_d(c); d = pop_d(c); push_d(c, (uint64_t)d + (uint64_t)e); break;
    case P_DMINUS: e = pop_d(c); d = pop_d(c); push_d(c, (uint64_t)d - (uint64_t)e); break;
    case P_DNEGATE: push_d(c, 0 - (uint64_t)pop_d(c)); break;
    case P_DABS: d = pop_d(c); push_d(c, d < 0 ? 0 - (uint64_t)d : (uint64_t)d); break;
    case P_FPLUS: case P_FMINUS: case P_FSTAR: case P_FSLASH: {
        uint32_t r2 = pop_f(c), r1 = pop_f(c);
        push_f(c, p == P_FPLUS ? f32_add(r1, r2) : p == P_FMINUS ? f32_sub(r1, r2) : p == P_FSTAR ? f32_mul(r1, r2) :
            f32_div(r1, r2));
        break;
    }
    case P_F64ADD: case P_F64SUB: case P_F64MUL: case P_F64DIV: case P_F64CMP: {
        uint64_t r2 = pop_f64(c), r1 = pop_f64(c);
        if (p == P_F64CMP) push_n(c, f64_cmp(r1, r2));
        else push_f64(c, p == P_F64ADD ? f64_add(r1, r2) : p == P_F64SUB ? f64_sub(r1, r2) :
            p == P_F64MUL ? f64_mul(r1, r2) : f64_div(r1, r2));
        break;
    }
    case P_FTRUNC: push_f(c, f32_trunc(pop_f(c))); break;
    case P_FLOOR: push_f(c, f32_floor(pop_f(c))); break;
    case P_FROUND: push_f(c, f32_round(pop_f(c))); break;
    case P_FNEGATE: push_f(c, pop_f(c) ^ 0x80000000u); break;
    case P_FABS: push_f(c, pop_f(c) & 0x7FFFFFFFu); break;
    case P_DTOF: push_f(c, f32_from_i64(pop_d(c))); break;
    case P_FTOD: {
        int64_t r;
        if (f32_to_i64(pop_f(c), 2 * cell_bits, &r)) do_throw(c, -11);
        push_d(c, (uint64_t)r);
        break;
    }
    case P_FSCALE: {
        int up;
        n = pop_n(c);
        push_d(c, f32_scale10(pop_f(c), (int)(n < -999 ? -999 : n > 999 ? 999 : n), &up));
        push_flag(c, up);
        break;
    }
    /* f64's limbs (prims.h): each 16 bits in a cell, the lowest first */
    case P_NADD: case P_NSUB: case P_NMULS: case P_NMULADD: case P_NMULSUB:
    case P_NSHL: case P_NSHR: case P_NCMP: case P_NDIVS: {
        int nl = pop_n(c), i;
        uint32_t u = 0, k = 0, t;
        Value pa, pb = val_num(0);
        if (p == P_NMULS) k = (uint32_t)pop_n(c) & 0xFFFF;
        if (p == P_NMULS || p == P_NMULADD || p == P_NMULSUB || p == P_NSHL || p == P_NSHR || p == P_NDIVS)
            u = (uint32_t)pop_n(c) & 0xFFFF;
        if (p == P_NADD || p == P_NSUB || p == P_NMULADD || p == P_NMULSUB || p == P_NCMP) pb = ds_pop(c);
        pa = ds_pop(c);
#define LG(v, i) ((uint32_t)ucell_of(num(c, eval_fetch(c, addr_add(c, v, (i) * cell_bytes())))) & 0xFFFF)
#define LS(i, x) eval_store(c, addr_add(c, pa, (i) * cell_bytes()), val_num((x) & 0xFFFF))
        switch (p) {
        case P_NADD: for (i = 0; i < nl; i++) { t = LG(pa, i) + LG(pb, i) + k; LS(i, t); k = t >> 16; } break;
        case P_NSUB: for (i = 0; i < nl; i++) { t = LG(pa, i) - LG(pb, i) - k; LS(i, t); k = t >> 31; } break;
        case P_NMULS: for (i = 0; i < nl; i++) { t = LG(pa, i) * u + k; LS(i, t); k = t >> 16; } break;
        case P_NMULADD: for (i = 0; i < nl; i++) { t = LG(pa, i) + LG(pb, i) * u + k; LS(i, t); k = t >> 16; } break;
        case P_NMULSUB: {                   /* over n + 1 limbs of a: 1 if it went below 0 */
            uint64_t s;
            for (i = 0; i < nl; i++) {
                s = (uint64_t)LG(pa, i) - (uint64_t)LG(pb, i) * u - k;
                LS(i, (uint32_t)s); k = (uint32_t)(0 - (s >> 16)) & 0x1FFFF;
            }
            t = LG(pa, nl) - k; LS(nl, t); k = t >> 31;
            break;
        }
        case P_NSHL:
            for (i = 0; i < nl; i++) { t = LG(pa, i) << u | k; LS(i, t); k = (t >> 16) & 0xFFFF; }
            break;
        case P_NSHR:
            for (i = nl - 1; i >= 0; i--) { t = LG(pa, i) << (16 - u); LS(i, (t >> 16) | k); k = t & 0xFFFF; }
            if (!u) k = 0;
            break;
        case P_NCMP:
            for (i = nl - 1; i >= 0; i--) {
                uint32_t x = LG(pa, i), y = LG(pb, i);
                if (x != y) { k = x < y ? (uint32_t)-1 : 1; break; }
            }
            break;
        default:                            /* (N/S): u not 0, the remainder */
            if (!u) do_throw(c, -10);
            for (i = nl - 1; i >= 0; i--) { t = k << 16 | LG(pa, i); LS(i, t / u); k = t % u; }
            break;
        }
#undef LG
#undef LS
        push_n(c, p == P_NCMP ? (int32_t)k : (int64_t)k);
        break;
    }
    case P_FSPLUS: case P_FSMINUS: case P_FSSTAR: case P_FSSLASH:
    case P_FSTRUNC: case P_FSFLOOR: case P_FSROUND: {
        /* the floats at the top of the float stack (a: its pointer's cell), each two cells
         * as 2! stores them: the data-stack word on them, its result stored in place */
        int two = p == P_FSPLUS || p == P_FSMINUS || p == P_FSSTAR || p == P_FSSLASH, k;
        Value fa = ds_pop(c), sp = eval_fetch(c, fa);
        for (k = two ? 1 : 0; k >= 0; k--) {
            Value q = addr_add(c, sp, 2 * k * cell_bytes());
            ds_push(c, eval_fetch(c, addr_add(c, q, cell_bytes())));
            ds_push(c, eval_fetch(c, q));
        }
        eval_prim(c, p == P_FSPLUS ? P_FPLUS : p == P_FSMINUS ? P_FMINUS : p == P_FSSTAR ? P_FSTAR :
            p == P_FSSLASH ? P_FSLASH : p == P_FSTRUNC ? P_FTRUNC : p == P_FSFLOOR ? P_FLOOR : P_FROUND);
        if (two) {
            sp = addr_add(c, sp, 2 * cell_bytes());
            eval_store(c, fa, sp);
        }
        eval_store(c, sp, ds_pop(c));
        eval_store(c, addr_add(c, sp, cell_bytes()), ds_pop(c));
        break;
    }
    case P_FCMP: {
        uint32_t r2 = pop_f(c), r1 = pop_f(c);
        push_n(c, f32_cmp(r1, r2));
        break;
    }
    case P_FSCMP: {                         /* r2 at the top, r1 under it, each as 2! stores it */
        Value sp = eval_fetch(c, ds_pop(c));
        uint32_t f[2];
        int k;
        for (k = 0; k < 2; k++) {
            Value q = addr_add(c, sp, 2 * k * cell_bytes());
            f[k] = (uint32_t)(ucell_of(num(c, eval_fetch(c, q))) & 0xFFFF) << 16 |
                   (uint32_t)(ucell_of(num(c, eval_fetch(c, addr_add(c, q, cell_bytes())))) & 0xFFFF);
        }
        push_n(c, f32_cmp(f[1], f[0]));
        break;
    }
    case P_CLZ: {                           /* the zeros above the top bit of 16; 16 for 0 */
        uint32_t x = (uint32_t)pop_n(c) & 0xFFFF;
        int z = 16;
        while (x) { z--; x >>= 1; }
        push_n(c, z);
        break;
    }
    case P_DTOS:
        d = pop_d(c);
        if (d < cell_min() || d > ucell_max()) do_throw(c, -11);
        push_n(c, d);
        break;
    case P_UMDSTAR: v = pop_u(c); d = pop_d(c); push_d(c, udcell_of((uint64_t)d) * v); break;
    case P_MDSTAR: n = pop_n(c); d = pop_d(c); push_d(c, (uint64_t)d * (uint64_t)(int64_t)n); break;
    case P_D2STAR: push_d(c, (uint64_t)pop_d(c) * 2); break;
    case P_D2SLASH: d = pop_d(c); push_d(c, (uint64_t)(d < 0 ? ~(~d >> 1) : d >> 1)); break;

    case P_AND: m = pop_n(c); n = pop_n(c); push_n(c, n & m); break;
    case P_OR: m = pop_n(c); n = pop_n(c); push_n(c, n | m); break;
    case P_XOR: m = pop_n(c); n = pop_n(c); push_n(c, n ^ m); break;
    case P_INVERT: push_n(c, ~pop_n(c)); break;
    case P_EQ: case P_NE:
        b = ds_pop(c); a = ds_pop(c);
        n = a.sym == b.sym && cell_of(a.n) == cell_of(b.n);
        push_flag(c, p == P_EQ ? n : !n);
        break;
    case P_LT: case P_GT: case P_ULT: case P_UGT: {
        int64_t i, j;
        b = ds_pop(c); a = ds_pop(c);
        if (a.sym || b.sym) {
            /* two addresses of the same area keep their order (the program and its data
               are in the lower half of memory, so signed and unsigned agree) */
            if (a.sym != b.sym) diag_fatal(c->loc, "cannot compare addresses of different areas");
            i = a.n; j = b.n;
        } else if (p == P_ULT || p == P_UGT) {
            i = ucell_of(a.n); j = ucell_of(b.n);
        } else {
            i = cell_of(a.n); j = cell_of(b.n);
        }
        push_flag(c, p == P_LT || p == P_ULT ? i < j : i > j);
        break;
    }
    case P_ZEQ: case P_ZNE:
        a = ds_pop(c);              /* an address is never 0 */
        n = a.sym ? 1 : cell_of(a.n) != 0;
        push_flag(c, p == P_ZNE ? n : !n);
        break;
    case P_ZLT: push_flag(c, pop_n(c) < 0); break;
    case P_ZGT: push_flag(c, pop_n(c) > 0); break;
    case P_WITHIN: {
        ucell hi = pop_u(c), lo = pop_u(c), x2 = pop_u(c);
        push_flag(c, ucell_of((int64_t)x2 - lo) < ucell_of((int64_t)hi - lo));
        break;
    }
    case P_DZEQ: push_flag(c, pop_d(c) == 0); break;
    case P_DZLT: push_flag(c, pop_d(c) < 0); break;
    case P_DEQ: e = pop_d(c); d = pop_d(c); push_flag(c, d == e); break;
    case P_DLT: e = pop_d(c); d = pop_d(c); push_flag(c, d < e); break;
    case P_DULT: {
        uint64_t ue = udcell_of((uint64_t)pop_d(c)), ud = udcell_of((uint64_t)pop_d(c));
        push_flag(c, ud < ue);
        break;
    }

    case P_FETCH: ds_push(c, eval_fetch(c, ds_pop(c))); break;
    case P_STORE: a = ds_pop(c); x = ds_pop(c); eval_store(c, a, x); break;
    case P_CFETCH: push_n(c, eval_cfetch(c, ds_pop(c))); break;
    case P_CSTORE: a = ds_pop(c); n = pop_n(c); eval_cstore(c, a, n & 0xFF); break;
    case P_TWOFETCH: a = ds_pop(c); ds_push(c, eval_fetch(c, addr_add(c, a, cell_bytes()))); ds_push(c, eval_fetch(c, a)); break;
    case P_TWOSTORE: a = ds_pop(c); x = ds_pop(c); eval_store(c, a, x); eval_store(c, addr_add(c, a, cell_bytes()), ds_pop(c)); break;
    case P_PSTORE: a = ds_pop(c); x = ds_pop(c); eval_store(c, a, addr_add(c, eval_fetch(c, a), num(c, x))); break;
    case P_ON: eval_store(c, ds_pop(c), val_num(-1)); break;
    case P_OFF: eval_store(c, ds_pop(c), val_num(0)); break;
    case P_COUNT: a = ds_pop(c); ds_push(c, addr_add(c, a, 1)); push_n(c, eval_cfetch(c, a)); break;
    case P_CMOVE: case P_MOVE: case P_CMOVEUP: {
        int i, cnt = pop_n(c);
        Value dst = ds_pop(c), src = ds_pop(c);
        if (cnt <= 0) break;
        if (p == P_CMOVEUP || (p == P_MOVE && dst.sym == src.sym && dst.n > src.n))
            for (i = cnt - 1; i >= 0; i--) eval_cstore(c, addr_add(c, dst, i), eval_cfetch(c, addr_add(c, src, i)));
        else
            for (i = 0; i < cnt; i++) eval_cstore(c, addr_add(c, dst, i), eval_cfetch(c, addr_add(c, src, i)));
        break;
    }
    case P_FILL: {
        int i, ch = pop_n(c) & 0xFF, cnt = pop_n(c);
        Value dst = ds_pop(c);
        for (i = 0; i < cnt; i++) eval_cstore(c, addr_add(c, dst, i), ch);
        break;
    }

    case P_EMIT: host_emit(pop_n(c) & 0xFF); break;
    case P_TYPE: {
        int i, cnt = pop_n(c);
        a = ds_pop(c);
        for (i = 0; i < cnt; i++) host_emit(eval_cfetch(c, addr_add(c, a, i)));
        break;
    }
    case P_CR: host_emit(10); break;
    case P_SPACE: host_emit(' '); break;
    case P_PAGE: break;

    case P_EXECUTE:
        a = ds_pop(c);
        if (!a.sym || a.sym->kind != SYM_WORD || a.n) diag_fatal(c->loc, "EXECUTE: not an execution token");
        eval_word(c, a.sym->word);
        break;
    case P_CATCH: {
        Catch k;
        a = ds_pop(c);
        k.dsp = c->dsp;             /* the depth without the xt, for a THROW */
        k.depth = c->eval_depth;    /* of the words running, which a THROW ends */
        k.loc = c->loc;
        k.prev = catch_top;
        ds_push(c, a);              /* before setjmp: no local is used after a longjmp */
        catch_top = &k;
        if (setjmp(k.jb) == 0) {
            eval_prim(c, P_EXECUTE);
            catch_top = k.prev;
            push_n(c, 0);
        } else {
            catch_top = k.prev;
            c->dsp = k.dsp;
            c->eval_depth = k.depth;
            c->loc = k.loc;
            push_n(c, thrown);
        }
        break;
    }
    case P_THROW: n = pop_n(c); do_throw(c, n); break;
    case P_BASE: ds_push(c, val_addr(sym_rt(c->p, "rt_base"), 0)); break;
    case P_PAD: push_n(c, c->p->plat->pad); break;
    case P_DEFERCELL:
        a = ds_pop(c);
        if (!a.sym || a.sym->kind != SYM_WORD || a.sym->word->kind != W_DEFER || a.n)
            diag_fatal(c->loc, "not the execution token of a DEFER");
        ds_push(c, a.sym->word->val);
        break;
    case P_LNORM: {                         /* ( seg off -- seg' off' ), off' below 16 */
        int off = pop_n(c), seg = pop_n(c);
        if (!cpu->segments) too_early(c, p);
        push_n(c, seg + (int)(ucell_of(off) >> 4));
        push_n(c, off & 15);
        break;
    }
    case P_CATCHING: push_flag(c, catch_top != NULL); break;   /* ABORT" shows its message if 0 */
    case P_TIB: push_n(c, c->p->plat->tib); break;
    case P_UNDEF: do_throw(c, -256); break;

    case P_HERE: ds_push(c, val_addr(c->p->dsym, data_here(c))); break;
    case P_ALLOT: data_allot(c, pop_n(c)); break;
    case P_COMMA: data_comma(c, ds_pop(c)); break;
    case P_CCOMMA:
        eval_cstore(c, val_addr(c->p->dsym, data_here(c)), pop_n(c) & 0xFF);
        data_allot(c, 1);
        break;
    case P_ALIGN: data_align(c); break;

    case P_TOR: case P_RFROM: case P_RFETCH: case P_RDROP: case P_DUPTOR:
    case P_TWOTOR: case P_TWORFROM: case P_TWORFETCH:
        diag_fatal(c->loc, "%s outside a definition", prim_info[p].name);
        break;
    default:
        if (c->p->fmode == FM_BCD && eval_bcd(c, p)) break;
        too_early(c, p);
    }
}

/* ---------------------------------------------------------------- running definitions */

typedef struct { int idx, lim; } LoopState;

static void build_labels(Def *d)
{
    int i;
    if (d->labpos) return;
    d->labpos = xmalloc(sizeof(int) * (size_t)(d->nlabels + 1));
    for (i = 0; i < d->code.n; i++)
        if (d->code.a[i].op == I_LABEL) d->labpos[d->code.a[i].a] = i;
}

static void run_def(Compiler *c, Word *w)
{
    Def *d = w->def;
    Value *slots = xcalloc((size_t)d->nslots + 1, sizeof(Value));
    LoopState *loops = xcalloc((size_t)d->nloops + 1, sizeof(LoopState));
    int pc = 0;
    Loc saved = c->loc;
    if (++c->eval_depth > 2000) diag_fatal(c->loc, "compile-time recursion too deep");
    build_labels(d);
    while (pc < d->code.n) {
        Ir *x = &d->code.a[pc++];
        c->loc = x->loc;
        switch (x->op) {
        case I_LIT: ds_push(c, x->v); break;
        case I_PRIM: eval_prim(c, (Prim)x->a); break;
        case I_CALL: eval_word(c, x->w); break;
        case I_LABEL: case I_NOP: case I_BREAK: case I_UNLOOP: break;
        case I_BRANCH: pc = d->labpos[x->a]; break;
        case I_0BRANCH: { Value f = ds_pop(c); if (!f.sym && !f.n) pc = d->labpos[x->a]; break; }
        case I_DO: {
            int idx = pop_n(c), lim = pop_n(c);
            if (x->b && idx == lim) { pc = d->labpos[x->c]; break; }
            loops[x->a].idx = idx;
            loops[x->a].lim = lim;
            break;
        }
        case I_LOOP: {
            LoopState *l = &loops[x->a];
            l->idx = cell_of((int64_t)l->idx + 1);
            if (l->idx != l->lim) pc = d->labpos[x->b];
            break;
        }
        case I_PLOOP: {
            LoopState *l = &loops[x->a];
            int step = pop_n(c);
            int dd = cell_of((int64_t)l->idx - l->lim);
            int64_t r = (int64_t)dd + step;
            int crossed = step >= 0 ? (dd < 0 && r >= 0) : (dd >= 0 && r < 0);
            l->idx = cell_of((int64_t)l->idx + step);
            if (!crossed) pc = d->labpos[x->b];
            break;
        }
        case I_LEAVE: pc = d->labpos[x->c]; break;
        case I_LOOPI: push_n(c, loops[x->a].idx); break;
        case I_RPUSH: slots[x->a] = ds_pop(c); break;
        case I_RPOP: case I_RFETCH: ds_push(c, slots[x->a]); break;
        case I_SLIT: ds_push(c, x->v); push_n(c, x->b); break;
        case I_EXIT: pc = d->code.n; break;
        case I_DOES:
            if (!c->last_created) diag_fatal(c->loc, "DOES>: no CREATE before it");
            c->last_created->does = x->w;
            break;
        case I_COMPILE:
            if (!c->state || !c->def) diag_fatal(c->loc, "POSTPONE: nothing is being compiled");
            compile_ref(c, x->w);
            break;
        case I_COMPLIT: compile_lit(c, ds_pop(c)); break;
        case I_SPECIAL: special_run(c, (Special)x->a, x->b); break;
        }
    }
    free(slots);
    free(loops);
    c->eval_depth--;
    c->loc = saved;
}

void eval_word(Compiler *c, Word *w)
{
    Value v;
    switch (w->kind) {
    case W_PRIM:
        if (prim_info[w->prim].flags & PF_RSTACK) diag_fatal(c->loc, "%s outside a definition", w->name);
        if (prim_info[w->prim].flags & PF_MACHINE) prim_as = w->name;
        eval_prim(c, w->prim);
        prim_as = NULL;
        break;
    case W_COLON:
        if (!w->def) diag_fatal(c->loc, "%s is not finished yet", w->name);
        run_def(c, w);
        break;
    case W_CONST: ds_push(c, w->val); break;
    case W_CODE:
        diag_fatal(c->loc, "a CODE block runs only on the machine: not at compile time, nor with --run");
        break;
    case W_2CONST: ds_push(c, w->val); ds_push(c, w->val2); break;
    case W_CREATE:
        ds_push(c, w->val);
        if (w->does) run_def(c, w->does);
        break;
    case W_VALUE: ds_push(c, eval_fetch(c, w->val)); break;
    case W_2VALUE:
        ds_push(c, eval_fetch(c, addr_add(c, w->val, cell_bytes())));
        ds_push(c, eval_fetch(c, w->val));
        break;
    case W_DEFER:
        v = eval_fetch(c, addr_add(c, w->val, cpu->defer_oplen));
        if (!v.sym || v.sym->kind != SYM_WORD) diag_fatal(c->loc, "%s: deferred word not set", w->name);
        eval_word(c, v.sym->word);
        break;
    case W_SPECIAL:
        special_run(c, (Special)w->special, 0);
        break;
    }
}
