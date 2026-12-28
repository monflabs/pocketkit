/* m6502sim.c - a plain 6502 machine, to run pkforth's code for the 6502 (--target 6502): 64 KB
 * of RAM and a console byte at FFF0h. The processor is the NMOS 6502 (MOS Technology's, as in
 * the Commodore 64, the Apple II, the Atari 8-bit computers and the BBC Micro): its 151
 * documented opcodes, decimal mode as the NMOS chip computes it, and its cycle counts, with
 * the extra cycle of an indexed read that crosses a page and of a branch taken (one more when
 * it crosses a page). C99, standard library only.
 *
 *   m6502sim [options] prog.bin
 *     --org ADDR       load and start address (default 0800h; 0x.., ..h, $.. or decimal)
 *     --max N          stop after N cycles (default 4000000000)
 *     --dump ADDR LEN  after the run, print LEN bytes from ADDR (repeatable)
 *     --in TEXT        console input: a read of FFF0h returns its bytes, then 0
 *     --keys TEXT     the same for a program compiled with --playground, which can wait for a
 *                      key: FFF1h is 1 if a byte is left, else 0; FFF2h the same, and ends the
 *                      run if there is none. <N> is the byte N
 *     --start ADDR     start there instead of at ORG, with nothing on the stack: for
 *                      processor tests that end in a jump to themselves (see below)
 *     --c64 prog.prg   a Commodore 64 program (--target c64): see below
 *
 * Memory starts as zeros. The program is called like a subroutine (JSR): its return address,
 * 0000h, is on the stack (S = FFh before the call), so its final RTS reaches 0000h and stops
 * the machine. A byte written to FFF0h goes to stdout. There are no interrupts. An opcode the
 * NMOS 6502 does not document, and BRK, stop the machine; so does a jump or a branch to
 * itself (a trap). With --start, BRK runs as the processor runs it, through the vector at
 * FFFEh.
 *
 * --c64 runs a Commodore 64 program as BASIC's RUN would, with stand-ins for the KERNAL
 * routines it calls (their addresses and what they do are those of the Commodore 64
 * Programmer's Reference Guide), so that pkforth's code is tested, not the KERNAL:
 *   - the file is a .prg: its load address (0801h, BASIC's program memory), then a BASIC line
 *     "SYS n"; the program starts at n with S = F6h, as BASIC's SYS leaves it, and must
 *     return with S as it was. It must end below A000h, where BASIC's ROM is;
 *   - BASIC's zero page (02h-8Fh) is filled with a pattern before the start, and must hold it
 *     again at the end: BASIC needs it;
 *   - FFD2h (CHROUT): the character in A, in PETSCII, goes to stdout as ASCII (the letters as
 *     the character set shows them: upper case, or after 0Eh lower and upper case; RETURN
 *     (0Dh) a new line, CLR (93h) a form feed); it keeps A, X and Y;
 *   - 91h (STKEY, which the KERNAL's keyboard scan keeps up to date) reads FFh, no key, and
 *     FFE1h (STOP) clears Z: the STOP key is not pressed. --stop N: it is pressed for the Nth
 *     read of 91h or call of FFE1h (91h reads 7Fh, FFE1h sets Z), and only for that one;
 *   - FFE4h (GETIN): the next byte of --in, as PETSCII, else 0; it changes X and Y;
 *   Any other address from A000h up stops the machine.
 *
 * At the end, on stderr:
 *   m6502sim: returned states=N         (or "illegal opcode XXh at XXXXh", "trap at XXXXh",
 *                                        "brk at XXXXh", "timeout at XXXXh", "waiting for input at XXXXh", "ROM XXXXh: ...")
 *   dump XXXX HEXBYTES                  one line per --dump
 * The exit status is 0 when the program returned (or trapped, with --start), 1 otherwise, 2
 * for a usage error. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "simapi.h"      /* the console, and the functions the playground calls */

#define CONSOLE 0xFFF0
#define EXIT_PC 0x0000

static uint8_t mem[0x10000];
static uint8_t A, X, Y, S, P;
static uint16_t PC;
static unsigned long long cycles;
static int c64, c64_lower, stop_at, stop_calls, brk_runs;

