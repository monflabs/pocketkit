/* z80sim.c - a plain Z80 machine, to run and time pkforth's code without any real
 * hardware: 64 KB of RAM and a console on I/O port 1. C99, standard library only.
 *
 *   z80sim [options] prog.bin
 *     --org ADDR       load and start address (default 0100h; 0x.., ..h or decimal)
 *     --max N          stop after N T-states (default 4000000000)
 *     --dump ADDR LEN  after the run, print LEN bytes of memory from ADDR (repeatable)
 *     --in TEXT        console input: IN A,(1) returns its bytes, then 0
 *     --keys TEXT      the same for a program compiled with --playground, which can wait for a
 *                      key: IN A,(2) returns 1 if a byte is left, else 0; IN A,(3) the same, and
 *                      ends the run if there is none
 *
 * Memory starts as zeros, with a HALT (76h) at 0000h. The program is called like a
 * subroutine: its return address 0000h is on a small stack below 0100h, so the program's
 * final RET reaches the HALT and stops the machine. OUT (1),A writes A to stdout; other
 * ports read FFh and ignore writes. There are no interrupts.
 *
 * At the end, on stderr:
 *   z80sim: returned states=N        (or "halt at", "timeout at" or "waiting for input at XXXXh")
 * N counts the program's T-states up to its final return: the RET (or other jump) to the
 * HALT at 0000h is not counted, as in a CALL's view of the time spent in a subroutine.
 *   dump XXXX HEXBYTES               one line per --dump
 * The exit status is 0 when the program returned, 1 otherwise, 2 for a usage error.
 *
 * All documented instructions are implemented with their flags and T-states, and the
 * undocumented ones that compilers meet (IXH/IXL/IYH/IYL, SLL, DD CB copies to a register,
 * the X and Y flag bits). The core was checked instruction by instruction, on random
 * registers and memory, against the Z80 core of another emulator (maruhiro's g800).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "simapi.h"      /* the console, and the functions the playground calls */

/* ================================================================ the CPU */



enum { FC = 1, FN = 2, FP = 4, FX = 8, FH = 16, FY = 32, FZ = 64, FS = 128 };

typedef struct {
    uint8_t a, f;
    uint16_t bc, de, hl, ix, iy, sp, pc;
    uint16_t af2, bc2, de2, hl2;
    uint8_t i, r, iff1, iff2, im, halted;
    uint16_t halt_at;
    uint64_t t;
    uint8_t m[65536];
} Z80;

static uint8_t port_in(Z80 *z, uint16_t port);
static void port_out(Z80 *z, uint16_t port, uint8_t v);

static uint8_t sz53[256];   /* S, Z, Y, X of a result */
static uint8_t sz53p[256];  /* the same and P (even parity) */

static void tables(void)
{
    int i, b, p;
    for (i = 0; i < 256; i++) {
        sz53[i] = (uint8_t)(i & (FS | FY | FX));
        if (!i) sz53[i] |= FZ;
        for (p = 0, b = 0; b < 8; b++) p ^= (i >> b) & 1;
        sz53p[i] = (uint8_t)(sz53[i] | (p ? 0 : FP));
    }
}

/* ---------------------------------------------------------------- memory and I/O */

#define RD(a) (z->m[(uint16_t)(a)])
#define WR(a, v) (z->m[(uint16_t)(a)] = (uint8_t)(v))

static uint8_t fetch(Z80 *z) { return z->m[z->pc++]; }
static uint16_t rd16(Z80 *z, uint16_t a) { return (uint16_t)(RD(a) | RD(a + 1) << 8); }
static void wr16(Z80 *z, uint16_t a, uint16_t v) { WR(a, v & 255); WR(a + 1, v >> 8); }
static uint16_t fetch16(Z80 *z) { uint16_t v = rd16(z, z->pc); z->pc += 2; return v; }
static void push(Z80 *z, uint16_t v) { z->sp -= 2; wr16(z, z->sp, v); }
static uint16_t pop(Z80 *z) { uint16_t v = rd16(z, z->sp); z->sp += 2; return v; }

