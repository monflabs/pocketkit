/* z80xcheck.c - pkforth's Z80 emulator (pkforth/tools/z80sim.c) against the Z80 core of
 * g800 that rt850 uses (Sharp-PC-G850VS/tools/rt850/z80fix.c, g800's z80.c with the CPI fix): random
 * registers and memory, one random instruction, then registers, the documented flags
 * (S Z H P/V N C), memory below 8000h and T-states are compared. Built and run by
 * simcheck.py.
 *
 *   z80xcheck [N]
 *
 * Left out: what g800 does differently from a real Z80, and what pkforth never generates
 * (see KNOWN). Any other difference is printed and the exit status is 1. */
#define main z80sim_main
#include "z80sim.c"
#undef main
#include "z80.h"

/* g800's z80.h declares int8 as plain char, which is unsigned on some systems (ARM Linux):
 * build with -fsigned-char (rtbuild.py and the Makefile do), or this stops the build. */
typedef char int8_must_be_signed[(int8)-1 < 0 ? 1 : -1];

int z80subroutine(Z80stat *s, uint16 a) { (void)s; (void)a; return -1; }
int z80bank(const Z80stat *s, uint16 a) { (void)s; (void)a; return 0; }
void z80log(const Z80stat *s) { (void)s; }
int z80inport(Z80stat *s, uint8 *v, uint16 port) { (void)s; *v = (port & 255) == 1 ? 0 : 0xFF; return 0; }
int z80outport(Z80stat *s, uint16 port, uint8 v) { (void)s; (void)port; (void)v; return 0; }

uint8 memory[65536];            /* g800's core uses this array by name */
static Z80 sim;
static Z80stat g;
static unsigned long long seed = 88172645463325252ULL;
static unsigned rnd(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return (unsigned)seed; }

/* the opcode uses HL, H, L or (HL), so a DD/FD prefix changes it; g800 runs a prefix in
 * front of any other instruction as an 8 T-state NOP */
static int uses_hl(int op)
{
    int x = op >> 6, y = (op >> 3) & 7, r = op & 7, p = y >> 1;
    if (op == 0x76) return 0;
    if (x == 1) return (y >= 4 && y <= 6) || (r >= 4 && r <= 6);
    if (x == 2) return r >= 4 && r <= 6;
    if (x == 0) return (r == 1 && p == 2) || (r == 1 && (y & 1)) || (r == 2 && (y == 4 || y == 5)) || (r == 3 && p == 2)
                       || (r >= 4 && r <= 6 && y >= 4 && y <= 6);
    return op == 0xE1 || op == 0xE3 || op == 0xE5 || op == 0xE9 || op == 0xF9 || op == 0xCB;
}

/* Known differences, where z80sim follows the Z80 documentation and g800 does not (or the
 * two model it differently). Only ADD IX,SP appears in pkforth's code (rt_catch); the
 * program check of simcheck.py allows for it:
 *   RST 11 T (g800 18); EI also runs the next instruction in g800; DAA's H flag; SCF
 *   clears H; RES/SET b,(HL) 15 T (g800 12); RETN/RETI 14 T (g800 20); IN F,(C), IN A,(C)
 *   and OUT (C),0 12 T; LD (nn),HL with ED 20 T (g800 16); LD A,I/R P/V from IFF2;
 *   INI/IND/OUTI/OUTD flags; LDIR and the other repeats run whole in one g800 step;
 *   ADD IX,rr 15 T (g800 10); LD IXH/IXL,n 11 T (g800 12); INC/DEC (IX+d) 23 T (g800 19);
 *   LD IXH,IXH and the like; DD CB with a copy to a register. */
