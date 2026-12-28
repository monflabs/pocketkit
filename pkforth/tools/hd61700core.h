/* hd61700core.h - Hitachi's HD61700, the processor of Casio's PB-1000, FX-870P, VX-3 and VX-4,
 * for pkforth's emulators: hd61700sim.c (a plain machine) and vxsim.c (the FX-870P and VX-4). One
 * source file includes it. C99, no other dependency.
 *
 * Written from the descriptions of the processor: the instruction list of HD61, Ao's assembler,
 * with the operations and flags he and Casio's PB-1000 technical handbook give, and the facts that
 * Piotr Piatek found on the machine (flags of the word operations, cycles, the memory banks). An
 * opcode that nobody has described stops the machine.
 *
 * Main registers $0 to $31 (after $31 comes $0). A second operand is a register, or the one whose
 * number is in SX, SY or SZ. Addresses have 18 bits: a bank from UA (bits 0-1 the program, 2-3
 * the stacks, 4-5 IX and ($n), 6-7 IZ) and 16 bits; below (IB >> 6) * 4000h the bank is 0. The
 * bank of the program changes one instruction after UA does.
 *
 * Time: 3 cycles a byte of the instruction, and its own; 921 kHz on the machines. */
#ifndef HD61700CORE_H
#define HD61700CORE_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { FL_NZ = 0x80, FL_C = 0x40, FL_NLZ = 0x20, FL_NUZ = 0x10, FL_SW = 0x08, FL_APO = 0x04 };
enum { R_PE, R_PD, R_IB, R_UA, R_IA, R_IE, R_TM };          /* the 8-bit registers, in r8[] */

typedef struct Hd {
    uint8_t m[32];                      /* $0 to $31 */
    uint16_t ix, iy, iz, us, ss, pc, ky;
    uint8_t s[4];                       /* SX, SY, SZ */
    uint8_t r8[8];
    uint8_t f, serv, fetch_ua;
    int slow, off;                      /* SLW; the power is off (OFF) */
    uint64_t cyc;
    const char *stop;                   /* why the machine stopped, or NULL */
    uint16_t pc0;                       /* the instruction being run */
    int op;
    /* the machine */
    int (*rb)(struct Hd *c, uint32_t a);
    void (*wb)(struct Hd *c, uint32_t a, int v);
    int (*word)(struct Hd *c, uint32_t a);  /* the internal ROM: words; -1 where memory is bytes */
    int (*port)(struct Hd *c);              /* the pins of the port; NULL: PD */
    void (*wrote)(struct Hd *c, int reg);   /* PE, PD, IA or IE was written; may be NULL */
    int (*keys)(struct Hd *c);              /* KY, read; NULL: 0 */
    int (*lcd)(struct Hd *c, int nibble);   /* a nibble to and from the display; NULL: none */
    void (*lcd_ctl)(struct Hd *c, int v);   /* v >= 0: PPO; -1: a transfer begins; may be NULL */
    /* the instruction's fetch */
    int words, at;                      /* it is in the internal ROM; the byte's number */
    uint32_t seg;
} Hd;

static inline uint32_t hd_addr(Hd *c, int bank, int a)
{
    a &= 0xFFFF;
    if (a < (c->r8[R_IB] << 8 & 0xC000)) bank = 0;
    return (uint32_t)(bank & 3) << 16 | (uint32_t)a;
}

/* the next byte of the instruction: the internal ROM's words give their two bytes in turn */
static int hd_fetch(Hd *c)
{
    int b;
    if (c->words) {
        int w = c->word(c, hd_addr(c, (int)c->seg, c->pc));
        b = c->at++ & 1 ? w >> 8 & 255 : w & 255;
        if (c->at & 1) c->cyc += 4; else c->pc++;
        return b;
    }
    b = c->rb(c, hd_addr(c, (int)c->seg, c->pc));
    c->pc++;
    c->cyc += 3;
    return b;
}

static void hd_goto(Hd *c, int a) { c->pc = (uint16_t)a; c->at = 0; }

/* the target of a relative jump, whose byte is fetched */
static int hd_rel(Hd *c)
{
    int at, d;
    if (c->words && (c->at & 1)) at = c->pc;
    else { at = c->pc; if (c->words) hd_fetch(c); }
    d = hd_fetch(c);
    return (at + (d & 0x80 ? 0x80 - d : d)) & 0xFFFF;
}

