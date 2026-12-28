/* i86core.h - an 8086 / 80186 processor, for pkforth's emulators: i86sim.c (a plain machine,
 * DOS's .COM programs) and z1sim.c (Casio's Z-1 family). One source file includes it. C99, no
 * other dependency.
 *
 * Two levels: 0 is the 8086, 1 the 80186 (also the 80188 and the 80C188EB). At level 0 an instruction of the 80186 is an unknown opcode, which stops the
 * machine, so that code written for the 8086 is checked to be so; so are the opcodes Intel
 * does not document. The differences that programs can see are here too: the 80186 masks a shift
 * count to 5 bits, the 8086 does not.
 *
 * Time: the clock cycles of Intel's tables (the 8086 Family User's Manual; the 80186's data
 * sheet), the middle of the range for the multiplications and divisions, with the
 * address calculation for the 8086. A word at an odd address costs 4 more cycles, and so does
 * every word on the 8-bit bus of an 8088 or 80188 (bus8). The prefetch queue is not
 * modelled: a run of short instructions is slower on the chip. */
#ifndef I86CORE_H
#define I86CORE_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { AX, CX, DX, BX, SP, BP, SI, DI };
enum { ES, CS, SS, DS };
enum { F_C = 1, F_P = 4, F_A = 16, F_Z = 64, F_S = 128, F_T = 256, F_I = 512, F_D = 1024, F_O = 2048 };

typedef struct I86 {
    uint16_t r[8], s[4], ip, flags;
    int level, bus8;
    uint64_t cyc;
    uint8_t *mem;                       /* 1 MB */
    /* the machine: NULL for plain memory and ports that do nothing */
    int (*rb)(struct I86 *c, uint32_t a);
    void (*wb)(struct I86 *c, uint32_t a, int v);
    int (*in)(struct I86 *c, int port, int size);
    void (*out)(struct I86 *c, int port, int v, int size);
    int (*hook_int)(struct I86 *c, int n);  /* INT n: 1 if the machine did it itself */
    int halted;                         /* HLT: until an interrupt */
    const char *stop;                   /* why the machine stopped, or NULL */
    int inhibit;                        /* no interrupt before the next instruction (mov ss) */
    /* the instruction being run */
    int seg;                            /* the override, or -1 */
    int mod, reg, rm, ea_seg;
    uint16_t ea, ip0;
} I86;

static inline uint32_t i86_lin(int seg, int off) { return (((uint32_t)seg << 4) + (uint16_t)off) & 0xFFFFF; }
static inline int i86_rb(I86 *c, int seg, int off) { uint32_t a = i86_lin(seg, off); return c->rb ? c->rb(c, a) : c->mem[a]; }
static inline void i86_wb(I86 *c, int seg, int off, int v) { uint32_t a = i86_lin(seg, off); if (c->wb) c->wb(c, a, v & 255); else c->mem[a] = (uint8_t)v; }
static inline int i86_rw(I86 *c, int seg, int off)
{
    if (c->bus8 || (off & 1)) c->cyc += 4;
    return i86_rb(c, seg, off) | i86_rb(c, seg, off + 1) << 8;
}
static inline void i86_ww(I86 *c, int seg, int off, int v)
{
    if (c->bus8 || (off & 1)) c->cyc += 4;
    i86_wb(c, seg, off, v);
    i86_wb(c, seg, off + 1, v >> 8);
}

#define CY(a, b) (c->cyc += (uint64_t)(c->level ? (b) : (a)))

static inline int fetch(I86 *c) { return i86_rb(c, c->s[CS], c->ip++); }
static inline int fetchw(I86 *c) { int l = fetch(c); return l | fetch(c) << 8; }
static inline int sx(int b) { return (b & 0x80) ? (b | 0xFF00) & 0xFFFF : b & 0xFF; }

static inline void push(I86 *c, int v) { c->r[SP] = (uint16_t)(c->r[SP] - 2); i86_ww(c, c->s[SS], c->r[SP], v); }
static inline int pop(I86 *c) { int v = i86_rw(c, c->s[SS], c->r[SP]); c->r[SP] = (uint16_t)(c->r[SP] + 2); return v; }

