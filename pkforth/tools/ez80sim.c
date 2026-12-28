/* ez80sim.c - a plain eZ80 machine in ADL mode, to run pkforth's code for the eZ80
 * (--target ez80) without any real hardware: 16 MB of RAM and a console on I/O port 1.
 * C99, standard library only.
 *
 *   ez80sim [options] prog.bin
 *     --org ADDR       load and start address (default 000100h; 0x.., ..h or decimal)
 *     --max N          stop after N cycles (default 4000000000)
 *     --dump ADDR LEN  after the run, print LEN bytes of memory from ADDR (repeatable)
 *     --in TEXT        console input: IN A,(1) returns its bytes, then 0
 *     --keys TEXT     the same for a program compiled with --playground, which can wait for a
 *                      key: IN A,(2) is 1 if a byte is left, else 0; IN A,(3) the same, and ends the
 *                      run if there is none. <N> is the byte N
 *     --ti84ce         a program for the TI-84 Plus CE (--target ti84ce): loaded at D1A87Fh,
 *                      started after its two header bytes, with the TI-OS routines that
 *                      pkforth's console module calls standing in (below)
 *
 * The CPU runs in ADL mode only: registers and addresses are 24 bits wide, PUSH and POP move
 * 3 bytes, and an immediate address or number nn is 3 bytes. It has the Z80 instruction set
 * with these eZ80 additions: LD rr,(HL) / LD (HL),rr, LD rr,(IX/IY+d) / LD (IX/IY+d),rr,
 * LEA, PEA and MLT, and the .SIL suffix (52h) on ADD, ADC and SBC HL,rr (rr not SP, which would
 * be the Z80 mode's own stack pointer SPS): 16-bit arithmetic,
 * the carry out of bit 15, HL's upper byte cleared (as CEmu does). The suffix on any other
 * instruction stops the machine ("halt at" it); the other suffixes, the Z80-mode MBASE and
 * the interrupt modes of the eZ80 are not modelled.
 *
 * Memory starts as zeros, with a HALT (76h) at 000000h. The program is called like a
 * subroutine: its return address 000000h is on a small stack below the program, so its
 * final RET reaches the HALT and stops the machine. OUT (1),A writes A to stdout; other
 * ports read FFh and ignore writes. There are no interrupts.
 *
 * Time is counted in eZ80 bus cycles, roughly: one per byte fetched, read or written, and
 * one more for a taken jump, a call or a return. It is for comparing programs, not a
 * datasheet's figure.
 *
 * With --ti84ce, a call to one of these TI-OS addresses (CE-Programming's ti84pce.inc) runs
 * a stand-in and returns: ti.PutC (0207B8h) writes A to stdout, ti.NewLine (0207F0h) writes
 * 0Ah, ti.ClrScrnFull (020810h) and ti.HomeUp (020828h) do nothing. Each one checks that
 * IY = ti.flags (D00080h), as TI-OS needs, and that interrupts are off, as pkforth's start
 * code leaves them; else the machine stops ("halt at" the routine). This checks pkforth's
 * code around TI-OS, not TI-OS itself.
 *
 * At the end, on stderr:
 *   ez80sim: returned states=N        (or "halt at", "timeout at" or "waiting for input at XXXXXXh")
 *   dump XXXXXX HEXBYTES               one line per --dump
 * The exit status is 0 when the program returned, 1 otherwise, 2 for a usage error.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "simapi.h"      /* the console, and the functions the playground calls */

#define MEMSIZE 0x1000000u
#define M24 0xFFFFFFu

enum { FC = 1, FN = 2, FP = 4, FX = 8, FH = 16, FY = 32, FZ = 64, FS = 128 };

typedef struct {
    uint8_t a, f;
    uint32_t bc, de, hl, ix, iy, sp, pc;
    uint32_t af2, bc2, de2, hl2;
    uint8_t i, r, iff1, iff2, halted;
    uint32_t halt_at;
    uint64_t t;
    uint8_t *m;
} CPU;

static uint8_t sz53[256], sz53p[256];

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