/* ---------------------------------------------------------------- registers */

/* 8-bit register r (0 B, 1 C, 2 D, 3 E, 4 H, 5 L, 7 A); H and L stand for the high and
 * low byte of *xy (HL, or IX/IY after a DD/FD prefix) */
static uint8_t getr(Z80 *z, int r, const uint16_t *xy)
{
    switch (r) {
    case 0: return (uint8_t)(z->bc >> 8);
    case 1: return (uint8_t)z->bc;
    case 2: return (uint8_t)(z->de >> 8);
    case 3: return (uint8_t)z->de;
    case 4: return (uint8_t)(*xy >> 8);
    case 5: return (uint8_t)*xy;
    default: return z->a;
    }
}

static void setr(Z80 *z, int r, uint16_t *xy, uint8_t v)
{
    switch (r) {
    case 0: z->bc = (uint16_t)((z->bc & 0x00FF) | v << 8); break;
    case 1: z->bc = (uint16_t)((z->bc & 0xFF00) | v); break;
    case 2: z->de = (uint16_t)((z->de & 0x00FF) | v << 8); break;
    case 3: z->de = (uint16_t)((z->de & 0xFF00) | v); break;
    case 4: *xy = (uint16_t)((*xy & 0x00FF) | v << 8); break;
    case 5: *xy = (uint16_t)((*xy & 0xFF00) | v); break;
    default: z->a = v; break;
    }
}

/* register pair p (0 BC, 1 DE, 2 HL/IX/IY, 3 SP) */
static uint16_t *rp(Z80 *z, int p, uint16_t *xy)
{
    return p == 0 ? &z->bc : p == 1 ? &z->de : p == 2 ? xy : &z->sp;
}

static int cond(Z80 *z, int c)
{
    switch (c) {
    case 0: return !(z->f & FZ);
    case 1: return (z->f & FZ) != 0;
    case 2: return !(z->f & FC);
    case 3: return (z->f & FC) != 0;
    case 4: return !(z->f & FP);
    case 5: return (z->f & FP) != 0;
    case 6: return !(z->f & FS);
    default: return (z->f & FS) != 0;
    }
}

/* ---------------------------------------------------------------- arithmetic */

/* ADD ADC SUB SBC AND XOR OR CP (op 0-7) of A and v */
static void alu(Z80 *z, int op, uint8_t v)
{
    unsigned a = z->a, c = z->f & FC, r;
    switch (op) {
    case 0: case 1:
        r = a + v + (op == 1 ? c : 0);
        z->f = (uint8_t)(sz53[r & 255] | ((a ^ v ^ r) & FH) | ((~(a ^ v) & (a ^ r) & 0x80) ? FP : 0) | ((r >> 8) & 1));
        z->a = (uint8_t)r;
        break;
    case 2: case 3: case 7:
        r = a - v - (op == 3 ? c : 0);
        z->f = (uint8_t)((op == 7 ? (sz53[r & 255] & (FS | FZ)) | (v & (FX | FY)) : sz53[r & 255])
                         | ((a ^ v ^ r) & FH) | (((a ^ v) & (a ^ r) & 0x80) ? FP : 0) | FN | ((r >> 8) & 1));
        if (op != 7) z->a = (uint8_t)r;
        break;
    case 4: z->a = (uint8_t)(a & v); z->f = (uint8_t)(sz53p[z->a] | FH); break;
    case 5: z->a = (uint8_t)(a ^ v); z->f = sz53p[z->a]; break;
    default: z->a = (uint8_t)(a | v); z->f = sz53p[z->a]; break;
    }
}

static uint8_t inc8(Z80 *z, uint8_t v)
{
    uint8_t r = (uint8_t)(v + 1);
    z->f = (uint8_t)((z->f & FC) | sz53[r] | ((r & 15) == 0 ? FH : 0) | (r == 0x80 ? FP : 0));
    return r;
}