enum { FC = 0x01, FZ = 0x02, FI = 0x04, FD = 0x08, FB = 0x10, FU = 0x20, FV = 0x40, FN = 0x80 };

/* ---- the bus */

static uint8_t rd(uint16_t a)
{
    if (!c64 && a >= CONSOLE && a <= CONSOLE + 2) {
        if (a == CONSOLE) return (uint8_t)con_get();
        if (con_keyboard) return (uint8_t)(a == CONSOLE + 1 ? con_ready() : con_wait());
    }
    if (c64 && a == 0x91) {                     /* STKEY: 7Fh when STOP is pressed */
        stop_calls++;
        return stop_at && stop_calls == stop_at ? 0x7F : 0xFF;
    }
    return mem[a];
}

static void wr(uint16_t a, uint8_t v)
{
    if (!c64 && a == CONSOLE) { con_put(v); return; }
    mem[a] = v;
}

static uint16_t rd16(uint16_t a) { return (uint16_t)(rd(a) | rd((uint16_t)(a + 1)) << 8); }
/* in the zero page, the second byte of a pointer wraps around within it */
static uint16_t rd16zp(uint8_t a) { return (uint16_t)(mem[a] | mem[(uint8_t)(a + 1)] << 8); }

static void push(uint8_t v) { mem[0x100 | S] = v; S--; }
static uint8_t pull(void) { S++; return mem[0x100 | S]; }

static void nz(uint8_t v) { P = (uint8_t)((P & ~(FN | FZ)) | (v & FN) | (v ? 0 : FZ)); }
static void setf(int f, int on) { if (on) P |= (uint8_t)f; else P &= (uint8_t)~f; }

/* ---- addressing: the address of the operand; *x gets 1 when an indexed read crosses a page */

static uint8_t fetch(void) { return rd(PC++); }
static uint16_t fetch16(void) { uint16_t v = rd16(PC); PC += 2; return v; }

static uint16_t a_zp(void) { return fetch(); }
static uint16_t a_zpx(void) { return (uint8_t)(fetch() + X); }
static uint16_t a_zpy(void) { return (uint8_t)(fetch() + Y); }
static uint16_t a_abs(void) { return fetch16(); }
static uint16_t a_abx(int *x) { uint16_t b = fetch16(), a = (uint16_t)(b + X); *x = (a ^ b) >> 8 != 0; return a; }
static uint16_t a_aby(int *x) { uint16_t b = fetch16(), a = (uint16_t)(b + Y); *x = (a ^ b) >> 8 != 0; return a; }
static uint16_t a_izx(void) { return rd16zp((uint8_t)(fetch() + X)); }
static uint16_t a_izy(int *x) { uint16_t b = rd16zp(fetch()), a = (uint16_t)(b + Y); *x = (a ^ b) >> 8 != 0; return a; }

/* ---- the operations */

static void adc(uint8_t m)
{
    unsigned c = P & FC;
    if (P & FD) {                       /* NMOS decimal mode (Bruce Clark's sequences) */
        int al = (A & 0x0F) + (m & 0x0F) + (int)c, s;
        unsigned bin = (unsigned)A + m + c;
        if (al >= 0x0A) al = ((al + 0x06) & 0x0F) + 0x10;
        s = (A & 0xF0) + (m & 0xF0) + al;
        {                               /* N and V from the sum before its high digit is fixed */
            int ss = (int8_t)(A & 0xF0) + (int8_t)(m & 0xF0) + al;
            setf(FN, ss & 0x80);
            setf(FV, ss < -128 || ss > 127);
        }
        setf(FZ, (bin & 0xFF) == 0);    /* Z from the binary sum */
        if (s >= 0xA0) s += 0x60;
        setf(FC, s >= 0x100);
        A = (uint8_t)s;
        return;
    }
    {
        unsigned s = (unsigned)A + m + c;
        setf(FV, ~(A ^ m) & (A ^ s) & 0x80);
        setf(FC, s > 0xFF);
        A = (uint8_t)s;
        nz(A);
    }
}