static uint8_t RD(CPU *z, uint32_t a) { z->t++; return z->m[a & M24]; }
#ifndef EZ80SIM_ON_WRITE
#define EZ80SIM_ON_WRITE(a)                     /* tests/ez80check/ez80xcheck.c notes the writes */
#endif
static void WR(CPU *z, uint32_t a, uint8_t v) { z->t++; z->m[a & M24] = v; EZ80SIM_ON_WRITE(a & M24); }
static uint8_t fetch(CPU *z) { uint8_t v = RD(z, z->pc); z->pc = (z->pc + 1) & M24; return v; }
static uint32_t rd24(CPU *z, uint32_t a) { return RD(z, a) | (uint32_t)RD(z, a + 1) << 8 | (uint32_t)RD(z, a + 2) << 16; }
static void wr24(CPU *z, uint32_t a, uint32_t v) { WR(z, a, (uint8_t)v); WR(z, a + 1, (uint8_t)(v >> 8)); WR(z, a + 2, (uint8_t)(v >> 16)); }
static uint32_t fetch24(CPU *z) { uint32_t v = rd24(z, z->pc); z->pc = (z->pc + 3) & M24; return v; }
static void push(CPU *z, uint32_t v) { z->sp = (z->sp - 3) & M24; wr24(z, z->sp, v); }
static uint32_t pop(CPU *z) { uint32_t v = rd24(z, z->sp); z->sp = (z->sp + 3) & M24; return v; }
static int8_t disp(CPU *z) { return (int8_t)fetch(z); }

static uint8_t port_in(CPU *z, uint32_t port)
{
    (void)z;
    switch (port & 255) {
    case 1: return (uint8_t)con_get();
    case 2: if (con_keyboard) return (uint8_t)con_ready(); break;
    case 3: if (con_keyboard) return (uint8_t)con_wait(); break;
    }
    return 0xFF;
}

static void port_out(CPU *z, uint32_t port, uint8_t v)
{
    (void)z;
    if ((port & 255) == 1) con_put(v);
}

/* ---------------------------------------------------------------- registers */

/* 8-bit register r (0 B, 1 C, 2 D, 3 E, 4 H, 5 L, 7 A); H and L are bits 8-15 and 0-7 of *xy */
static uint8_t getr(CPU *z, int r, const uint32_t *xy)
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

static void setr(CPU *z, int r, uint32_t *xy, uint8_t v)
{
    switch (r) {
    case 0: z->bc = (z->bc & 0xFF00FFu) | (uint32_t)v << 8; break;
    case 1: z->bc = (z->bc & 0xFFFF00u) | v; break;
    case 2: z->de = (z->de & 0xFF00FFu) | (uint32_t)v << 8; break;
    case 3: z->de = (z->de & 0xFFFF00u) | v; break;
    case 4: *xy = (*xy & 0xFF00FFu) | (uint32_t)v << 8; break;
    case 5: *xy = (*xy & 0xFFFF00u) | v; break;
    default: z->a = v; break;
    }
}

/* register pair p (0 BC, 1 DE, 2 HL/IX/IY, 3 SP) */
static uint32_t *rp(CPU *z, int p, uint32_t *xy)
{
    return p == 0 ? &z->bc : p == 1 ? &z->de : p == 2 ? xy : &z->sp;
}

static int cond(CPU *z, int c)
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

static void alu(CPU *z, int op, uint8_t v)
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

static uint8_t inc8(CPU *z, uint8_t v)
{
    uint8_t r = (uint8_t)(v + 1);
    z->f = (uint8_t)((z->f & FC) | sz53[r] | ((r & 15) == 0 ? FH : 0) | (r == 0x80 ? FP : 0));
    return r;
}

static uint8_t dec8(CPU *z, uint8_t v)
{
    uint8_t r = (uint8_t)(v - 1);
    z->f = (uint8_t)((z->f & FC) | sz53[r] | FN | ((v & 15) == 0 ? FH : 0) | (v == 0x80 ? FP : 0));
    return r;
}

/* 24-bit ADD, ADC, SBC: carry out of bit 23, H from bit 11, S, Z and V on 24 bits */
static uint32_t add24(CPU *z, uint32_t a, uint32_t b)
{
    uint32_t r = a + b;
    z->f = (uint8_t)((z->f & (FS | FZ | FP)) | (((a ^ b ^ r) >> 8) & FH) | ((r >> 24) & 1));
    return r & M24;
}