static int hd_abs(Hd *c)
{
    int l = hd_fetch(c);
    if (c->words) hd_fetch(c);
    return l | hd_fetch(c) << 8;
}

static inline int hd_w(Hd *c, int r) { return c->m[r & 31] | c->m[(r + 1) & 31] << 8; }
static inline void hd_setw(Hd *c, int r, int v) { c->m[r & 31] = (uint8_t)v; c->m[(r + 1) & 31] = (uint8_t)(v >> 8); }
static inline void hd_flag(Hd *c, int f, int on) { c->f = (uint8_t)(on ? c->f | f : c->f & ~f); }

/* the flags of a result: nz, whether any of it is not 0; hi, the byte whose halves LZ and UZ test */
static void hd_flags(Hd *c, int nz, int hi, int carry)
{
    c->f &= 0x0F;
    if (nz) c->f |= FL_NZ;
    if (hi & 0x0F) c->f |= FL_NLZ;
    if (hi & 0xF0) c->f |= FL_NUZ;
    if (carry) c->f |= FL_C;
}

static int hd_cond(Hd *c, int cc)
{
    switch (cc & 7) {
    case 0: return !(c->f & FL_NZ);
    case 1: return !(c->f & FL_C);
    case 2: return !(c->f & FL_NLZ);
    case 3: return !(c->f & FL_NUZ);
    case 4: return (c->f & FL_NZ) != 0;
    case 5: return (c->f & FL_C) != 0;
    case 6: return (c->f & FL_NLZ) != 0;
    default: return 1;
    }
}

/* the second operand's register: b is the instruction's second byte; in full, its number is in the
 * byte third (multi-byte operations), or in the next one (third < 0) */
static int hd_src(Hd *c, int b, int third)
{
    int k = b >> 5 & 3;
    if (k < 3) return c->s[k] & 31;
    return (third >= 0 ? third : hd_fetch(c)) & 31;
}

static int hd_count(int b) { int n = (b >> 5 & 7) + 1; return n < 2 ? 2 : n; }

static int hd_alu(int op, int a, int b, int *carry)       /* a byte; the operation: op's low 4 bits */
{
    int r = 0, x;
    switch (op & 7) {
    case 0: r = a + b + *carry; *carry = r > 255; break;
    case 1: r = a - b - *carry; *carry = r < 0; break;
    case 2:                                                 /* BCD */
        b += *carry;
        r = (a & 15) + (b & 15);
        if (r > 9) r = ((r + 6) & 15) | 16;
        r += (a & 0xF0) + (b & 0x1F0);
        if (r > 0x9F) r = ((r + 0x60) & 255) | 256;
        *carry = r > 255;
        break;
    case 3:
        b += *carry;
        x = (a & 15) - (b & 15);
        if (x < 0) x -= 6;
        r = (a & 0xF0) - (b & 0x1F0) + x;
        *carry = r < 0;
        if (r < 0) r -= 0x60;
        break;
    case 4: r = a & b; *carry = 0; break;
    case 5: r = ~(a & b); *carry = 1; break;
    case 6: r = a | b; *carry = 1; break;
    case 7: r = a ^ b; *carry = 0; break;
    }
    return r & 255;
}

/* the ALU operation op on n bytes, from registers d and s up; store: into d */
static void hd_alu_n(Hd *c, int op, int d, int s, int n, int store)
{
    int carry = 0, any = 0, r = 0;
    while (n--) {
        r = hd_alu(op, c->m[d & 31], c->m[s & 31], &carry);
        if (store) c->m[d & 31] = (uint8_t)r;
        any |= r;
        d++; s++;
    }
    hd_flags(c, any, r, carry);
}

static void hd_push(Hd *c, uint16_t *sp, int v) { --*sp; c->wb(c, hd_addr(c, c->r8[R_UA] >> 2, *sp), v & 255); }
static int hd_pop(Hd *c, uint16_t *sp) { int v = c->rb(c, hd_addr(c, c->r8[R_UA] >> 2, *sp)); ++*sp; return v; }