static inline int getr(I86 *c, int w, int n) { return w ? c->r[n] : (n & 4) ? c->r[n & 3] >> 8 : c->r[n] & 255; }
static inline void setr(I86 *c, int w, int n, int v)
{
    if (w) c->r[n] = (uint16_t)v;
    else if (n & 4) c->r[n & 3] = (uint16_t)((c->r[n & 3] & 255) | (v & 255) << 8);
    else c->r[n] = (uint16_t)((c->r[n] & 0xFF00) | (v & 255));
}

/* the ModRM byte, and its address */
static void modrm(I86 *c)
{
    int b = fetch(c), seg = DS, base = 0, t = 0;
    c->mod = b >> 6; c->reg = b >> 3 & 7; c->rm = b & 7;
    if (c->mod == 3) return;
    switch (c->rm) {
    case 0: base = c->r[BX] + c->r[SI]; t = 7; break;
    case 1: base = c->r[BX] + c->r[DI]; t = 8; break;
    case 2: base = c->r[BP] + c->r[SI]; seg = SS; t = 8; break;
    case 3: base = c->r[BP] + c->r[DI]; seg = SS; t = 7; break;
    case 4: base = c->r[SI]; t = 5; break;
    case 5: base = c->r[DI]; t = 5; break;
    case 6: if (c->mod) { base = c->r[BP]; seg = SS; t = 5; } else { base = fetchw(c); t = 6; } break;
    default: base = c->r[BX]; t = 5; break;
    }
    if (c->mod == 1) { base += sx(fetch(c)); t += 4; }
    else if (c->mod == 2) { base += fetchw(c); t += 4; }
    if (c->seg >= 0) { seg = c->seg; t += 2; }
    c->ea = (uint16_t)base;
    c->ea_seg = c->s[seg];
    CY(t, 0);
}

static inline int getrm(I86 *c, int w)
{
    if (c->mod == 3) return getr(c, w, c->rm);
    return w ? i86_rw(c, c->ea_seg, c->ea) : i86_rb(c, c->ea_seg, c->ea);
}
static inline void setrm(I86 *c, int w, int v)
{
    if (c->mod == 3) setr(c, w, c->rm, v);
    else if (w) i86_ww(c, c->ea_seg, c->ea, v);
    else i86_wb(c, c->ea_seg, c->ea, v);
}

static inline void flag(I86 *c, int f, int on) { if (on) c->flags |= (uint16_t)f; else c->flags &= (uint16_t)~f; }
static inline int parity(int v) { v &= 255; v ^= v >> 4; v ^= v >> 2; v ^= v >> 1; return !(v & 1); }
static inline void szp(I86 *c, int w, int v)
{
    flag(c, F_S, v & (w ? 0x8000 : 0x80));
    flag(c, F_Z, !(v & (w ? 0xFFFF : 0xFF)));
    flag(c, F_P, parity(v));
}

/* add or adc sbb and sub xor cmp */
static int alu(I86 *c, int op, int w, int a, int b)
{
    int m = w ? 0xFFFF : 0xFF, h = w ? 0x8000 : 0x80, r, cy = 0;
    switch (op) {
    case 2: cy = c->flags & F_C;        /* fall through */
    case 0:
        r = a + b + cy;
        flag(c, F_C, r > m); flag(c, F_A, (a ^ b ^ r) & 16); flag(c, F_O, (a ^ r) & (b ^ r) & h);
        break;
    case 3: cy = c->flags & F_C;        /* fall through */
    case 5: case 7:
        r = a - b - cy;
        flag(c, F_C, r < 0); flag(c, F_A, (a ^ b ^ r) & 16); flag(c, F_O, (a ^ b) & (a ^ r) & h);
        break;
    default:
        r = op == 1 ? a | b : op == 4 ? a & b : a ^ b;
        flag(c, F_C | F_O | F_A, 0);
        break;
    }
    r &= m;
    szp(c, w, r);
    return r;
}

static int incdec(I86 *c, int w, int v, int dec)
{
    int m = w ? 0xFFFF : 0xFF, h = w ? 0x8000 : 0x80, r = (dec ? v - 1 : v + 1) & m;
    flag(c, F_O, dec ? v == h : r == h);
    flag(c, F_A, (v ^ r ^ 1) & 16);
    szp(c, w, r);
    return r;
}