static uint32_t adc24(CPU *z, uint32_t a, uint32_t b)
{
    uint32_t r = a + b + (z->f & FC);
    z->f = (uint8_t)(((r >> 16) & FS) | ((r & M24) ? 0 : FZ) | (((a ^ b ^ r) >> 8) & FH)
                     | ((~(a ^ b) & (a ^ r) & 0x800000u) ? FP : 0) | ((r >> 24) & 1));
    return r & M24;
}

static uint32_t sbc24(CPU *z, uint32_t a, uint32_t b)
{
    uint32_t r = a - b - (z->f & FC);
    z->f = (uint8_t)(((r >> 16) & FS) | ((r & M24) ? 0 : FZ) | (((a ^ b ^ r) >> 8) & FH)
                     | (((a ^ b) & (a ^ r) & 0x800000u) ? FP : 0) | FN | ((r >> 24) & 1));
    return r & M24;
}

/* the same on 16 bits (the .SIL suffix): the carry out of bit 15, the result's upper byte 0 */
static uint32_t add16(CPU *z, uint32_t a, uint32_t b)
{
    uint32_t r;
    a &= 0xFFFF; b &= 0xFFFF; r = a + b;
    z->f = (uint8_t)((z->f & (FS | FZ | FP)) | (((a ^ b ^ r) >> 8) & FH) | ((r >> 16) & 1));
    return r & 0xFFFF;
}

static uint32_t adc16(CPU *z, uint32_t a, uint32_t b, int sub)
{
    uint32_t r;
    a &= 0xFFFF; b &= 0xFFFF;
    r = sub ? a - b - (z->f & FC) : a + b + (z->f & FC);
    z->f = (uint8_t)(((r >> 8) & FS) | ((r & 0xFFFF) ? 0 : FZ) | (((a ^ b ^ r) >> 8) & FH)
                     | (((sub ? (a ^ b) : ~(a ^ b)) & (a ^ r) & 0x8000u) ? FP : 0) | (sub ? FN : 0) | ((r >> 16) & 1));
    return r & 0xFFFF;
}

static uint8_t rot(CPU *z, int y, uint8_t v)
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

static void bit(CPU *z, int n, uint8_t v)
{
    uint8_t r = (uint8_t)(v & (1 << n));
    z->f = (uint8_t)((z->f & FC) | FH | (r ? (r & FS) : (FZ | FP)) | (v & (FX | FY)));
}

static void daa(CPU *z)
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

static void op_cb(CPU *z)
{
    uint8_t op = fetch(z), v;
    int x = op >> 6, y = (op >> 3) & 7, r = op & 7;
    v = r == 6 ? RD(z, z->hl) : getr(z, r, &z->hl);
    switch (x) {
    case 0: v = rot(z, y, v); break;
    case 1: bit(z, y, v); break;
    case 2: v = (uint8_t)(v & ~(1 << y)); break;
    default: v = (uint8_t)(v | 1 << y); break;
    }
    if (x != 1) {
        if (r == 6) WR(z, z->hl, v); else setr(z, r, &z->hl, v);
    }
}

static void op_xycb(CPU *z, uint32_t *xy)
{
    uint32_t a = (*xy + (uint32_t)(int32_t)disp(z)) & M24;
    uint8_t op = fetch(z), v = RD(z, a);
    int x = op >> 6, y = (op >> 3) & 7;
    switch (x) {
    case 0: v = rot(z, y, v); break;
    case 1: bit(z, y, v); break;
    case 2: v = (uint8_t)(v & ~(1 << y)); break;
    default: v = (uint8_t)(v | 1 << y); break;
    }
    if (x != 1) WR(z, a, v);
}

/* LD rr,(addr) / LD (addr),rr of the eZ80: which = 0 BC, 1 DE, 2 HL, 3 IX, 4 IY */
static uint32_t *xreg(CPU *z, int which)
{
    switch (which) {
    case 0: return &z->bc;
    case 1: return &z->de;
    case 2: return &z->hl;
    case 3: return &z->ix;
    default: return &z->iy;
    }
}