static void sbc(uint8_t m)
{
    unsigned c = P & FC;
    unsigned d = (unsigned)A - m - (1 - c);
    if (P & FD) {                       /* the flags are the binary subtraction's */
        int al = (A & 0x0F) - (m & 0x0F) + (int)c - 1, s;
        if (al < 0) al = ((al - 0x06) & 0x0F) - 0x10;
        s = (A & 0xF0) - (m & 0xF0) + al;
        if (s < 0) s -= 0x60;
        setf(FV, (A ^ m) & (A ^ d) & 0x80);
        setf(FC, d < 0x100);
        nz((uint8_t)d);
        A = (uint8_t)s;
        return;
    }
    setf(FV, (A ^ m) & (A ^ d) & 0x80);
    setf(FC, d < 0x100);
    A = (uint8_t)d;
    nz(A);
}

static void cmp(uint8_t r, uint8_t m) { unsigned d = (unsigned)r - m; setf(FC, r >= m); nz((uint8_t)d); }

static uint8_t asl(uint8_t v) { setf(FC, v & 0x80); v = (uint8_t)(v << 1); nz(v); return v; }
static uint8_t lsr(uint8_t v) { setf(FC, v & 1); v >>= 1; nz(v); return v; }
static uint8_t rol(uint8_t v) { int c = P & FC; setf(FC, v & 0x80); v = (uint8_t)(v << 1 | c); nz(v); return v; }
static uint8_t ror(uint8_t v) { int c = P & FC; setf(FC, v & 1); v = (uint8_t)(v >> 1 | c << 7); nz(v); return v; }

/* a read-modify-write instruction at address a */
static void rmw(uint16_t a, uint8_t (*f)(uint8_t)) { wr(a, f(rd(a))); }
static uint8_t inc1(uint8_t v) { v++; nz(v); return v; }
static uint8_t dec1(uint8_t v) { v--; nz(v); return v; }

static int trapped;

/* a branch: 2 cycles, 3 when taken, 4 when it crosses a page */
static int branch(int cond)
{
    int8_t d = (int8_t)fetch();
    uint16_t t;
    if (!cond) return 2;
    t = (uint16_t)(PC + d);
    if (t == (uint16_t)(PC - 2)) trapped = 1;
    {
        int n = (t ^ PC) >> 8 ? 4 : 3;
        PC = t;
        return n;
    }
}

/* the ALU group of a read operand */
#define READ_OPS(base, op) \
    case base + 0x09: op(fetch()); n = 2; break;                    /* #imm */ \
    case base + 0x05: op(rd(a_zp())); n = 3; break;                 /* zp */ \
    case base + 0x15: op(rd(a_zpx())); n = 4; break;                /* zp,X */ \
    case base + 0x0D: op(rd(a_abs())); n = 4; break;                /* abs */ \
    case base + 0x1D: op(rd(a_abx(&x))); n = 4 + x; break;          /* abs,X */ \
    case base + 0x19: op(rd(a_aby(&x))); n = 4 + x; break;          /* abs,Y */ \
    case base + 0x01: op(rd(a_izx())); n = 6; break;                /* (zp,X) */ \
    case base + 0x11: op(rd(a_izy(&x))); n = 5 + x; break;          /* (zp),Y */

#define RMW_OPS(base, f) \
    case base + 0x06: rmw(a_zp(), f); n = 5; break; \
    case base + 0x16: rmw(a_zpx(), f); n = 6; break; \
    case base + 0x0E: rmw(a_abs(), f); n = 6; break; \
    case base + 0x1E: rmw(a_abx(&x), f); n = 7; break;

static void op_ora(uint8_t m) { A |= m; nz(A); }
static void op_and(uint8_t m) { A &= m; nz(A); }
static void op_eor(uint8_t m) { A ^= m; nz(A); }
static void op_lda(uint8_t m) { A = m; nz(A); }
static void op_cmp(uint8_t m) { cmp(A, m); }
static void op_bit(uint8_t m) { setf(FZ, !(A & m)); setf(FN, m & 0x80); setf(FV, m & 0x40); }

/* one instruction; returns its cycles, or 0 for an opcode the NMOS 6502 does not document
 * (or BRK) */