static uint8_t dec8(Z80 *z, uint8_t v)
{
    uint8_t r = (uint8_t)(v - 1);
    z->f = (uint8_t)((z->f & FC) | sz53[r] | FN | ((v & 15) == 0 ? FH : 0) | (v == 0x80 ? FP : 0));
    return r;
}

static uint16_t add16(Z80 *z, uint16_t a, uint16_t b)
{
    uint32_t r = (uint32_t)a + b;
    z->f = (uint8_t)((z->f & (FS | FZ | FP)) | ((r >> 8) & (FX | FY)) | (((a ^ b ^ r) >> 8) & FH) | (r >> 16));
    return (uint16_t)r;
}

static uint16_t adc16(Z80 *z, uint16_t a, uint16_t b)
{
    uint32_t r = (uint32_t)a + b + (z->f & FC);
    z->f = (uint8_t)(((r >> 8) & (FS | FX | FY)) | ((r & 0xFFFF) ? 0 : FZ) | (((a ^ b ^ r) >> 8) & FH)
                     | ((~(a ^ b) & (a ^ r) & 0x8000) ? FP : 0) | ((r >> 16) & 1));
    return (uint16_t)r;
}

static uint16_t sbc16(Z80 *z, uint16_t a, uint16_t b)
{
    uint32_t r = (uint32_t)a - b - (z->f & FC);
    z->f = (uint8_t)(((r >> 8) & (FS | FX | FY)) | ((r & 0xFFFF) ? 0 : FZ) | (((a ^ b ^ r) >> 8) & FH)
                     | (((a ^ b) & (a ^ r) & 0x8000) ? FP : 0) | FN | ((r >> 16) & 1));
    return (uint16_t)r;
}

/* RLC RRC RL RR SLA SRA SLL SRL (y 0-7) */
static uint8_t rot(Z80 *z, int y, uint8_t v)
{
    unsigned c, r;
    switch (y) {
    case 0: c = v >> 7; r = (unsigned)(v << 1) | c; break;
    case 1: c = v & 1; r = (unsigned)(v >> 1) | c << 7; break;
    case 2: c = v >> 7; r = (unsigned)(v << 1) | (z->f & FC); break;
    case 3: c = v & 1; r = (unsigned)(v >> 1) | (unsigned)(z->f & FC) << 7; break;
    case 4: c = v >> 7; r = (unsigned)v << 1; break;
    case 5: c = v & 1; r = (unsigned)(v >> 1) | (v & 0x80); break;
    case 6: c = v >> 7; r = (unsigned)(v << 1) | 1; break;
    default: c = v & 1; r = (unsigned)v >> 1; break;
    }
    z->f = (uint8_t)(sz53p[r & 255] | c);
    return (uint8_t)r;
}

static void bit(Z80 *z, int n, uint8_t v)
{
    uint8_t r = (uint8_t)(v & (1 << n));
    z->f = (uint8_t)((z->f & FC) | FH | (r ? (r & FS) : (FZ | FP)) | (v & (FX | FY)));
}

static void daa(Z80 *z)
{
    uint8_t a = z->a, cor = 0;
    int c = z->f & FC, h;
    if ((z->f & FH) || (a & 15) > 9) cor |= 0x06;
    if (c || a > 0x99) { cor |= 0x60; c = 1; }
    if (z->f & FN) { h = (z->f & FH) && (a & 15) < 6; z->a = (uint8_t)(a - cor); }
    else { h = (a & 15) > 9; z->a = (uint8_t)(a + cor); }
    z->f = (uint8_t)(sz53p[z->a] | (z->f & FN) | (h ? FH : 0) | (c ? FC : 0));
}

/* ---------------------------------------------------------------- CB, DD CB, ED */