static void op_ed(CPU *z)
{
    uint8_t op = fetch(z), v;
    int x = op >> 6, y = (op >> 3) & 7, r = op & 7, p = y >> 1, q = y & 1;
    /* eZ80: LD rr,(HL) and LD (HL),rr */
    switch (op) {
    case 0x07: case 0x17: case 0x27: case 0x37: case 0x31:
        *xreg(z, op == 0x07 ? 0 : op == 0x17 ? 1 : op == 0x27 ? 2 : op == 0x37 ? 3 : 4) = rd24(z, z->hl);
        return;
    case 0x0F: case 0x1F: case 0x2F: case 0x3F: case 0x3E:
        wr24(z, z->hl, *xreg(z, op == 0x0F ? 0 : op == 0x1F ? 1 : op == 0x2F ? 2 : op == 0x3F ? 3 : 4));
        return;
    case 0x02: case 0x03: case 0x12: case 0x13: case 0x22: case 0x23: case 0x32: case 0x33: case 0x54: case 0x55: {
        /* LEA rr, IX/IY+d */
        int d = disp(z);
        uint32_t base, *dst;
        switch (op) {
        case 0x02: dst = &z->bc; base = z->ix; break;
        case 0x03: dst = &z->bc; base = z->iy; break;
        case 0x12: dst = &z->de; base = z->ix; break;
        case 0x13: dst = &z->de; base = z->iy; break;
        case 0x22: dst = &z->hl; base = z->ix; break;
        case 0x23: dst = &z->hl; base = z->iy; break;
        case 0x32: dst = &z->ix; base = z->ix; break;
        case 0x33: dst = &z->iy; base = z->iy; break;
        case 0x54: dst = &z->ix; base = z->iy; break;
        default: dst = &z->iy; base = z->ix; break;
        }
        *dst = (base + (uint32_t)d) & M24;
        return;
    }
    case 0x65: case 0x66: { int d = disp(z); push(z, ((op == 0x65 ? z->ix : z->iy) + (uint32_t)d) & M24); return; }  /* PEA */
    case 0x4C: case 0x5C: case 0x6C: case 0x7C: {                                                   /* MLT */
        uint32_t *rr = op == 0x4C ? &z->bc : op == 0x5C ? &z->de : op == 0x6C ? &z->hl : &z->sp;
        *rr = ((*rr >> 8) & 255) * (*rr & 255);
        return;
    }
    default: break;
    }
    if (x == 1) {
        switch (r) {
        case 0:
            v = port_in(z, z->bc);
            if (y != 6) setr(z, y, &z->hl, v);
            z->f = (uint8_t)((z->f & FC) | sz53p[v]);
            break;
        case 1: port_out(z, z->bc, y == 6 ? 0 : getr(z, y, &z->hl)); break;
        case 2: z->hl = q ? adc24(z, z->hl, *rp(z, p, &z->hl)) : sbc24(z, z->hl, *rp(z, p, &z->hl)); break;
        case 3: {
            uint32_t nn = fetch24(z);
            if (q) *rp(z, p, &z->hl) = rd24(z, nn); else wr24(z, nn, *rp(z, p, &z->hl));
            break;
        }
        case 4: v = z->a; z->a = 0; alu(z, 2, v); break;                                    /* NEG */
        case 5: z->pc = pop(z); z->iff1 = z->iff2; z->t++; break;                           /* RETN, RETI */
        case 6: break;                                                                      /* IM */
        default:
            switch (y) {
            case 0: z->i = z->a; break;
            case 1: z->r = z->a; break;
            case 2: case 3:
                z->a = y == 2 ? z->i : z->r;
                z->f = (uint8_t)((z->f & FC) | sz53[z->a] | (z->iff2 ? FP : 0));
                break;
            case 4: v = RD(z, z->hl);                                                       /* RRD */
                WR(z, z->hl, (uint8_t)((z->a << 4) | (v >> 4)));
                z->a = (uint8_t)((z->a & 0xF0) | (v & 15));
                z->f = (uint8_t)((z->f & FC) | sz53p[z->a]);
                break;
            case 5: v = RD(z, z->hl);                                                       /* RLD */
                WR(z, z->hl, (uint8_t)((v << 4) | (z->a & 15)));
                z->a = (uint8_t)((z->a & 0xF0) | (v >> 4));
                z->f = (uint8_t)((z->f & FC) | sz53p[z->a]);
                break;
            default: break;
            }
        }
    } else if (x == 2 && y >= 4 && r <= 1) {                    /* LDI LDD LDIR LDDR, CPI ... */
        int d = (y & 1) ? -1 : 1, rep = y >= 6, again = 0;
        if (r == 0) {
            v = RD(z, z->hl);
            WR(z, z->de, v);
            z->hl = (z->hl + (uint32_t)d) & M24; z->de = (z->de + (uint32_t)d) & M24; z->bc = (z->bc - 1) & M24;
            z->f = (uint8_t)((z->f & (FS | FZ | FC)) | (z->bc ? FP : 0));
            again = rep && z->bc;
        } else {
            unsigned rr, h;
            v = RD(z, z->hl);
            rr = (unsigned)z->a - v;
            h = (z->a ^ v ^ rr) & FH;
            z->hl = (z->hl + (uint32_t)d) & M24; z->bc = (z->bc - 1) & M24;
            z->f = (uint8_t)((z->f & FC) | FN | h | (z->bc ? FP : 0) | (sz53[rr & 255] & (FS | FZ)));
            again = rep && z->bc && (rr & 255);
        }
        if (again) z->pc = (z->pc - 2) & M24;
    }
    /* anything else: a NOP */
}