static int step(void)
{
    uint16_t at = PC, a;
    uint8_t op = fetch();
    int n = 0, x = 0;
    switch (op) {
    READ_OPS(0x00, op_ora)
    READ_OPS(0x20, op_and)
    READ_OPS(0x40, op_eor)
    READ_OPS(0x60, adc)
    READ_OPS(0xA0, op_lda)
    READ_OPS(0xC0, op_cmp)
    READ_OPS(0xE0, sbc)
    RMW_OPS(0x00, asl)
    RMW_OPS(0x20, rol)
    RMW_OPS(0x40, lsr)
    RMW_OPS(0x60, ror)
    RMW_OPS(0xC0, dec1)
    RMW_OPS(0xE0, inc1)
    case 0x0A: A = asl(A); n = 2; break;
    case 0x2A: A = rol(A); n = 2; break;
    case 0x4A: A = lsr(A); n = 2; break;
    case 0x6A: A = ror(A); n = 2; break;
    /* STA */
    case 0x85: wr(a_zp(), A); n = 3; break;
    case 0x95: wr(a_zpx(), A); n = 4; break;
    case 0x8D: wr(a_abs(), A); n = 4; break;
    case 0x9D: wr(a_abx(&x), A); n = 5; break;
    case 0x99: wr(a_aby(&x), A); n = 5; break;
    case 0x81: wr(a_izx(), A); n = 6; break;
    case 0x91: wr(a_izy(&x), A); n = 6; break;
    /* STX, STY */
    case 0x86: wr(a_zp(), X); n = 3; break;
    case 0x96: wr(a_zpy(), X); n = 4; break;
    case 0x8E: wr(a_abs(), X); n = 4; break;
    case 0x84: wr(a_zp(), Y); n = 3; break;
    case 0x94: wr(a_zpx(), Y); n = 4; break;
    case 0x8C: wr(a_abs(), Y); n = 4; break;
    /* LDX, LDY */
    case 0xA2: X = fetch(); nz(X); n = 2; break;
    case 0xA6: X = rd(a_zp()); nz(X); n = 3; break;
    case 0xB6: X = rd(a_zpy()); nz(X); n = 4; break;
    case 0xAE: X = rd(a_abs()); nz(X); n = 4; break;
    case 0xBE: X = rd(a_aby(&x)); nz(X); n = 4 + x; break;
    case 0xA0: Y = fetch(); nz(Y); n = 2; break;
    case 0xA4: Y = rd(a_zp()); nz(Y); n = 3; break;
    case 0xB4: Y = rd(a_zpx()); nz(Y); n = 4; break;
    case 0xAC: Y = rd(a_abs()); nz(Y); n = 4; break;
    case 0xBC: Y = rd(a_abx(&x)); nz(Y); n = 4 + x; break;
    /* CPX, CPY, BIT */
    case 0xE0: cmp(X, fetch()); n = 2; break;
    case 0xE4: cmp(X, rd(a_zp())); n = 3; break;
    case 0xEC: cmp(X, rd(a_abs())); n = 4; break;
    case 0xC0: cmp(Y, fetch()); n = 2; break;
    case 0xC4: cmp(Y, rd(a_zp())); n = 3; break;
    case 0xCC: cmp(Y, rd(a_abs())); n = 4; break;
    case 0x24: op_bit(rd(a_zp())); n = 3; break;
    case 0x2C: op_bit(rd(a_abs())); n = 4; break;
    /* branches */
    case 0x10: n = branch(!(P & FN)); break;
    case 0x30: n = branch(P & FN); break;
    case 0x50: n = branch(!(P & FV)); break;
    case 0x70: n = branch(P & FV); break;
    case 0x90: n = branch(!(P & FC)); break;
    case 0xB0: n = branch(P & FC); break;
    case 0xD0: n = branch(!(P & FZ)); break;
    case 0xF0: n = branch(P & FZ); break;
    /* jumps, calls, returns */
    case 0x4C: a = fetch16(); if (a == at) trapped = 1; PC = a; n = 3; break;
    case 0x6C: {                        /* JMP (ind): the NMOS 6502 does not carry into the high byte */
        uint16_t p = fetch16();
        a = (uint16_t)(rd(p) | rd((uint16_t)((p & 0xFF00) | ((p + 1) & 0xFF))) << 8);
        if (a == at) trapped = 1;
        PC = a; n = 5; break;
    }
    case 0x20: a = fetch16(); PC--; push((uint8_t)(PC >> 8)); push((uint8_t)PC); PC = a; n = 6; break;
    case 0x60: PC = (uint16_t)(pull() | pull() << 8); PC++; n = 6; break;
    case 0x40: P = (uint8_t)(pull() | FU); P &= (uint8_t)~FB; PC = (uint16_t)(pull() | pull() << 8); n = 6; break;
    /* the stack */
    case 0x48: push(A); n = 3; break;
    case 0x08: push((uint8_t)(P | FB | FU)); n = 3; break;
    case 0x68: A = pull(); nz(A); n = 4; break;
    case 0x28: P = (uint8_t)((pull() | FU) & ~FB); n = 4; break;
    /* the flags */
    case 0x18: P &= (uint8_t)~FC; n = 2; break;
    case 0x38: P |= FC; n = 2; break;
    case 0x58: P &= (uint8_t)~FI; n = 2; break;
    case 0x78: P |= FI; n = 2; break;
    case 0xB8: P &= (uint8_t)~FV; n = 2; break;
    case 0xD8: P &= (uint8_t)~FD; n = 2; break;
    case 0xF8: P |= FD; n = 2; break;
    /* the registers */
    case 0xAA: X = A; nz(X); n = 2; break;
    case 0x8A: A = X; nz(A); n = 2; break;
    case 0xA8: Y = A; nz(Y); n = 2; break;
    case 0x98: A = Y; nz(A); n = 2; break;
    case 0xBA: X = S; nz(X); n = 2; break;
    case 0x9A: S = X; n = 2; break;
    case 0xE8: X++; nz(X); n = 2; break;
    case 0xCA: X--; nz(X); n = 2; break;
    case 0xC8: Y++; nz(Y); n = 2; break;
    case 0x88: Y--; nz(Y); n = 2; break;
    case 0xEA: n = 2; break;
    case 0x00:                          /* BRK: with --start, through the vector at FFFEh */
        if (!brk_runs) { PC = at; return 0; }
        PC++;
        push((uint8_t)(PC >> 8)); push((uint8_t)PC); push((uint8_t)(P | FB | FU));
        P |= FI;
        PC = rd16(0xFFFE);
        n = 7;
        break;
    default:                            /* BRK, and the opcodes MOS does not document */
        PC = at;
        return 0;
    }
    (void)x;
    return n;
}