static void op_cb(Z80 *z)
{
    uint8_t op = fetch(z), v;
    int x = op >> 6, y = (op >> 3) & 7, r = op & 7;
    z->r++;
    v = r == 6 ? RD(z->hl) : getr(z, r, &z->hl);
    switch (x) {
    case 0: v = rot(z, y, v); break;
    case 1: bit(z, y, v); break;
    case 2: v = (uint8_t)(v & ~(1 << y)); break;
    default: v = (uint8_t)(v | 1 << y); break;
    }
    if (x != 1) {
        if (r == 6) WR(z->hl, v); else setr(z, r, &z->hl, v);
    }
    z->t += r == 6 ? (x == 1 ? 12 : 15) : 8;
}

/* DD CB d op / FD CB d op; the 4 T-states of the DD/FD prefix are already counted */
static void op_xycb(Z80 *z, uint16_t *xy)
{
    uint16_t a = (uint16_t)(*xy + (int8_t)fetch(z));
    uint8_t op = fetch(z), v = RD(a);
    int x = op >> 6, y = (op >> 3) & 7, r = op & 7;
    switch (x) {
    case 0: v = rot(z, y, v); break;
    case 1: bit(z, y, v); z->f = (uint8_t)((z->f & ~(FX | FY)) | ((a >> 8) & (FX | FY))); break;
    case 2: v = (uint8_t)(v & ~(1 << y)); break;
    default: v = (uint8_t)(v | 1 << y); break;
    }
    if (x != 1) {
        WR(a, v);
        if (r != 6) setr(z, r, &z->hl, v);     /* undocumented: also into a register */
    }
    z->t += x == 1 ? 16 : 19;
}

static void op_ed(Z80 *z)
{
    uint8_t op = fetch(z), v;
    int x = op >> 6, y = (op >> 3) & 7, r = op & 7, p = y >> 1, q = y & 1;
    z->r++;
    if (x == 1) {
        switch (r) {
        case 0:
            v = port_in(z, z->bc);
            if (y != 6) setr(z, y, &z->hl, v);
            z->f = (uint8_t)((z->f & FC) | sz53p[v]);
            z->t += 12;
            break;
        case 1: port_out(z, z->bc, y == 6 ? 0 : getr(z, y, &z->hl)); z->t += 12; break;
        case 2: z->hl = q ? adc16(z, z->hl, *rp(z, p, &z->hl)) : sbc16(z, z->hl, *rp(z, p, &z->hl)); z->t += 15; break;
        case 3: {
            uint16_t nn = fetch16(z);
            if (q) *rp(z, p, &z->hl) = rd16(z, nn); else wr16(z, nn, *rp(z, p, &z->hl));
            z->t += 20;
            break;
        }
        case 4: v = z->a; z->a = 0; alu(z, 2, v); z->t += 8; break;                  /* NEG */
        case 5: z->pc = pop(z); z->iff1 = z->iff2; z->t += 14; break;                /* RETN, RETI */
        case 6: z->im = (uint8_t)(y & 3) == 0 ? 0 : (y & 1) ? 2 : 1; z->t += 8; break;
        default:
            switch (y) {
            case 0: z->i = z->a; z->t += 9; break;
            case 1: z->r = z->a; z->t += 9; break;
            case 2: case 3:
                z->a = y == 2 ? z->i : z->r;
                z->f = (uint8_t)((z->f & FC) | sz53[z->a] | (z->iff2 ? FP : 0));
                z->t += 9;
                break;
            case 4: v = RD(z->hl);                                                   /* RRD */
                WR(z->hl, (z->a << 4) | (v >> 4));
                z->a = (uint8_t)((z->a & 0xF0) | (v & 15));
                z->f = (uint8_t)((z->f & FC) | sz53p[z->a]);
                z->t += 18;
                break;
            case 5: v = RD(z->hl);                                                   /* RLD */
                WR(z->hl, (v << 4) | (z->a & 15));
                z->a = (uint8_t)((z->a & 0xF0) | (v >> 4));
                z->f = (uint8_t)((z->f & FC) | sz53p[z->a]);
                z->t += 18;
                break;
            default: z->t += 8; break;
            }
        }
    } else if (x == 2 && y >= 4 && r <= 3) {                    /* block instructions */
        int d = (y & 1) ? -1 : 1, rep = y >= 6, again = 0;
        switch (r) {
        case 0: {                                               /* LDI LDD LDIR LDDR */
            unsigned n;
            v = RD(z->hl);
            WR(z->de, v);
            z->hl = (uint16_t)(z->hl + d); z->de = (uint16_t)(z->de + d); z->bc--;
            n = (unsigned)v + z->a;
            z->f = (uint8_t)((z->f & (FS | FZ | FC)) | (z->bc ? FP : 0) | (n & FX) | ((n << 4) & FY));
            again = rep && z->bc;
            break;
        }
        case 1: {                                               /* CPI CPD CPIR CPDR */
            unsigned rr, h, n;
            v = RD(z->hl);
            rr = (unsigned)z->a - v;
            h = (z->a ^ v ^ rr) & FH;
            z->hl = (uint16_t)(z->hl + d); z->bc--;
            n = rr - (h ? 1 : 0);
            z->f = (uint8_t)((z->f & FC) | FN | h | (z->bc ? FP : 0) | (sz53[rr & 255] & (FS | FZ)) | (n & FX) | ((n << 4) & FY));
            again = rep && z->bc && (rr & 255);
            break;
        }
        case 2:                                                 /* INI IND INIR INDR */
            v = port_in(z, z->bc);
            WR(z->hl, v);
            z->hl = (uint16_t)(z->hl + d);
            z->bc = (uint16_t)(z->bc - 0x100);
            z->f = (uint8_t)(sz53[z->bc >> 8] | FN);
            again = rep && (z->bc >> 8);
            break;
        default:                                                /* OUTI OUTD OTIR OTDR */
            v = RD(z->hl);
            z->bc = (uint16_t)(z->bc - 0x100);
            port_out(z, z->bc, v);
            z->hl = (uint16_t)(z->hl + d);
            z->f = (uint8_t)(sz53[z->bc >> 8] | FN);
            again = rep && (z->bc >> 8);
            break;
        }
        if (again) { z->pc -= 2; z->t += 21; } else z->t += 16;
    } else {
        z->t += 8;                                              /* undefined: a NOP */
    }
}