/* rol ror rcl rcr shl shr shl sar, by n */
static int shift(I86 *c, int op, int w, int v, int n)
{
    int bits = w ? 16 : 8, h = w ? 0x8000 : 0x80, m = w ? 0xFFFF : 0xFF, old = v, cf = c->flags & F_C;
    if (c->level) n &= 31;
    if (!n) return v;
    while (n-- > 0) {
        int out;
        old = v;
        switch (op) {
        case 0: out = v >> (bits - 1) & 1; v = (v << 1 | out) & m; cf = out; break;
        case 1: out = v & 1; v = v >> 1 | (out ? h : 0); cf = out; break;
        case 2: out = v >> (bits - 1) & 1; v = (v << 1 | cf) & m; cf = out; break;
        case 3: out = v & 1; v = v >> 1 | (cf ? h : 0); cf = out; break;
        case 4: case 6: cf = v >> (bits - 1) & 1; v = v << 1 & m; break;
        case 5: cf = v & 1; v >>= 1; break;
        default: cf = v & 1; v = v >> 1 | (v & h); break;
        }
    }
    flag(c, F_C, cf);
    flag(c, F_O, (old ^ v) & h);        /* defined for a count of 1 only */
    if (op >= 4) { szp(c, w, v); flag(c, F_A, 0); }
    return v;
}

static void i86_int(I86 *c, int n)
{
    int ip, cs;
    if (c->hook_int && c->hook_int(c, n)) return;
    ip = i86_rw(c, 0, 4 * n);                               /* the vector first, as the chip does */
    cs = i86_rw(c, 0, 4 * n + 2);
    push(c, c->flags | 0xF002);
    push(c, c->s[CS]);
    push(c, c->ip);
    flag(c, F_I | F_T, 0);
    c->ip = (uint16_t)ip;
    c->s[CS] = (uint16_t)cs;
    c->halted = 0;
    CY(51, 47);
}

static void muldiv(I86 *c, int op, int w, int v)
{
    int mem = c->mod != 3 ? 6 : 0;
    switch (op) {
    case 4:
        if (w) { uint32_t p = (uint32_t)c->r[AX] * (uint32_t)v; c->r[AX] = (uint16_t)p; c->r[DX] = (uint16_t)(p >> 16); flag(c, F_C | F_O, c->r[DX] != 0); szp(c, 1, c->r[DX]); CY(125 + mem, 36 + mem); }
        else { c->r[AX] = (uint16_t)((c->r[AX] & 255) * v); flag(c, F_C | F_O, c->r[AX] >> 8); szp(c, 0, c->r[AX] >> 8); CY(73 + mem, 27 + mem); }
        break;
    case 5:
        if (w) {
            int32_t p = (int32_t)(int16_t)c->r[AX] * (int16_t)v;
            c->r[AX] = (uint16_t)p; c->r[DX] = (uint16_t)((uint32_t)p >> 16);
            flag(c, F_C | F_O, p != (int16_t)p); szp(c, 1, c->r[DX]); CY(141 + mem, 35 + mem);
        } else {
            int p = (int8_t)c->r[AX] * (int8_t)v;
            c->r[AX] = (uint16_t)p; flag(c, F_C | F_O, p != (int8_t)p); szp(c, 0, p >> 8); CY(89 + mem, 26 + mem);
        }
        break;
    case 6:
        if (w) {
            uint32_t n = (uint32_t)c->r[DX] << 16 | c->r[AX];
            CY(153 + mem, 38 + mem);
            if (!v || n / (uint32_t)v > 0xFFFF) { i86_int(c, 0); return; }
            c->r[AX] = (uint16_t)(n / (uint32_t)v); c->r[DX] = (uint16_t)(n % (uint32_t)v);
        } else {
            int n = c->r[AX];
            CY(85 + mem, 29 + mem);
            if (!v || n / v > 0xFF) { i86_int(c, 0); return; }
            c->r[AX] = (uint16_t)((n / v & 255) | (n % v) << 8);
        }
        break;
    default:            /* a quotient of 8000h or 80h is an overflow on the 8086 */
        if (w) {
            int64_t n = (int32_t)((uint32_t)c->r[DX] << 16 | c->r[AX]), d = (int16_t)v;
            CY(174 + mem, 57 + mem);
            if (!d || n / d > 32767 || n / d < -32767) { i86_int(c, 0); return; }
            c->r[AX] = (uint16_t)(n / d); c->r[DX] = (uint16_t)(n % d);
        } else {
            int n = (int16_t)c->r[AX], d = (int8_t)v;
            CY(106 + mem, 48 + mem);
            if (!d || n / d > 127 || n / d < -127) { i86_int(c, 0); return; }
            c->r[AX] = (uint16_t)((n / d & 255) | (n % d & 255) << 8);
        }
        break;
    }
}