/* memory through ($n) or IX (iz 0), and through IZ */
static int hd_rd(Hd *c, int iz, int a) { return c->rb(c, hd_addr(c, c->r8[R_UA] >> (iz ? 6 : 4), a)); }
static void hd_wr(Hd *c, int iz, int a, int v) { c->wb(c, hd_addr(c, c->r8[R_UA] >> (iz ? 6 : 4), a), v & 255); }

static void hd_lcd_byte(Hd *c, int *v)
{
    int l = c->lcd ? c->lcd(c, *v & 15) : 15, h = c->lcd ? c->lcd(c, *v >> 4 & 15) : 15;
    *v = l | h << 4;
}

static uint16_t *hd_reg16(Hd *c, int k)
{
    switch (k) {
    case 0: return &c->ix;
    case 1: return &c->iy;
    case 2: return &c->iz;
    case 3: return &c->us;
    case 4: return &c->ss;
    default: return NULL;
    }
}

static void hd_cani(Hd *c)                      /* the highest interrupt asked for is done */
{
    int m;
    for (m = 0x10; m; m >>= 1)
        if (c->r8[R_IB] & m) { c->r8[R_IB] &= (uint8_t)~m; c->serv &= (uint8_t)~m; break; }
}

/* 18, 1A, 98, 9A: the shifts of a byte or a word. Down ones name the high register. */
static void hd_shift(Hd *c, int op, int b)
{
    int k = (b >> 5 & 3) | (op & 2) << 1, wide = op & 0x80, r = b & 31, v, x, cy = 0, bits = wide ? 16 : 8, down = !(k & 1);
    if (wide && down) r = (r - 1) & 31;
    v = wide ? hd_w(c, r) : c->m[r];
    x = v;
    switch (k) {
    case 0: x = v >> 1 | (c->f & FL_C ? 1 << (bits - 1) : 0); cy = v & 1; break;
    case 1: x = v << 1 | (c->f & FL_C ? 1 : 0); cy = v >> (bits - 1) & 1; break;
    case 2: x = v >> 1; cy = v & 1; break;
    case 3: x = v << 1; cy = v >> (bits - 1) & 1; break;
    case 4: x = v >> 4; break;
    case 5: x = v << 4; break;
    case 6: x = wide ? v >> 8 : 0; break;
    case 7: x = wide ? v << 8 : 0; break;
    }
    if (wide) hd_setw(c, r, x & 0xFFFF); else c->m[r] = (uint8_t)x;
    hd_flags(c, (x & (wide ? 0xFFFF : 0xFF)) != 0, wide && !down ? x >> 8 & 255 : x & 255, cy);
    c->cyc += wide ? 11 : 3;
}

/* DA, DB: n bytes by 4 or 8 bits, or complemented */
static void hd_multi(Hd *c, int op, int b)
{
    int n = hd_count(hd_fetch(c)), k = op == 0xDB ? 4 + (b >> 6 & 1) : b >> 5 & 3, r = b & 31, prev = 0, any = 0, x = 0;
    int one = k == 4;
    c->cyc += (uint64_t)(5 * n - 2);
    while (n--) {
        int v = c->m[r];
        if (k == 0) x = v >> 4 | prev << 4;
        else if (k == 1) x = v << 4 | prev >> 4;
        else if (k < 4) x = prev;
        else { x = (~v & 255) + one; one = x > 255; }
        x &= 255;
        prev = v;
        c->m[r] = (uint8_t)x;
        any |= x;
        r = (r + (k == 0 || k == 2 ? -1 : 1)) & 31;
    }
    hd_flags(c, any, x, k == 5 || (k == 4 && any));
}

/* the memory forms with IX and IZ. kind: 0 ST, 1 STI, 2 STD, 4 LD, 5 LDI, 6 LDD. n bytes. */
static void hd_index(Hd *c, int kind, int iz, int r, int off, int n)
{
    uint16_t *ir = iz ? &c->iz : &c->ix, a = (uint16_t)(*ir + off);
    int down = (kind & 3) == 2, step = down ? -1 : 1;
    while (n--) {
        if (kind & 4) c->m[r & 31] = (uint8_t)hd_rd(c, iz, a); else hd_wr(c, iz, a, c->m[r & 31]);
        a = (uint16_t)(a + step);
        r += step;
    }
    if (kind & 3) *ir = (uint16_t)(down ? a + 1 : a);
}