/* ---------------------------------------------------------------- one instruction */

static void step(Z80 *z)
{
    uint8_t op = fetch(z), v;
    uint16_t *xy = &z->hl, a;
    int idx = 0, x, y, r, p, q;
    z->r++;
    while (op == 0xDD || op == 0xFD) {
        xy = op == 0xDD ? &z->ix : &z->iy;
        idx = 1;
        z->t += 4;
        op = fetch(z);
        z->r++;
    }
    if (op == 0xCB) { if (idx) op_xycb(z, xy); else op_cb(z); return; }
    if (op == 0xED) { op_ed(z); return; }
#define HLADDR() (idx ? (uint16_t)(*xy + (int8_t)fetch(z)) : z->hl)
    x = op >> 6; y = (op >> 3) & 7; r = op & 7; p = y >> 1; q = y & 1;
    switch (x) {
    case 0:
        switch (r) {
        case 0:
            switch (y) {
            case 0: z->t += 4; break;                                               /* NOP */
            case 1: {                                                               /* EX AF,AF' */
                uint16_t t = (uint16_t)(z->a << 8 | z->f);
                z->a = (uint8_t)(z->af2 >> 8); z->f = (uint8_t)z->af2; z->af2 = t;
                z->t += 4;
                break;
            }
            case 2: {                                                               /* DJNZ */
                int8_t d = (int8_t)fetch(z);
                z->bc = (uint16_t)(z->bc - 0x100);
                if (z->bc >> 8) { z->pc = (uint16_t)(z->pc + d); z->t += 13; } else z->t += 8;
                break;
            }
            case 3: { int8_t d = (int8_t)fetch(z); z->pc = (uint16_t)(z->pc + d); z->t += 12; break; }
            default: {
                int8_t d = (int8_t)fetch(z);
                if (cond(z, y - 4)) { z->pc = (uint16_t)(z->pc + d); z->t += 12; } else z->t += 7;
                break;
            }
            }
            break;
        case 1:
            if (!q) { *rp(z, p, xy) = fetch16(z); z->t += 10; }
            else { *xy = add16(z, *xy, *rp(z, p, xy)); z->t += 11; }
            break;
        case 2:
            switch (y) {
            case 0: WR(z->bc, z->a); z->t += 7; break;
            case 1: z->a = RD(z->bc); z->t += 7; break;
            case 2: WR(z->de, z->a); z->t += 7; break;
            case 3: z->a = RD(z->de); z->t += 7; break;
            case 4: wr16(z, fetch16(z), *xy); z->t += 16; break;
            case 5: *xy = rd16(z, fetch16(z)); z->t += 16; break;
            case 6: WR(fetch16(z), z->a); z->t += 13; break;
            default: z->a = RD(fetch16(z)); z->t += 13; break;
            }
            break;
        case 3:
            if (q) (*rp(z, p, xy))--; else (*rp(z, p, xy))++;
            z->t += 6;
            break;
        case 4: case 5:
            if (y == 6) {
                a = HLADDR();
                WR(a, r == 4 ? inc8(z, RD(a)) : dec8(z, RD(a)));
                z->t += idx ? 19 : 11;
            } else {
                v = getr(z, y, xy);
                setr(z, y, xy, r == 4 ? inc8(z, v) : dec8(z, v));
                z->t += 4;
            }
            break;
        case 6:
            if (y == 6) { a = HLADDR(); WR(a, fetch(z)); z->t += idx ? 15 : 10; }
            else { setr(z, y, xy, fetch(z)); z->t += 7; }
            break;
        default: {
            uint8_t c;
            switch (y) {
            case 0: z->a = (uint8_t)(z->a << 1 | z->a >> 7); c = z->a & 1; break;                  /* RLCA */
            case 1: c = z->a & 1; z->a = (uint8_t)(z->a >> 1 | c << 7); break;                     /* RRCA */
            case 2: c = z->a >> 7; z->a = (uint8_t)(z->a << 1 | (z->f & FC)); break;               /* RLA */
            case 3: c = z->a & 1; z->a = (uint8_t)(z->a >> 1 | (z->f & FC) << 7); break;           /* RRA */
            case 4: daa(z); z->t += 4; return;
            case 5: z->a = (uint8_t)~z->a;                                                          /* CPL */
                z->f = (uint8_t)((z->f & (FS | FZ | FP | FC)) | FH | FN | (z->a & (FX | FY)));
                z->t += 4;
                return;
            case 6: z->f = (uint8_t)((z->f & (FS | FZ | FP)) | FC | (z->a & (FX | FY))); z->t += 4; return;   /* SCF */
            default: z->f = (uint8_t)((z->f & (FS | FZ | FP)) | ((z->f & FC) ? FH : FC) | (z->a & (FX | FY))); /* CCF */
                z->t += 4;
                return;
            }
            z->f = (uint8_t)((z->f & (FS | FZ | FP)) | (z->a & (FX | FY)) | c);
            z->t += 4;
            break;
        }
        }
        break;
    case 1:
        if (op == 0x76) {                                                           /* HALT */
            z->halted = 1;
            z->halt_at = (uint16_t)(z->pc - 1);
            z->t += 4;
        } else if (r == 6) {                    /* LD r,(HL): with an index, H and L are H and L */
            a = HLADDR();
            setr(z, y, &z->hl, RD(a));
            z->t += idx ? 15 : 7;
        } else if (y == 6) {
            a = HLADDR();
            WR(a, getr(z, r, &z->hl));
            z->t += idx ? 15 : 7;
        } else {
            setr(z, y, xy, getr(z, r, xy));
            z->t += 4;
        }
        break;
    case 2:
        if (r == 6) { a = HLADDR(); alu(z, y, RD(a)); z->t += idx ? 15 : 7; }
        else { alu(z, y, getr(z, r, xy)); z->t += 4; }
        break;
    default:
        switch (r) {
        case 0:
            if (cond(z, y)) { z->pc = pop(z); z->t += 11; } else z->t += 5;
            break;
        case 1:
            if (!q) {
                uint16_t w = pop(z);
                if (p == 3) { z->a = (uint8_t)(w >> 8); z->f = (uint8_t)w; } else *rp(z, p, xy) = w;
                z->t += 10;
            } else switch (p) {
                case 0: z->pc = pop(z); z->t += 10; break;                                 /* RET */
                case 1: {                                                                   /* EXX */
                    uint16_t t;
                    t = z->bc; z->bc = z->bc2; z->bc2 = t;
                    t = z->de; z->de = z->de2; z->de2 = t;
                    t = z->hl; z->hl = z->hl2; z->hl2 = t;
                    z->t += 4;
                    break;
                }
                case 2: z->pc = *xy; z->t += 4; break;                                     /* JP (HL) */
                default: z->sp = *xy; z->t += 6; break;                                    /* LD SP,HL */
            }
            break;
        case 2: { uint16_t nn = fetch16(z); if (cond(z, y)) z->pc = nn; z->t += 10; break; }
        case 3:
            switch (y) {
            case 0: z->pc = fetch16(z); z->t += 10; break;
            case 2: { uint8_t n = fetch(z); port_out(z, (uint16_t)(z->a << 8 | n), z->a); z->t += 11; break; }
            case 3: { uint8_t n = fetch(z); z->a = port_in(z, (uint16_t)(z->a << 8 | n)); z->t += 11; break; }
            case 4: { uint16_t w = rd16(z, z->sp); wr16(z, z->sp, *xy); *xy = w; z->t += 19; break; }
            case 5: { uint16_t w = z->de; z->de = z->hl; z->hl = w; z->t += 4; break; }   /* not IX */
            case 6: z->iff1 = z->iff2 = 0; z->t += 4; break;
            default: z->iff1 = z->iff2 = 1; z->t += 4; break;
            }
            break;
        case 4: {
            uint16_t nn = fetch16(z);
            if (cond(z, y)) { push(z, z->pc); z->pc = nn; z->t += 17; } else z->t += 10;
            break;
        }
        case 5:
            if (!q) { push(z, p == 3 ? (uint16_t)(z->a << 8 | z->f) : *rp(z, p, xy)); z->t += 11; }
            else { uint16_t nn = fetch16(z); push(z, z->pc); z->pc = nn; z->t += 17; }    /* CALL */
            break;
        case 6: alu(z, y, fetch(z)); z->t += 7; break;
        default: push(z, z->pc); z->pc = (uint16_t)(y * 8); z->t += 11; break;          /* RST */
        }
        break;
    }
#undef HLADDR
}