/* the condition of Jcc: o no b ae e ne be a s ns p np l ge le g */
static int cond(I86 *c, int k)
{
    int f = c->flags, r;
    switch (k >> 1) {
    case 0: r = f & F_O; break;
    case 1: r = f & F_C; break;
    case 2: r = f & F_Z; break;
    case 3: r = f & (F_C | F_Z); break;
    case 4: r = f & F_S; break;
    case 5: r = f & F_P; break;
    case 6: r = !(f & F_S) != !(f & F_O); break;
    default: r = (f & F_Z) || (!(f & F_S) != !(f & F_O)); break;
    }
    return (r != 0) ^ (k & 1);
}

/* movs cmps stos lods scas ins outs, rep: 0, or its opcode */
static void string_op(I86 *c, int op, int rep)
{
    int w = op & 1, d = (c->flags & F_D ? -1 : 1) * (w ? 2 : 1), seg = c->s[c->seg >= 0 ? c->seg : DS];
    int kind = op >> 1, test = kind == 0x53 || kind == 0x57;
    if (rep) CY(9, test ? 5 : kind == 0x52 ? 8 : 6);
    for (;;) {
        if (rep) { if (!c->r[CX]) break; c->r[CX]--; }
#define GET(sg, of) (w ? i86_rw(c, sg, of) : i86_rb(c, sg, of))
#define PUT(sg, of, v) do { if (w) i86_ww(c, sg, of, v); else i86_wb(c, sg, of, v); } while (0)
#define STEP(x) (c->r[x] = (uint16_t)(c->r[x] + d))
        switch (kind) {
        case 0x52: PUT(c->s[ES], c->r[DI], GET(seg, c->r[SI])); STEP(SI); STEP(DI); CY(rep ? 17 : 18, rep ? 8 : 14); break;
        case 0x53: alu(c, 7, w, GET(seg, c->r[SI]), GET(c->s[ES], c->r[DI])); STEP(SI); STEP(DI); CY(22, 22); break;
        case 0x55: PUT(c->s[ES], c->r[DI], c->r[AX]); STEP(DI); CY(rep ? 10 : 11, rep ? 9 : 10); break;
        case 0x56: setr(c, w, AX, GET(seg, c->r[SI])); STEP(SI); CY(rep ? 13 : 12, rep ? 11 : 12); break;
        case 0x57: alu(c, 7, w, getr(c, w, AX), GET(c->s[ES], c->r[DI])); STEP(DI); CY(15, 15); break;
        case 0x36: { int v = c->in ? c->in(c, c->r[DX], w + 1) : 0; PUT(c->s[ES], c->r[DI], v); STEP(DI); CY(14, rep ? 8 : 14); break; }
        default: { int v = GET(seg, c->r[SI]); if (c->out) c->out(c, c->r[DX], v, w + 1); STEP(SI); CY(14, rep ? 8 : 14); break; }
        }
#undef GET
#undef PUT
#undef STEP
        if (!rep || (test && !(c->flags & F_Z) == (rep == 0xF3))) break;
    }
}

static void jump_if(I86 *c, int yes, int t86, int n86, int t186, int n186)
{
    int d = sx(fetch(c));
    if (yes) { c->ip = (uint16_t)(c->ip + d); CY(t86, t186); } else CY(n86, n186);
}