/* ---- the Commodore 64's KERNAL, stood in for */

static const char *rom_error;

/* a KERNAL routine: 1 if it stood in for it (and returned) */
static int kernal(uint16_t pc)
{
    switch (pc) {
    case 0xFFD2: {                                              /* CHROUT */
        uint8_t c = A;
        if (c == 0x0E) c64_lower = 1;
        else if (c == 0x8E) c64_lower = 0;
        else if (c == 0x0D) con_put('\n');
        else if (c == 0x93) con_put('\f');
        else if (c >= 0x41 && c <= 0x5A) con_put(c64_lower ? c + 0x20 : c);   /* a..z (or A..Z) */
        else if (c >= 0xC1 && c <= 0xDA) con_put(c - 0x80);                   /* A..Z */
        else if (c >= 0x20 && c < 0x41) con_put(c);
        else if (c == 0x5B || c == 0x5D) con_put(c);                          /* [ ] */
        else con_put('?');
        P &= (uint8_t)~FC;
        break;
    }
    case 0xFFE1:                                                /* STOP */
        stop_calls++;
        setf(FZ, stop_at && stop_calls == stop_at);
        break;
    case 0xFFE4: {                                              /* GETIN */
        uint8_t c = (uint8_t)con_get();
        if (c == '\n') c = 0x0D;
        else if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 0x20);
        else if (c >= 'A' && c <= 'Z') c = (uint8_t)(c + 0x80);
        A = c; nz(A);
        X = 0x5A; Y = 0xA5;
        P &= (uint8_t)~FC;
        break;
    }
    default:
        rom_error = "a ROM address that m6502sim does not stand in for";
        return 0;
    }
    PC = (uint16_t)(pull() | pull() << 8);
    PC++;
    cycles += 20;
    return 1;
}