static int known(const uint8_t *c)
{
    int op = c[0];
    if ((op & 0xC7) == 0xC7 || op == 0xFB || op == 0x27 || op == 0x37) return 1;
    if (op == 0xCB) return (c[1] & 0x87) == 0x86 && c[1] >= 0x80;
    if (op == 0xED) {
        int e = c[1];
        if ((e & 0xC7) == 0x45 || e == 0x57 || e == 0x5F || e == 0x70 || e == 0x71 || e == 0x78 || e == 0x63) return 1;
        if (e >= 0xA0 && e <= 0xBF && (e & 7) <= 3 && (e >= 0xB0 || (e & 3) >= 2)) return 1;
        return 0;
    }
    if (op == 0xDD || op == 0xFD) {
        int d = c[1];
        if (!uses_hl(d) || d == 0x64 || d == 0x65 || d == 0x6C || d == 0x6D) return 1;
        if (d == 0x09 || d == 0x19 || d == 0x29 || d == 0x39 || d == 0x26 || d == 0x2E || d == 0x34 || d == 0x35) return 1;
        if (d == 0xCB && (c[3] & 7) != 6) return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    long n = argc > 1 ? atol(argv[1]) : 300000, k, tested = 0, bad = 0;
    int i;
#ifdef _WIN32
    if (!freopen("NUL", "w", stdout)) return 2;
#else
    if (!freopen("/dev/null", "w", stdout)) return 2;
#endif
    tables();
    z80init(&g);
    g.m = memory;
    g.i.emulate_subroutine = 0;
    g.i.stack_under = 0xFFFF;
    for (k = 0; k < n; k++) {
        uint16 pc = (uint16)(0x1000 + rnd() % 0x6000);
        uint8 code[4];
        for (i = 0; i < 65536; i += 4) { unsigned r = rnd(); memcpy(sim.m + i, &r, 4); }
        for (i = 0; i < 4; i++) code[i] = (uint8_t)rnd();
        if (k % 4 == 1) code[0] = 0xCB; else if (k % 4 == 2) code[0] = 0xED; else if (k % 4 == 3) code[0] = (rnd() & 1) ? 0xDD : 0xFD;
        if ((code[0] == 0xDD || code[0] == 0xFD) && (rnd() % 8) == 0) code[1] = 0xCB;
        if (code[0] == 0x76 || ((code[0] == 0xDD || code[0] == 0xFD) && (code[1] == 0x76 || code[1] == 0xDD || code[1] == 0xFD || code[1] == 0xED)))
            continue;
        if (known(code)) continue;
        tested++;
        memcpy(sim.m + pc, code, 4);
        sim.a = (uint8_t)rnd(); sim.f = (uint8_t)rnd();
        sim.bc = (uint16_t)rnd(); sim.de = (uint16_t)rnd(); sim.hl = (uint16_t)rnd();
        sim.ix = (uint16_t)rnd(); sim.iy = (uint16_t)rnd(); sim.sp = (uint16_t)rnd();
        sim.af2 = (uint16_t)rnd(); sim.bc2 = (uint16_t)rnd(); sim.de2 = (uint16_t)rnd(); sim.hl2 = (uint16_t)rnd();
        sim.pc = pc; sim.t = 0; sim.halted = 0; sim.i = (uint8_t)rnd(); sim.iff1 = sim.iff2 = 0;
        memcpy(memory, sim.m, 65536);
        g.r16.af = (uint16)(sim.a << 8 | sim.f); g.r16.bc = sim.bc; g.r16.de = sim.de; g.r16.hl = sim.hl;
        g.r16.ix = sim.ix; g.r16.iy = sim.iy; g.r16.sp = sim.sp; g.r16.pc = sim.pc;
        g.r16.af_d = sim.af2; g.r16.bc_d = sim.bc2; g.r16.de_d = sim.de2; g.r16.hl_d = sim.hl2;
        g.r.i = sim.i; g.r.iff = 0; g.r.halt = 0;
        step(&sim);
        g.i.states = 1;
        z80exec(&g);
        {
            int gt = 1 - g.i.states;
            uint16 gaf = g.r16.af;
            /* g800 treats 8000h-FFFFh as ROM: memory is compared below 8000h */
            int diff = (gaf >> 8) != sim.a || ((gaf ^ sim.f) & 0xD7) || g.r16.bc != sim.bc || g.r16.de != sim.de
                || g.r16.hl != sim.hl || g.r16.ix != sim.ix || g.r16.iy != sim.iy || g.r16.sp != sim.sp
                || g.r16.pc != sim.pc || g.r16.af_d != sim.af2 || g.r16.bc_d != sim.bc2 || g.r16.de_d != sim.de2
                || g.r16.hl_d != sim.hl2 || gt != (int)sim.t || memcmp(memory, sim.m, 0x8000);
            if (diff && bad++ < 20)
                fprintf(stderr, "%02X %02X %02X %02X: z80sim A=%02X F=%02X BC=%04X DE=%04X HL=%04X IX=%04X IY=%04X SP=%04X PC=%04X t=%d\n"
                        "                g800 A=%02X F=%02X BC=%04X DE=%04X HL=%04X IX=%04X IY=%04X SP=%04X PC=%04X t=%d%s\n",
                        code[0], code[1], code[2], code[3], sim.a, sim.f, sim.bc, sim.de, sim.hl, sim.ix, sim.iy, sim.sp,
                        sim.pc, (int)sim.t, gaf >> 8, gaf & 255, g.r16.bc, g.r16.de, g.r16.hl, g.r16.ix, g.r16.iy,
                        g.r16.sp, g.r16.pc, gt, memcmp(memory, sim.m, 0x8000) ? " (memory differs)" : "");
        }
    }
    fprintf(stderr, "%ld random instructions compared, %ld differ\n", tested, bad);
    return bad ? 1 : 0;
}