/* ---------------------------------------------------------------- one instruction */

static void step(CPU *z)
{
    uint8_t op = fetch(z), v;
    uint32_t *xy = &z->hl, a;
    int idx = 0, x, y, r, p, q;
    while (op == 0xDD || op == 0xFD) {
        xy = op == 0xDD ? &z->ix : &z->iy;
        idx = 1;
        op = fetch(z);
    }
    if (op == 0xCB) { if (idx) op_xycb(z, xy); else op_cb(z); return; }
    if (op == 0xED) { op_ed(z); return; }
    if (op == 0x52 && !idx) {                   /* .SIL: ADD HL,rr; ADC HL,rr; SBC HL,rr */
        uint32_t at = (z->pc - 1) & M24;
        op = fetch(z);
        if ((op & 0xFF) != 0x39 && (op & 0xCF) == 0x09) { z->hl = add16(z, z->hl, *rp(z, (op >> 4) & 3, &z->hl)); return; }
        if (op == 0xED) {
            op = fetch(z);
            if ((op & 0xC7) == 0x42 && (op & 0x30) != 0x30) { z->hl = adc16(z, z->hl, *rp(z, (op >> 4) & 3, &z->hl), !(op & 8)); return; }
        }
        z->halted = 1;                          /* not modelled */
        z->halt_at = at;
        return;
    }
    if (idx) {                                  /* eZ80: LD rr,(IX/IY+d), LD (IX/IY+d),rr */
        uint32_t *other = xy == &z->ix ? &z->iy : &z->ix, *rr = NULL;
        int store = 0;
        switch (op) {
        case 0x07: rr = &z->bc; break;
        case 0x17: rr = &z->de; break;
        case 0x27: rr = &z->hl; break;
        case 0x37: rr = xy; break;
        case 0x31: rr = other; break;
        case 0x0F: rr = &z->bc; store = 1; break;
        case 0x1F: rr = &z->de; store = 1; break;
        case 0x2F: rr = &z->hl; store = 1; break;
        case 0x3F: rr = xy; store = 1; break;
        case 0x3E: rr = other; store = 1; break;
        default: break;
        }
        if (rr) {
            uint32_t ea = (*xy + (uint32_t)(int32_t)disp(z)) & M24;
            if (store) wr24(z, ea, *rr); else *rr = rd24(z, ea);
            return;
        }
    }
#define HLADDR() (idx ? (*xy + (uint32_t)(int32_t)disp(z)) & M24 : z->hl)
    x = op >> 6; y = (op >> 3) & 7; r = op & 7; p = y >> 1; q = y & 1;
    switch (x) {
    case 0:
        switch (r) {
        case 0:
            switch (y) {
            case 0: break;                                                                  /* NOP */
            case 1: {                                                                       /* EX AF,AF' */
                uint32_t t = (uint32_t)(z->a << 8 | z->f);
                z->a = (uint8_t)(z->af2 >> 8); z->f = (uint8_t)z->af2; z->af2 = t;
                break;
            }
            case 2: {                                                                       /* DJNZ */
                int8_t d = disp(z);
                setr(z, 0, &z->hl, (uint8_t)(getr(z, 0, &z->hl) - 1));
                if ((z->bc >> 8) & 255) { z->pc = (z->pc + (uint32_t)(int32_t)d) & M24; z->t++; }
                break;
            }
            case 3: { int8_t d = disp(z); z->pc = (z->pc + (uint32_t)(int32_t)d) & M24; z->t++; break; }
            default: {
                int8_t d = disp(z);
                if (cond(z, y - 4)) { z->pc = (z->pc + (uint32_t)(int32_t)d) & M24; z->t++; }
                break;
            }
            }
            break;
        case 1:
            if (!q) *rp(z, p, xy) = fetch24(z);
            else *xy = add24(z, *xy, *rp(z, p, xy));
            break;
        case 2:
            switch (y) {
            case 0: WR(z, z->bc, z->a); break;
            case 1: z->a = RD(z, z->bc); break;
            case 2: WR(z, z->de, z->a); break;
            case 3: z->a = RD(z, z->de); break;
            case 4: wr24(z, fetch24(z), *xy); break;
            case 5: *xy = rd24(z, fetch24(z)); break;
            case 6: WR(z, fetch24(z), z->a); break;
            default: z->a = RD(z, fetch24(z)); break;
            }
            break;
        case 3:
            if (q) *rp(z, p, xy) = (*rp(z, p, xy) - 1) & M24; else *rp(z, p, xy) = (*rp(z, p, xy) + 1) & M24;
            break;
        case 4: case 5:
            if (y == 6) {
                a = HLADDR();
                WR(z, a, r == 4 ? inc8(z, RD(z, a)) : dec8(z, RD(z, a)));
            } else {
                v = getr(z, y, xy);
                setr(z, y, xy, r == 4 ? inc8(z, v) : dec8(z, v));
            }
            break;
        case 6:
            if (y == 6) { a = HLADDR(); WR(z, a, fetch(z)); }
            else setr(z, y, xy, fetch(z));
            break;
        default: {
            uint8_t c;
            switch (y) {
            case 0: z->a = (uint8_t)(z->a << 1 | z->a >> 7); c = z->a & 1; break;                  /* RLCA */
            case 1: c = z->a & 1; z->a = (uint8_t)(z->a >> 1 | c << 7); break;                     /* RRCA */
            case 2: c = z->a >> 7; z->a = (uint8_t)(z->a << 1 | (z->f & FC)); break;               /* RLA */
            case 3: c = z->a & 1; z->a = (uint8_t)(z->a >> 1 | (z->f & FC) << 7); break;           /* RRA */
            case 4: daa(z); return;
            case 5: z->a = (uint8_t)~z->a; z->f = (uint8_t)((z->f & (FS | FZ | FP | FC)) | FH | FN); return;   /* CPL */
            case 6: z->f = (uint8_t)((z->f & (FS | FZ | FP)) | FC); return;                                    /* SCF */
            default: z->f = (uint8_t)((z->f & (FS | FZ | FP)) | ((z->f & FC) ? FH : FC)); return;               /* CCF */
            }
            z->f = (uint8_t)((z->f & (FS | FZ | FP)) | c);
            break;
        }
        }
        break;
    case 1:
        if (op == 0x76) {                                                                   /* HALT */
            z->halted = 1;
            z->halt_at = (z->pc - 1) & M24;
        } else if (r == 6) {
            a = HLADDR();
            setr(z, y, &z->hl, RD(z, a));
        } else if (y == 6) {
            a = HLADDR();
            WR(z, a, getr(z, r, &z->hl));
        } else {
            setr(z, y, xy, getr(z, r, xy));
        }
        break;
    case 2:
        if (r == 6) { a = HLADDR(); alu(z, y, RD(z, a)); }
        else alu(z, y, getr(z, r, xy));
        break;
    default:
        switch (r) {
        case 0:
            if (cond(z, y)) { z->pc = pop(z); z->t++; }
            break;
        case 1:
            if (!q) {
                uint32_t w = pop(z);
                if (p == 3) { z->a = (uint8_t)(w >> 8); z->f = (uint8_t)w; } else *rp(z, p, xy) = w;
            } else switch (p) {
                case 0: z->pc = pop(z); z->t++; break;                                     /* RET */
                case 1: {                                                                   /* EXX */
                    uint32_t t;
                    t = z->bc; z->bc = z->bc2; z->bc2 = t;
                    t = z->de; z->de = z->de2; z->de2 = t;
                    t = z->hl; z->hl = z->hl2; z->hl2 = t;
                    break;
                }
                case 2: z->pc = *xy; z->t++; break;                                        /* JP (HL) */
                default: z->sp = *xy; break;                                               /* LD SP,HL */
            }
            break;
        case 2: { uint32_t nn = fetch24(z); if (cond(z, y)) { z->pc = nn; z->t++; } break; }
        case 3:
            switch (y) {
            case 0: z->pc = fetch24(z); z->t++; break;
            case 2: { uint8_t n = fetch(z); port_out(z, (uint32_t)(z->a << 8 | n), z->a); break; }
            case 3: { uint8_t n = fetch(z); z->a = port_in(z, (uint32_t)(z->a << 8 | n)); break; }
            case 4: { uint32_t w = rd24(z, z->sp); wr24(z, z->sp, *xy); *xy = w; break; }
            case 5: { uint32_t w = z->de; z->de = z->hl; z->hl = w; break; }               /* not IX */
            case 6: z->iff1 = z->iff2 = 0; break;
            default: z->iff1 = z->iff2 = 1; break;
            }
            break;
        case 4: {
            uint32_t nn = fetch24(z);
            if (cond(z, y)) { push(z, z->pc); z->pc = nn; z->t++; }
            break;
        }
        case 5:
            if (!q) push(z, p == 3 ? (uint32_t)(z->a << 8 | z->f) : *rp(z, p, xy));
            else { uint32_t nn = fetch24(z); push(z, z->pc); z->pc = nn; z->t++; }       /* CALL */
            break;
        case 6: alu(z, y, fetch(z)); break;
        default: push(z, z->pc); z->pc = (uint32_t)(y * 8); z->t++; break;                /* RST */
        }
        break;
    }
#undef HLADDR
}