/* ================================================================ the machine */

static uint8_t port_in(Z80 *z, uint16_t port)
{
    (void)z;
    switch (port & 255) {
    case 1: return (uint8_t)con_get();
    case 2: if (con_keyboard) return (uint8_t)con_ready(); break;
    case 3: if (con_keyboard) return (uint8_t)con_wait(); break;
    }
    return 0xFF;
}

static void port_out(Z80 *z, uint16_t port, uint8_t v)
{
    (void)z;
    if ((port & 255) == 1) con_put(v);
}

/* ---------------------------------------------------------------- running a program */

static Z80 zz;
static uint64_t t_before, t_last;       /* T-states before the last two instructions */

/* call the program at org, as a subroutine that returns to the HALT at 0000h */
static void start(Z80 *z, uint16_t org)
{
    tables();
    z->m[0] = 0x76;
    z->sp = 0x0100;
    push(z, 0x0000);
    z->pc = org;
    z->a = 0xFF; z->f = 0xFF;
}

/* run until the program ends, T-state max is reached or the console wants a stop */
static int run(Z80 *z, uint64_t max)
{
    con_stop = 0;
    while (!z->halted && z->t < max && !con_stop) { t_before = t_last; t_last = z->t; step(z); }
    if (z->halted && z->halt_at == 0) { z->t = t_before; return SIM_RETURNED; }     /* without the return and the HALT */
    return z->halted ? SIM_ERROR : con_stop ? con_stop : SIM_SLICE;
}