/* one instruction */
static void i86_step(I86 *c)
{
    int op, w, rep = 0, v, t, k;
    c->seg = -1;
    c->ip0 = c->ip;
    c->inhibit = 0;
    for (;;) {
        op = fetch(c);
        if ((op & 0xE7) == 0x26) { c->seg = op >> 3 & 3; continue; }
        if (op == 0xF2 || op == 0xF3) { rep = op; continue; }
        if (op == 0xF0) continue;
        break;
    }
    w = op & 1;
    if (op < 0x40 && (op & 7) < 6) {                        /* the eight operations */
        k = op >> 3;
        switch (op & 6) {
        case 0: modrm(c); v = alu(c, k, w, getrm(c, w), getr(c, w, c->reg)); if (k != 7) setrm(c, w, v);
            CY(c->mod == 3 ? 3 : k == 7 ? 9 : 16, c->mod == 3 ? 3 : 10); return;
        case 2: modrm(c); t = getrm(c, w); v = alu(c, k, w, getr(c, w, c->reg), t); if (k != 7) setr(c, w, c->reg, v);
            CY(c->mod == 3 ? 3 : 9, c->mod == 3 ? 3 : 10); return;
        default: t = w ? fetchw(c) : fetch(c); v = alu(c, k, w, getr(c, w, AX), t); if (k != 7) setr(c, w, AX, v); CY(4, 4); return;
        }
    }
    switch (op) {
    case 0x06: case 0x0E: case 0x16: case 0x1E: push(c, c->s[op >> 3]); CY(10, 9); return;
    case 0x07: case 0x17: case 0x1F: c->s[op >> 3] = (uint16_t)pop(c); c->inhibit = 1; CY(8, 8); return;
    case 0x27: case 0x2F: {                                 /* daa das */
        int al = c->r[AX] & 255, old = al, cf = c->flags & F_C, sub = op == 0x2F, nc = 0, top = c->flags & F_A ? 0x9F : 0x99;
        if ((al & 15) > 9 || (c->flags & F_A)) { al = sub ? al - 6 : al + 6; nc = cf || al < 0 || al > 255; flag(c, F_A, 1); } else flag(c, F_A, 0);
        if (old > top || cf) { al = sub ? al - 0x60 : al + 0x60; nc = 1; }
        flag(c, F_C, nc);
        setr(c, 0, AX, al); szp(c, 0, al); CY(4, 4); return; }
    case 0x37: case 0x3F:                                   /* aaa aas */
        if ((c->r[AX] & 15) > 9 || (c->flags & F_A)) {
            int s = op == 0x3F ? -1 : 1, al = (c->r[AX] & 255) + 6 * s, ah = (c->r[AX] >> 8) + s;
            c->r[AX] = (uint16_t)((ah & 255) << 8 | (al & 15)); flag(c, F_A | F_C, 1);
        } else { c->r[AX] &= 0xFF0F; flag(c, F_A | F_C, 0); }
        CY(8, 8); return;
    case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47:
        c->r[op & 7] = (uint16_t)incdec(c, 1, c->r[op & 7], 0); CY(2, 3); return;
    case 0x48: case 0x49: case 0x4A: case 0x4B: case 0x4C: case 0x4D: case 0x4E: case 0x4F:
        c->r[op & 7] = (uint16_t)incdec(c, 1, c->r[op & 7], 1); CY(2, 3); return;
    case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57:
        push(c, op == 0x54 ? c->r[SP] - 2 : c->r[op & 7]); CY(11, 10); return;
    case 0x58: case 0x59: case 0x5A: case 0x5B: case 0x5C: case 0x5D: case 0x5E: case 0x5F:
        v = pop(c); c->r[op & 7] = (uint16_t)v; CY(8, 10); return;
    case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77:
    case 0x78: case 0x79: case 0x7A: case 0x7B: case 0x7C: case 0x7D: case 0x7E: case 0x7F:
        jump_if(c, cond(c, op & 15), 16, 4, 13, 4); return;
    case 0x80: case 0x81: case 0x82: case 0x83:
        modrm(c); t = getrm(c, w); v = op == 0x81 ? fetchw(c) : op == 0x83 ? sx(fetch(c)) : fetch(c);
        k = c->reg; v = alu(c, k, w, t, v); if (k != 7) setrm(c, w, v);
        CY(c->mod == 3 ? 4 : k == 7 ? 10 : 17, c->mod == 3 ? 4 : k == 7 ? 10 : 16); return;
    case 0x84: case 0x85: modrm(c); alu(c, 4, w, getrm(c, w), getr(c, w, c->reg)); CY(c->mod == 3 ? 3 : 9, c->mod == 3 ? 3 : 10); return;
    case 0x86: case 0x87: modrm(c); v = getrm(c, w); setrm(c, w, getr(c, w, c->reg)); setr(c, w, c->reg, v); CY(c->mod == 3 ? 4 : 17, c->mod == 3 ? 4 : 17); return;
    case 0x88: case 0x89: modrm(c); setrm(c, w, getr(c, w, c->reg)); CY(c->mod == 3 ? 2 : 9, c->mod == 3 ? 2 : 12); return;
    case 0x8A: case 0x8B: modrm(c); setr(c, w, c->reg, getrm(c, w)); CY(c->mod == 3 ? 2 : 8, c->mod == 3 ? 2 : 9); return;
    case 0x8C: modrm(c); if (c->reg > 3) break; setrm(c, 1, c->s[c->reg]); CY(c->mod == 3 ? 2 : 9, c->mod == 3 ? 2 : 11); return;
    case 0x8D: modrm(c); if (c->mod == 3) break; c->r[c->reg] = c->ea; CY(2, 6); return;
    case 0x8E: modrm(c); if (c->reg > 3 || c->reg == CS) break; c->s[c->reg] = (uint16_t)getrm(c, 1); c->inhibit = 1; CY(c->mod == 3 ? 2 : 8, c->mod == 3 ? 2 : 9); return;
    case 0x8F: modrm(c); if (c->reg) break; setrm(c, 1, pop(c)); CY(17, 20); return;
    case 0x90: case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97:
        v = c->r[AX]; c->r[AX] = c->r[op & 7]; c->r[op & 7] = (uint16_t)v; CY(3, 3); return;
    case 0x98: c->r[AX] = (uint16_t)sx(c->r[AX] & 255); CY(2, 2); return;
    case 0x99: c->r[DX] = c->r[AX] & 0x8000 ? 0xFFFF : 0; CY(5, 4); return;
    case 0x9A: t = fetchw(c); k = fetchw(c); push(c, c->s[CS]); push(c, c->ip); c->ip = (uint16_t)t; c->s[CS] = (uint16_t)k; CY(28, 23); return;
    case 0x9B: CY(4, 6); return;
    case 0x9C: push(c, c->flags | 0xF002); CY(10, 9); return;
    case 0x9D: c->flags = (uint16_t)((pop(c) & 0xFD5) | 0xF002); CY(8, 8); return;
    case 0x9E: c->flags = (uint16_t)((c->flags & 0xFF00) | (c->r[AX] >> 8 & 0xD5) | 2); CY(4, 3); return;
    case 0x9F: setr(c, 0, 4, c->flags | 2); CY(4, 2); return;
    case 0xA0: case 0xA1: t = fetchw(c); k = c->s[c->seg >= 0 ? c->seg : DS]; if (w) c->r[AX] = (uint16_t)i86_rw(c, k, t); else setr(c, 0, AX, i86_rb(c, k, t)); CY(10, 8); return;
    case 0xA2: case 0xA3: t = fetchw(c); k = c->s[c->seg >= 0 ? c->seg : DS]; if (w) i86_ww(c, k, t, c->r[AX]); else i86_wb(c, k, t, c->r[AX]); CY(10, 9); return;
    case 0xA4: case 0xA5: case 0xA6: case 0xA7: case 0xAA: case 0xAB: case 0xAC: case 0xAD: case 0xAE: case 0xAF: string_op(c, op, rep); return;
    case 0xA8: case 0xA9: t = w ? fetchw(c) : fetch(c); alu(c, 4, w, getr(c, w, AX), t); CY(4, 4); return;
    case 0xB0: case 0xB1: case 0xB2: case 0xB3: case 0xB4: case 0xB5: case 0xB6: case 0xB7: setr(c, 0, op & 7, fetch(c)); CY(4, 3); return;
    case 0xB8: case 0xB9: case 0xBA: case 0xBB: case 0xBC: case 0xBD: case 0xBE: case 0xBF: c->r[op & 7] = (uint16_t)fetchw(c); CY(4, 4); return;
    case 0xC2: t = fetchw(c); c->ip = (uint16_t)pop(c); c->r[SP] = (uint16_t)(c->r[SP] + t); CY(20, 18); return;
    case 0xC3: c->ip = (uint16_t)pop(c); CY(16, 16); return;
    case 0xC4: case 0xC5: modrm(c); if (c->mod == 3) break; v = i86_rw(c, c->ea_seg, c->ea); c->s[op == 0xC4 ? ES : DS] = (uint16_t)i86_rw(c, c->ea_seg, c->ea + 2); c->r[c->reg] = (uint16_t)v; CY(16, 18); return;
    case 0xC6: case 0xC7: modrm(c); if (c->reg) break; v = w ? fetchw(c) : fetch(c); setrm(c, w, v); CY(c->mod == 3 ? 4 : 10, c->mod == 3 ? 4 : 12); return;
    case 0xCA: t = fetchw(c); c->ip = (uint16_t)pop(c); c->s[CS] = (uint16_t)pop(c); c->r[SP] = (uint16_t)(c->r[SP] + t); CY(25, 25); return;
    case 0xCB: c->ip = (uint16_t)pop(c); c->s[CS] = (uint16_t)pop(c); CY(26, 22); return;
    case 0xCC: i86_int(c, 3); return;
    case 0xCD: i86_int(c, fetch(c)); return;
    case 0xCE: if (c->flags & F_O) i86_int(c, 4); else CY(4, 4); return;
    case 0xCF: c->ip = (uint16_t)pop(c); c->s[CS] = (uint16_t)pop(c); c->flags = (uint16_t)((pop(c) & 0xFD5) | 0xF002); CY(32, 28); return;
    case 0xD0: case 0xD1: modrm(c); if (c->reg == 6) break; setrm(c, w, shift(c, c->reg, w, getrm(c, w), 1)); CY(c->mod == 3 ? 2 : 15, c->mod == 3 ? 2 : 15); return;
    case 0xD2: case 0xD3: modrm(c); if (c->reg == 6) break; k = c->r[CX] & 255; setrm(c, w, shift(c, c->reg, w, getrm(c, w), k));
        CY((c->mod == 3 ? 8 : 20) + 4 * k, (c->mod == 3 ? 5 : 17) + (k & 31)); return;
    case 0xD4: t = fetch(c); CY(83, 19); if (!t) { i86_int(c, 0); return; } v = c->r[AX] & 255; c->r[AX] = (uint16_t)((v / t) << 8 | v % t); szp(c, 0, v % t); return;
    case 0xD5: t = fetch(c); v = ((c->r[AX] & 255) + (c->r[AX] >> 8) * t) & 255; c->r[AX] = (uint16_t)v; szp(c, 0, v); CY(60, 15); return;
    case 0xD7: setr(c, 0, AX, i86_rb(c, c->s[c->seg >= 0 ? c->seg : DS], c->r[BX] + (c->r[AX] & 255))); CY(11, 11); return;
    case 0xE0: c->r[CX]--; jump_if(c, c->r[CX] && !(c->flags & F_Z), 19, 5, 16, 6); return;
    case 0xE1: c->r[CX]--; jump_if(c, c->r[CX] && (c->flags & F_Z), 18, 6, 16, 6); return;
    case 0xE2: c->r[CX]--; jump_if(c, c->r[CX] != 0, 17, 5, 16, 6); return;
    case 0xE3: jump_if(c, !c->r[CX], 18, 6, 15, 5); return;
    case 0xE4: case 0xE5: case 0xEC: case 0xED: t = op & 8 ? c->r[DX] : fetch(c); v = c->in ? c->in(c, t, w + 1) : 0; setr(c, w, AX, v); CY(op & 8 ? 8 : 10, op & 8 ? 8 : 10); return;
    case 0xE6: case 0xE7: case 0xEE: case 0xEF: t = op & 8 ? c->r[DX] : fetch(c); if (c->out) c->out(c, t, getr(c, w, AX), w + 1); CY(op & 8 ? 8 : 10, op & 8 ? 7 : 9); return;
    case 0xE8: t = fetchw(c); push(c, c->ip); c->ip = (uint16_t)(c->ip + t); CY(19, 15); return;
    case 0xE9: t = fetchw(c); c->ip = (uint16_t)(c->ip + t); CY(15, 14); return;
    case 0xEA: t = fetchw(c); k = fetchw(c); c->ip = (uint16_t)t; c->s[CS] = (uint16_t)k; CY(15, 14); return;
    case 0xEB: t = sx(fetch(c)); c->ip = (uint16_t)(c->ip + t); CY(15, 14); return;
    case 0xF4: c->halted = 1; CY(2, 2); return;
    case 0xF5: c->flags ^= F_C; CY(2, 2); return;
    case 0xF6: case 0xF7:
        modrm(c);
        v = getrm(c, w);
        switch (c->reg) {
        case 0: t = w ? fetchw(c) : fetch(c); alu(c, 4, w, v, t); CY(c->mod == 3 ? 5 : 11, c->mod == 3 ? 4 : 10); return;
        case 2: setrm(c, w, ~v); CY(c->mod == 3 ? 3 : 16, c->mod == 3 ? 3 : 10); return;
        case 3: setrm(c, w, alu(c, 5, w, 0, v)); CY(c->mod == 3 ? 3 : 16, c->mod == 3 ? 3 : 10); return;
        case 1: break;
        default: muldiv(c, c->reg, w, v); return;
        }
        break;
    case 0xF8: case 0xF9: flag(c, F_C, w); CY(2, 2); return;
    case 0xFA: case 0xFB: flag(c, F_I, w); c->inhibit = w; CY(2, 2); return;
    case 0xFC: case 0xFD: flag(c, F_D, w); CY(2, 2); return;
    case 0xFE: modrm(c); if (c->reg > 1) break; setrm(c, 0, incdec(c, 0, getrm(c, 0), c->reg)); CY(c->mod == 3 ? 3 : 15, c->mod == 3 ? 3 : 15); return;
    case 0xFF:
        modrm(c);
        if (c->mod == 3 && (c->reg == 3 || c->reg == 5)) break;
        switch (c->reg) {
        case 0: case 1: setrm(c, 1, incdec(c, 1, getrm(c, 1), c->reg)); CY(c->mod == 3 ? 2 : 15, c->mod == 3 ? 3 : 15); return;
        case 2: v = getrm(c, 1); push(c, c->ip); c->ip = (uint16_t)v; CY(c->mod == 3 ? 16 : 21, c->mod == 3 ? 13 : 19); return;
        case 3: v = getrm(c, 1); t = i86_rw(c, c->ea_seg, c->ea + 2); push(c, c->s[CS]); push(c, c->ip); c->ip = (uint16_t)v; c->s[CS] = (uint16_t)t; CY(37, 38); return;
        case 4: c->ip = (uint16_t)getrm(c, 1); CY(c->mod == 3 ? 11 : 18, c->mod == 3 ? 11 : 17); return;
        case 5: v = getrm(c, 1); c->s[CS] = (uint16_t)i86_rw(c, c->ea_seg, c->ea + 2); c->ip = (uint16_t)v; CY(24, 26); return;
        case 6: v = c->mod == 3 && c->rm == SP ? c->r[SP] - 2 : getrm(c, 1); push(c, v); CY(c->mod == 3 ? 11 : 16, c->mod == 3 ? 10 : 16); return;
        default: break;
        }
        break;
    default: break;
    }
    if (c->level) switch (op) {                             /* the 80186's own */
    case 0x60: t = c->r[SP]; for (k = 0; k < 8; k++) push(c, k == SP ? t : c->r[k]); CY(0, 36); return;
    case 0x61: for (k = 7; k >= 0; k--) { v = pop(c); if (k != SP) c->r[k] = (uint16_t)v; } CY(0, 51); return;
    case 0x62: modrm(c); if (c->mod == 3) break; v = (int16_t)c->r[c->reg]; CY(0, 34);
        if (v < (int16_t)i86_rw(c, c->ea_seg, c->ea) || v > (int16_t)i86_rw(c, c->ea_seg, c->ea + 2)) { c->ip = c->ip0; i86_int(c, 5); } return;
    case 0x68: push(c, fetchw(c)); CY(0, 10); return;
    case 0x6A: push(c, sx(fetch(c))); CY(0, 10); return;
    case 0x69: case 0x6B: { int32_t p; modrm(c); v = (int16_t)getrm(c, 1); t = (int16_t)(op == 0x69 ? fetchw(c) : sx(fetch(c)));
        p = (int32_t)v * t; c->r[c->reg] = (uint16_t)p; flag(c, F_C | F_O, p != (int16_t)p); CY(0, op == 0x69 ? 30 : 23); return; }
    case 0x6C: case 0x6D: case 0x6E: case 0x6F: string_op(c, op, rep); return;
    case 0xC0: case 0xC1: modrm(c); if (c->reg == 6) break; t = getrm(c, w); k = fetch(c); setrm(c, w, shift(c, c->reg, w, t, k)); CY(0, (c->mod == 3 ? 5 : 17) + (k & 31)); return;
    case 0xC8: {
        int n = fetchw(c), l = fetch(c) & 31, fp;
        push(c, c->r[BP]); fp = c->r[SP];
        if (l) { while (--l) { c->r[BP] = (uint16_t)(c->r[BP] - 2); push(c, i86_rw(c, c->s[SS], c->r[BP])); } push(c, fp); }
        c->r[BP] = (uint16_t)fp; c->r[SP] = (uint16_t)(c->r[SP] - n); CY(0, 15); return; }
    case 0xC9: c->r[SP] = c->r[BP]; c->r[BP] = (uint16_t)pop(c); CY(0, 8); return;
    default: break;
    }
    c->ip = c->ip0;
    c->stop = "unknown opcode";
}

#endif