/* ---------------------------------------------------------------- running a program */

/* --ti84ce: the stand-in of the TI-OS routine at pc, 1 if there is one */
static int ti84ce_call(CPU *z)
{
    switch (z->pc) {
    case 0x0207B8: if (z->iy == 0xD00080 && !z->iff1) con_put(z->a); break;     /* ti.PutC */
    case 0x0207F0: if (z->iy == 0xD00080 && !z->iff1) con_put('\n'); break;    /* ti.NewLine */
    case 0x020810: case 0x020828: break;                                         /* ti.ClrScrnFull, ti.HomeUp */
    default: return 0;
    }
    if (z->iy != 0xD00080 || z->iff1) {
        z->halted = 1;
        z->halt_at = z->pc;
        return 1;
    }
    z->pc = pop(z);
    z->t += 4;
    return 1;
}

static CPU zz;
static int ti84ce;
static uint64_t t_before, t_last;       /* cycles before the last two instructions */

/* the machine's memory; 0 if there is none */
static int memory(CPU *z)
{
    z->m = calloc(MEMSIZE, 1);
    return z->m != NULL;
}

/* call the program at org, as a subroutine that returns to the HALT at 000000h */
static void start(CPU *z, uint32_t org)
{
    tables();
    z->m[0] = 0x76;
    z->sp = org;
    push(z, 0x000000);
    z->pc = org;
    if (ti84ce) {
        z->pc += 2;
        z->iy = 0xD00080;                   /* as TI-OS runs a program */
        z->iff1 = z->iff2 = 1;
    }
    z->a = 0xFF; z->f = 0xFF;
    z->t = 0;
}