/* an instruction, or the start of an interrupt's routine */
static void hd_step(Hd *c)
{
    static const uint16_t vector[5] = { 0x32, 0x42, 0x52, 0x62, 0x72 };     /* IB bits 0 to 4 */
    int op, b = 0, r, x, y, i, n, jump = 0;
    uint64_t start = c->cyc;
    c->pc0 = c->pc;
    if (c->off) { c->cyc += 6; return; }
    if ((c->r8[R_IB] & 0x1F & ~c->serv) > c->serv) {
        hd_push(c, &c->ss, c->pc >> 8);
        hd_push(c, &c->ss, c->pc);
        for (i = 4; i > 0 && !(c->r8[R_IB] >> i & 1); i--) { }
        c->serv |= (uint8_t)(1 << i);
        c->pc = vector[i];
        c->cyc += c->r8[R_UA] & 3 ? 12 : 11;
        return;
    }
    c->seg = c->serv ? 0 : c->fetch_ua & 3u;
    c->fetch_ua = c->r8[R_UA];
    c->at = 0;
    c->words = c->word && c->word(c, hd_addr(c, (int)c->seg, c->pc)) >= 0;
    c->op = op = hd_fetch(c);

    /* conditional jumps, calls and returns */
    if ((op & 0xF8) == 0x30) { x = hd_abs(c); if (hd_cond(c, op)) hd_goto(c, x); c->cyc += 3; goto done; }
    if ((op & 0xF8) == 0x70) {
        x = hd_abs(c);
        c->cyc += 3;
        if (hd_cond(c, op)) {
            hd_push(c, &c->ss, (uint16_t)(c->pc - 1) >> 8);
            hd_push(c, &c->ss, c->pc - 1);
            hd_goto(c, x);
            c->cyc += 6;
        }
        goto done;
    }
    if ((op & 0xF8) == 0xB0) { x = hd_rel(c); if (hd_cond(c, op)) hd_goto(c, x); c->cyc += 3; goto done; }
    if ((op & 0xF8) == 0xF0) {
        c->cyc += 3;
        if (hd_cond(c, op)) { x = hd_pop(c, &c->ss); x |= hd_pop(c, &c->ss) << 8; hd_goto(c, x + 1); c->cyc += 8; }
        goto done;
    }
    if (op >= 0xF8) {
        c->cyc += 3;
        switch (op) {
        case 0xF8: break;
        case 0xF9: c->r8[R_TM] = 0; break;
        case 0xFA: c->slow = 0; break;
        case 0xFB: c->slow = 1; break;
        case 0xFC: hd_cani(c); break;
        case 0xFD:
            x = hd_pop(c, &c->ss); x |= hd_pop(c, &c->ss) << 8;
            hd_goto(c, x);
            hd_cani(c);
            c->cyc += c->r8[R_UA] & 3 ? 9 : 8;
            break;
        case 0xFE:
            c->r8[R_UA] = c->fetch_ua = 0;
            c->r8[R_IE] &= 0x1C; c->r8[R_IA] = 0; c->r8[R_IB] &= 0xE3; c->serv = 0;
            c->ix = c->iy = c->iz = 0;
            c->s[0] = c->s[1] = c->s[2] = 0;
            c->r8[R_PE] = 0;
            hd_goto(c, 0x0010);
            c->off = 1;
            hd_flag(c, FL_APO, c->f & FL_SW);
            if (c->wrote) c->wrote(c, R_PE);
            if (c->lcd_ctl) c->lcd_ctl(c, 0);
            break;
        case 0xFF:
            hd_push(c, &c->ss, (uint16_t)(c->pc - 1) >> 8);
            hd_push(c, &c->ss, c->pc - 1);
            hd_goto(c, 0x0022);
            c->cyc += 6;
            break;
        }
        goto done;
    }
    if (op == 0xD8 || op == 0xD9 || op == 0x58 || op == 0x59) {     /* BUP BDN BUPS BDNS */
        int step = op & 1 ? -1 : 1, find = op < 0x80;
        y = find ? hd_fetch(c) : c->m[0];
        for (;;) {
            x = hd_rd(c, 0, c->ix);
            hd_wr(c, 1, c->iz, x);
            c->cyc += 6;
            if ((find && x == y) || c->ix == c->iy) break;
            c->ix = (uint16_t)(c->ix + step);
            c->iz = (uint16_t)(c->iz + step);
        }
        if (find) hd_flags(c, x != y, (x - y) & 255, x < y); else hd_flags(c, x != 0, x, x < y);
        c->cyc += 3;
        goto done;
    }
    b = hd_fetch(c);
    r = b & 31;
    if (op == 0x5C || op == 0x5D || op == 0xDC || op == 0xDD) {     /* SUP SDN */
        int step = op & 1 ? -1 : 1;
        y = op & 0x80 ? c->m[r] : b;
        for (;;) {
            x = hd_rd(c, 0, c->ix);
            c->cyc += 6;
            if (x == y || c->ix == c->iy) break;
            c->ix = (uint16_t)(c->ix + step);
        }
        hd_flags(c, x != y, (x - y) & 255, x < y);
        c->cyc += 3;
        goto done;
    }
    if (op == 0x52) {
        if (c->lcd_ctl) c->lcd_ctl(c, -1);
        hd_lcd_byte(c, &b);
        c->cyc += 12;
        goto done;
    }

    /* $r with a register or a constant, a jump after it */
    if ((op & 0x30) == 0 && (op & 15) != 3) {
        int store = (op & 8) || (op & 15) == 2;
        jump = b & 0x80;
        switch (op >> 6) {
        case 0: case 1:
            y = op & 0x40 ? hd_fetch(c) : c->m[hd_src(c, b, -1)];
            c->cyc += 3;
            if ((op & 15) == 2) { c->m[r] = (uint8_t)y; break; }
            x = 0;
            i = hd_alu(op, c->m[r], y, &x);
            if (store) c->m[r] = (uint8_t)i;
            hd_flags(c, i, i, x);
            break;
        case 2:
            y = hd_src(c, b, -1);
            c->cyc += 8;
            if ((op & 15) == 2) { c->m[r] = c->m[y]; c->m[(r + 1) & 31] = c->m[(y + 1) & 31]; break; }
            hd_alu_n(c, op, r, y, 2, store);
            break;
        case 3:
            x = hd_fetch(c);
            n = hd_count(x);
            c->cyc += (uint64_t)(5 * n - 2);
            if (op == 0xCA || op == 0xCB) {                 /* a constant, 0 to 31 */
                int carry = x & 31, any = 0, v = 0;
                for (i = 0; i < n; i++) {
                    int cy = 0;
                    v = hd_alu(op, c->m[(r + i) & 31], carry, &cy);
                    c->m[(r + i) & 31] = (uint8_t)v;
                    any |= v;
                    carry = cy;
                }
                hd_flags(c, any, v, carry);
                break;
            }
            y = hd_src(c, b, x);
            if ((op & 15) == 2) { for (i = 0; i < n; i++) c->m[(r + i) & 31] = c->m[(y + i) & 31]; break; }
            if ((op & 7) < 2) op |= 2;                      /* C0, C1: ADBCM, SBBCM */
            hd_alu_n(c, op, r, y, n, store);
            break;
        }
        goto ext;
    }

    /* memory at IX or IZ: load and store, of a byte, a word or n bytes */
    if ((op & 0x30) == 0x20 && (op & 6) != 6 && (op & 14) != 14) {
        int size = op >> 6, off, kind = op >> 1 & 7;
        x = size == 3 ? hd_fetch(c) : -1;
        off = size == 1 ? hd_fetch(c) : c->m[hd_src(c, b, x)];
        if (b & 0x80) off = -off;
        n = size < 2 ? 1 : size == 2 ? 2 : hd_count(x);
        if ((kind & 3) == 2) c->cyc += (uint64_t)(3 + 3 * n);
        else c->cyc += (uint64_t)(5 + 3 * n);
        hd_index(c, kind, op & 1, r, off, n);
        goto done;
    }
    /* the stacks */
    if ((op & 0x36) == 0x26 && (op >> 6) != 1) {
        uint16_t *sp = op & 1 ? &c->us : &c->ss;
        int size = op >> 6;
        n = size == 0 ? 1 : size == 2 ? 2 : hd_count(hd_fetch(c));
        if (op & 8) for (i = 0; i < n; i++) c->m[(r + i) & 31] = (uint8_t)hd_pop(c, sp);
        else for (i = 0; i < n; i++) hd_push(c, sp, c->m[(r - i) & 31]);
        c->cyc += (uint64_t)(3 * n + (size == 0 ? 6 : size == 2 ? 6 : 3) + (op & 8 ? 2 : 0));
        goto done;
    }
    /* memory at IX or IZ, and a register added or subtracted */
    if ((op & 0x38) == 0x38 && op < 0xC0) {
        int wide = op & 0x80, off = op & 0x40 ? hd_fetch(c) : c->m[hd_src(c, b, -1)], base = op & 1 ? c->iz : c->ix, cy = 0, any = 0, v = 0;
        base += b & 0x80 ? -off : off;
        for (i = 0; i < (wide ? 2 : 1); i++) {
            v = hd_alu(op >> 1 & 1, hd_rd(c, op & 1, base + i), c->m[(r + i) & 31], &cy);
            if (op & 4) hd_wr(c, op & 1, base + i, v);
            any |= v;
        }
        hd_flags(c, any, v, cy);
        c->cyc += wide ? 15 : 9;
        goto done;
    }

    switch (op) {
    case 0x10: hd_wr(c, 0, hd_w(c, hd_src(c, b, -1)), c->m[r]); c->cyc += 8; jump = b & 0x80; break;
    case 0x11: c->m[r] = (uint8_t)hd_rd(c, 0, hd_w(c, hd_src(c, b, -1))); c->cyc += 8; jump = b & 0x80; break;
    case 0x90:
        x = hd_w(c, hd_src(c, b, -1));
        hd_wr(c, 0, x, c->m[r]);
        hd_wr(c, 0, x + 1, c->m[(r + 1) & 31]);
        c->cyc += 11; jump = b & 0x80;
        break;
    case 0x91:
        x = hd_w(c, hd_src(c, b, -1));
        c->m[r] = (uint8_t)hd_rd(c, 0, x);
        c->m[(r + 1) & 31] = (uint8_t)hd_rd(c, 0, x + 1);
        c->cyc += 11; jump = b & 0x80;
        break;
    case 0x50: case 0xD0:                                   /* ST n,($S)  STW nn,($S) */
        x = hd_w(c, c->s[(b >> 5 & 3) % 3] & 31);
        hd_wr(c, 0, x, hd_fetch(c));
        if (op == 0xD0) hd_wr(c, 0, x + 1, hd_fetch(c));
        c->cyc += op == 0xD0 ? 11 : 8;
        break;
    case 0x51: c->m[r] = (uint8_t)hd_fetch(c); c->cyc += 8; break;
    case 0xD1: c->m[r] = (uint8_t)hd_fetch(c); c->m[(r + 1) & 31] = (uint8_t)hd_fetch(c); c->cyc += 11; break;
    case 0x12: case 0x13: case 0x92: case 0x93: case 0xD2: case 0xD3:       /* the display */
        n = op < 0x80 ? 1 : op < 0xC0 ? 2 : hd_count(hd_fetch(c));
        if (c->lcd_ctl) c->lcd_ctl(c, -1);
        for (i = 0; i < n; i++) {
            x = op & 1 ? 0 : c->m[(r + i) & 31];
            hd_lcd_byte(c, &x);
            if (op & 1) c->m[(r + i) & 31] = (uint8_t)x;
        }
        c->cyc += (uint64_t)(3 + 8 * n);
        if (op < 0xC0) jump = b & 0x80;
        break;
    case 0x14: case 0x54:                                   /* PPO PFL */
        y = op & 0x40 ? hd_fetch(c) : c->m[r];
        if (b & 0x40) c->f = (uint8_t)((c->f & 0x0F) | (y & 0xF0));
        else if (c->lcd_ctl) c->lcd_ctl(c, y);
        c->cyc += 3;
        if (op == 0x14) jump = b & 0x80;
        break;
    case 0x15: case 0x55:                                   /* PSR */
        c->s[(b >> 5 & 3) % 3] = (uint8_t)((op & 0x40 ? b : c->m[r]) & 31);
        c->cyc += 3;
        if (op == 0x15) jump = b & 0x80;
        break;
    case 0x1D: c->m[r] = c->s[(b >> 5 & 3) % 3]; c->cyc += 3; jump = b & 0x80; break;
    case 0x16: case 0x17: case 0x56: case 0x57:             /* PST */
        i = (op & 1) << 2 | (b >> 5 & 3);
        y = op & 0x40 ? hd_fetch(c) : c->m[r];
        if (i == R_IB) c->r8[R_IB] = (uint8_t)((c->r8[R_IB] & 0x1F) | (y & 0xE0));
        else if (i < R_TM) c->r8[i] = (uint8_t)y;
        if (i == R_IE) { c->r8[R_IB] &= (uint8_t)(y >> 3 | 0xE0); c->serv &= (uint8_t)(y >> 3); }
        if (c->wrote && i != R_IB && i != R_UA) c->wrote(c, i);
        c->cyc += 3;
        if (!(op & 0x40)) jump = b & 0x80;
        break;
    case 0x1E: case 0x1F:                                   /* GST */
        i = (op & 1) << 2 | (b >> 5 & 3);
        c->m[r] = c->r8[i == 7 ? R_TM : i];
        c->cyc += 3; jump = b & 0x80;
        break;
    case 0x18: case 0x1A: case 0x98: case 0x9A: hd_shift(c, op, b); jump = b & 0x80; break;
    case 0x1B: case 0x9B:                                   /* CMP INV */
        x = op & 0x80 ? 0xFFFF : 0xFF;
        y = ((op & 0x80 ? hd_w(c, r) : c->m[r]) ^ x) + (b & 0x40 ? 0 : 1);
        y &= x;
        if (op & 0x80) hd_setw(c, r, y); else c->m[r] = (uint8_t)y;
        hd_flags(c, y, op & 0x80 ? y >> 8 : y, y || (b & 0x40));
        c->cyc += op & 0x80 ? 8 : 3; jump = b & 0x80;
        break;
    case 0x1C: case 0x9C:                                   /* GPO GFL */
        y = b & 0x40 ? c->f : c->port ? c->port(c) : c->r8[R_PD];
        c->m[r] = (uint8_t)y;
        if (op & 0x80) c->m[(r + 1) & 31] = (uint8_t)y;
        c->cyc += op & 0x80 ? 8 : 3; jump = b & 0x80;
        break;
    case 0x96: case 0x97: case 0xD6: case 0xD7: {           /* PRE */
        uint16_t *p = hd_reg16(c, (op & 1) << 2 | (b >> 5 & 3));
        if (op & 0x40) { y = hd_fetch(c); y |= hd_fetch(c) << 8; } else { y = hd_w(c, r); jump = b & 0x80; }
        if (p) *p = (uint16_t)y; else c->stop = "write to KY";
        c->cyc += 8;
        break;
    }
    case 0x9E: case 0x9F: {                                 /* GRE */
        uint16_t *p = hd_reg16(c, (op & 1) << 2 | (b >> 5 & 3));
        hd_setw(c, r, p ? *p : (c->ky & 0x0F00) | (c->keys ? c->keys(c) : 0));
        c->cyc += 8; jump = b & 0x80;
        break;
    }
    case 0xDA: case 0xDB: hd_multi(c, op, b); break;
    case 0xDE: hd_goto(c, hd_w(c, r)); c->cyc += 5; break;
    case 0xDF: x = hd_w(c, r); hd_goto(c, hd_rd(c, 0, x) | hd_rd(c, 0, x + 1) << 8); c->cyc += 5; break;
    default: c->stop = "unknown opcode"; goto done;
    }
ext:
    if (jump) hd_goto(c, hd_rel(c));
done:
    if (c->words && (c->at & 1)) c->pc++;                   /* a word is fetched whole */
    if (c->slow && !c->serv) c->cyc = start + ((c->cyc - start) << 4);
}

/* an interrupt asked for: bit is its bit in IB (0 the ON key .. 4 INT1); it wakes the machine */
static inline void hd_interrupt(Hd *c, int bit)
{
    if (c->r8[R_IE] >> 3 & bit) c->r8[R_IB] |= (uint8_t)bit;
}

#endif