/* ---- running a program */

enum { RETURNED = 1, ILLEGAL, ROM, UNBALANCED, BRK, TRAP, ZERO_PAGE };
static int done;                                /* how it ended; 0: not yet */
static long start = -1;                         /* --start, or the address of a --c64 program */

/* call the program at addr: its return address is EXIT_PC */
static void call(uint16_t addr)
{
    push((uint8_t)((EXIT_PC - 1) >> 8 & 0xFF));
    push((uint8_t)((EXIT_PC - 1) & 0xFF));
    PC = addr;
}

/* run until the program ends, cycle max is reached or the console wants a stop */
static int run(unsigned long long max)
{
    con_stop = 0;
    while (!done && cycles < max && !con_stop) {
        int n;
        if (PC == EXIT_PC && (c64 || start < 0)) { done = RETURNED; break; }
        if (c64 && PC >= 0xA000) {
            if (!kernal(PC)) { done = ROM; break; }
            continue;
        }
        trapped = 0;
        n = step();
        if (!n) { done = mem[PC] == 0x00 ? BRK : ILLEGAL; break; }
        cycles += (unsigned long long)n;
#ifndef SIM_LIBRARY                             /* in the page, an endless loop runs until Stop */
        if (trapped) { done = TRAP; break; }
#endif
    }
    return done == RETURNED ? SIM_RETURNED : done ? SIM_ERROR : con_stop ? con_stop : SIM_SLICE;
}

#ifdef SIM_LIBRARY

int sim_load(const unsigned char *program, int size)
{
    if (size < 0 || size > 0xF000 - 0x0800) return 0;       /* below PAD */
    memcpy(mem + 0x0800, program, (size_t)size);
    S = 0xFF;
    P = FU | FI;
    call(0x0800);
    return 1;
}

int sim_run(double n) { return run(cycles + (unsigned long long)n); }
double sim_cycles(void) { return (double)cycles; }

const char *sim_message(void)
{
    static char msg[48];
    if (done == BRK) snprintf(msg, sizeof msg, "BRK at %04Xh", PC);
    else snprintf(msg, sizeof msg, "illegal opcode %02Xh at %04Xh", mem[PC], PC);
    return msg;
}

#else

static long parse_num(const char *s)
{
    size_t n = strlen(s);
    if (n > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) return strtol(s + 2, NULL, 16);
    if (n > 1 && s[0] == '$') return strtol(s + 1, NULL, 16);
    if (n > 1 && (s[n - 1] == 'h' || s[n - 1] == 'H')) return strtol(s, NULL, 16);
    return strtol(s, NULL, 10);
}