/* run until the program ends, cycle max is reached or the console wants a stop */
static int run(CPU *z, uint64_t max)
{
    con_stop = 0;
    while (!z->halted && z->t < max && !con_stop) {
        t_before = t_last;
        t_last = z->t;
        if (!(ti84ce && ti84ce_call(z))) step(z);
    }
    if (z->halted && z->halt_at == 0) { z->t = t_before; return SIM_RETURNED; }     /* without the return and the HALT */
    return z->halted ? SIM_ERROR : con_stop ? con_stop : SIM_SLICE;
}

#ifdef SIM_LIBRARY

int sim_load(const unsigned char *program, int size)
{
    if (size < 0 || size > 0xD00000 || !memory(&zz)) return 0;      /* below the stacks */
    memcpy(zz.m + 0x100, program, (size_t)size);
    start(&zz, 0x100);
    return 1;
}

int sim_run(double cycles) { return run(&zz, zz.t + (uint64_t)cycles); }
double sim_cycles(void) { return (double)zz.t; }

const char *sim_message(void)
{
    static char msg[40];
    snprintf(msg, sizeof msg, "HALT at %06lXh", (unsigned long)zz.halt_at);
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
    fputs("usage: ez80sim [--org ADDR] [--ti84ce] [--max N] [--dump ADDR LEN]... [--in TEXT | --keys TEXT] prog.bin\n", stderr);
    exit(2);
}