#ifdef SIM_LIBRARY

int sim_load(const unsigned char *program, int size)
{
    if (size < 0 || size > 0x10000 - 0x100) return 0;
    memcpy(zz.m + 0x100, program, (size_t)size);
    start(&zz, 0x100);
    return 1;
}

int sim_run(double cycles) { return run(&zz, zz.t + (uint64_t)cycles); }
double sim_cycles(void) { return (double)zz.t; }

const char *sim_message(void)
{
    static char msg[40];
    snprintf(msg, sizeof msg, "HALT at %04Xh", zz.halt_at);
    return msg;
}

#else

/* ---------------------------------------------------------------- main */

static long parse_num(const char *s)
{
    size_t n = strlen(s);
    if (n > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) return strtol(s + 2, NULL, 16);
    if (n > 1 && (s[n - 1] == 'h' || s[n - 1] == 'H')) return strtol(s, NULL, 16);
    return strtol(s, NULL, 10);
}

static void usage(void)
{
    fputs("usage: z80sim [--org ADDR] [--max N] [--dump ADDR LEN]... [--in TEXT | --keys TEXT] prog.bin\n", stderr);
    exit(2);
}

int main(int argc, char **argv)
{
    Z80 *z = &zz;
    const char *bin = NULL;
    long org = 0x100, dumps[32][2];
    unsigned long long max = 4000000000ULL;
    int i, nd = 0, how;
    FILE *f;
    size_t n;

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--org") && i + 1 < argc) org = parse_num(argv[++i]);
        else if (!strcmp(argv[i], "--max") && i + 1 < argc) max = strtoull(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--in") && i + 1 < argc) con_text = (const unsigned char *)argv[++i];
        else if (!strcmp(argv[i], "--keys") && i + 1 < argc) { con_text = (const unsigned char *)argv[++i]; con_keyboard = 1; }
        else if (!strcmp(argv[i], "--dump") && i + 2 < argc && nd < 32) {
            dumps[nd][0] = parse_num(argv[++i]);
            dumps[nd][1] = parse_num(argv[++i]);
            nd++;
        }
        else if (argv[i][0] == '-' || bin) usage();
        else bin = argv[i];
    }
    if (!bin || org < 0x100 || org > 0xFFFF) usage();
    f = fopen(bin, "rb");
    if (!f) { perror(bin); return 2; }
    n = fread(z->m + org, 1, (size_t)(0x10000 - org), f);
    fclose(f);
    (void)n;
    start(z, (uint16_t)org);
    how = run(z, max);
    fflush(stdout);
    if (how == SIM_RETURNED) fprintf(stderr, "z80sim: returned states=%llu\n", (unsigned long long)z->t);
    else if (how == SIM_ERROR) fprintf(stderr, "z80sim: halt at %04Xh states=%llu\n", z->halt_at, (unsigned long long)z->t);
    else if (how == SIM_INPUT) fprintf(stderr, "z80sim: waiting for input at %04Xh states=%llu\n", z->pc, (unsigned long long)z->t);
    else fprintf(stderr, "z80sim: timeout at %04Xh states=%llu\n", z->pc, (unsigned long long)z->t);
    for (i = 0; i < nd; i++) {
        long k;
        fprintf(stderr, "dump %04lX ", dumps[i][0]);
        for (k = 0; k < dumps[i][1]; k++) fprintf(stderr, "%02X", z->m[(dumps[i][0] + k) & 0xFFFF]);
        fputc('\n', stderr);
    }
    return how == SIM_RETURNED ? 0 : 1;
}

#endif