int main(int argc, char **argv)
{
    const char *bin = NULL;
    long org = -1, dumps[32][2];
    unsigned long long max = 4000000000ULL;
    int i, nd = 0, how;
    uint8_t s0 = 0, zp[0x90];
    FILE *f;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--org") && i + 1 < argc) org = parse_num(argv[++i]);
        else if (!strcmp(argv[i], "--start") && i + 1 < argc) start = parse_num(argv[++i]);
        else if (!strcmp(argv[i], "--max") && i + 1 < argc) max = strtoull(argv[++i], NULL, 10);
        else if (con_option(argv[i], argv[i + 1], 0)) i++;
        else if (!strcmp(argv[i], "--stop") && i + 1 < argc) stop_at = (int)parse_num(argv[++i]);
        else if (!strcmp(argv[i], "--c64")) c64 = 1;
        else if (!strcmp(argv[i], "--dump") && i + 2 < argc && nd < 32) {
            dumps[nd][0] = parse_num(argv[++i]);
            dumps[nd][1] = parse_num(argv[++i]);
            nd++;
        }
        else if (argv[i][0] == '-' || bin) bin = NULL, i = argc;
        else bin = argv[i];
    }
    if (org < 0) org = 0x0800;
    if (!bin || org < 0 || org > 0xFFFF || (c64 && start >= 0)) {
        fputs("usage: m6502sim [--org ADDR] [--max N] [--dump ADDR LEN]... [--in TEXT | --keys TEXT] [--start ADDR] prog.bin\n"
              "       m6502sim --c64 [--max N] [--dump ADDR LEN]... [--in TEXT] [--stop N] prog.prg\n", stderr);
        return 2;
    }
    f = fopen(bin, "rb");
    if (!f) { perror(bin); return 2; }
    if (c64) {                                  /* the load address, then BASIC's SYS line */
        int lo = fgetc(f), hi = fgetc(f);
        size_t n;
        long sys = 0;
        const uint8_t *p;
        org = lo | hi << 8;
        if (lo < 0 || hi < 0 || org != 0x0801) { fprintf(stderr, "m6502sim: %s: not a .prg loaded at 0801h states=0\n", bin); return 1; }
        n = fread(mem + org, 1, (size_t)(0x10000 - org), f);
        fclose(f);
        if (org + (long)n > 0xA000) {
            fprintf(stderr, "m6502sim: too-large (the program ends at %04lXh, past A000h, BASIC's ROM) states=0\n", (unsigned long)(org + (long)n));
            return 1;
        }
        for (p = mem + 0x0805; *p == ' '; p++) ;
        if (*p != 0x9E) { fprintf(stderr, "m6502sim: %s: no SYS line states=0\n", bin); return 1; }
        for (p++; *p == ' '; p++) ;
        while (*p >= '0' && *p <= '9') sys = sys * 10 + (*p++ - '0');
        start = sys;
        for (i = 2; i < 0x90; i++) zp[i] = mem[i] = (uint8_t)(0x5A ^ i * 7);
        S = 0xF6 + 2;
    } else {
        size_t n = fread(mem + org, 1, (size_t)(0x10000 - org), f);
        if (n == 0 && ferror(f)) { perror(bin); return 2; }
        fclose(f);
        S = 0xFF;
    }
    P = FU | FI;
    brk_runs = start >= 0 && !c64;
    if (start >= 0 && !c64) PC = (uint16_t)start;
    else {                                      /* called: its return address is EXIT_PC */
        call((uint16_t)(start >= 0 ? start : org));
        s0 = S;
    }
    how = run(max);
    if (done == RETURNED && c64) {
        if (S != (uint8_t)(s0 + 2)) done = UNBALANCED;
        for (i = 2; i < 0x90 && done == RETURNED; i++)
            if (mem[i] != zp[i]) { done = ZERO_PAGE; s0 = (uint8_t)i; }
    }
    fflush(stdout);
    switch (done) {
    case RETURNED: fprintf(stderr, "m6502sim: returned states=%llu\n", cycles); break;
    case ILLEGAL: fprintf(stderr, "m6502sim: illegal opcode %02Xh at %04Xh states=%llu\n", mem[PC], PC, cycles); break;
    case ROM: fprintf(stderr, "m6502sim: ROM %04Xh: %s states=%llu\n", PC, rom_error, cycles); break;
    case UNBALANCED: fprintf(stderr, "m6502sim: unbalanced (returned with S moved) states=%llu\n", cycles); break;
    case BRK: fprintf(stderr, "m6502sim: brk at %04Xh states=%llu\n", PC, cycles); break;
    case TRAP: fprintf(stderr, "m6502sim: trap at %04Xh states=%llu\n", PC, cycles); break;
    case ZERO_PAGE: fprintf(stderr, "m6502sim: unbalanced (BASIC's zero page %02Xh not restored) states=%llu\n", s0, cycles); break;
    default: fprintf(stderr, how == SIM_INPUT ? "m6502sim: waiting for input at %04Xh states=%llu\n" : "m6502sim: timeout at %04Xh states=%llu\n", PC, cycles); break;
    }
    for (i = 0; i < nd; i++) {
        long k;
        fprintf(stderr, "dump %04lX ", (unsigned long)dumps[i][0]);
        for (k = 0; k < dumps[i][1]; k++) fprintf(stderr, "%02X", mem[(dumps[i][0] + k) & 0xFFFF]);
        fputc('\n', stderr);
    }
    return done == RETURNED || (done == TRAP && start >= 0 && !c64) ? 0 : 1;
}

#endif