int main(int argc, char **argv)
{
    CPU *z = &zz;
    const char *bin = NULL;
    long org = 0x100, dumps[32][2];
    unsigned long long max = 4000000000ULL;
    int i, nd = 0, how;
    FILE *f;
    size_t n;

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--org") && i + 1 < argc) org = parse_num(argv[++i]);
        else if (!strcmp(argv[i], "--ti84ce")) { ti84ce = 1; org = 0xD1A87F; }
        else if (!strcmp(argv[i], "--max") && i + 1 < argc) max = strtoull(argv[++i], NULL, 10);
        else if (con_option(argv[i], argv[i + 1], 0)) i++;
        else if (!strcmp(argv[i], "--dump") && i + 2 < argc && nd < 32) {
            dumps[nd][0] = parse_num(argv[++i]);
            dumps[nd][1] = parse_num(argv[++i]);
            nd++;
        }
        else if (argv[i][0] == '-' || bin) usage();
        else bin = argv[i];
    }
    if (!bin || org < 0x100 || org > (long)M24) usage();
    if (!memory(z)) { fputs("ez80sim: out of memory\n", stderr); return 2; }
    f = fopen(bin, "rb");
    if (!f) { perror(bin); return 2; }
    n = fread(z->m + org, 1, (size_t)(MEMSIZE - (unsigned long)org), f);
    fclose(f);
    (void)n;
    if (ti84ce && (z->m[org] != 0xEF || z->m[org + 1] != 0x7B)) {
        fputs("ez80sim: not a TI-84 Plus CE program (EFh 7Bh)\n", stderr);
        return 2;
    }
    start(z, (uint32_t)org);
    how = run(z, max);
    fflush(stdout);
    if (how == SIM_RETURNED) fprintf(stderr, "ez80sim: returned states=%llu\n", (unsigned long long)z->t);
    else if (how == SIM_ERROR) fprintf(stderr, "ez80sim: halt at %06lXh states=%llu\n", (unsigned long)z->halt_at, (unsigned long long)z->t);
    else if (how == SIM_INPUT) fprintf(stderr, "ez80sim: waiting for input at %06lXh states=%llu\n", (unsigned long)z->pc, (unsigned long long)z->t);
    else fprintf(stderr, "ez80sim: timeout at %06lXh states=%llu\n", (unsigned long)z->pc, (unsigned long long)z->t);
    for (i = 0; i < nd; i++) {
        long k;
        fprintf(stderr, "dump %06lX ", dumps[i][0]);
        for (k = 0; k < dumps[i][1]; k++) fprintf(stderr, "%02X", z->m[(dumps[i][0] + k) & M24]);
        fputc('\n', stderr);
    }
    return how == SIM_RETURNED ? 0 : 1;
}

#endif
