/* ez80xcheck.c - pkforth's eZ80 emulator (tools/ez80sim.c) against CEmu's eZ80 core
 * (core/cpu.c, run alone by cemu_shim.c): random registers and memory, one random
 * instruction in ADL mode, then the registers, the documented flags (S Z H P/V N C) and the
 * memory the instruction wrote are compared. Built and run by ez80check.py.
 *
 *   ez80xcheck [N] [SEED]
 *
 * Left out: what ez80sim does not model (see skip()). Any other difference is printed and
 * the exit status is 1. The cycles are counted apart: CEmu's depend on the TI-84 Plus CE's
 * memory (wait states), which a plain machine does not have, so they are reported, not
 * compared. */
#include <stdio.h>
#include <stdint.h>

static void note_write(uint32_t a);
#define EZ80SIM_ON_WRITE(a) note_write(a)
#define main ez80sim_main
#include "ez80sim.c"
#undef main
#include "cemu_shim.h"

static uint32_t sim_writes[CEMU_MAXWRITES];
static int sim_nwrites;
static void note_write(uint32_t a) { if (sim_nwrites < CEMU_MAXWRITES) sim_writes[sim_nwrites++] = a; }

static unsigned long long seed = 88172645463325252ULL;
static unsigned rnd(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return (unsigned)seed; }
static uint32_t rnd24(void) { return rnd() & M24; }

/* The ED opcodes that ez80sim runs (its op_ed()): the eZ80's that pkforth uses (LD rr,(HL)
 * and LD (HL),rr, LEA, PEA, MLT), and the Z80's that the eZ80 keeps: SBC/ADC HL,rr, LD
 * (nn),rr and LD rr,(nn), NEG, RRD, RLD, LDI LDD LDIR LDDR CPI CPD CPIR CPDR. It runs the
 * others as a NOP, or as something else (TST and TSTIO as NEG). */
static int ed_modelled(int e)
{
    static const uint8_t own[] = { 0x07, 0x17, 0x27, 0x37, 0x31, 0x0F, 0x1F, 0x2F, 0x3F, 0x3E,
        0x02, 0x03, 0x12, 0x13, 0x22, 0x23, 0x32, 0x33, 0x54, 0x55, 0x65, 0x66, 0x4C, 0x5C, 0x6C, 0x7C,
        0x44, 0x67, 0x6F, 0xA0, 0xA1, 0xA8, 0xA9, 0xB0, 0xB1, 0xB8, 0xB9 };
    size_t i;
    for (i = 0; i < sizeof own; i++) if (own[i] == e) return 1;
    return (e >> 6) == 1 && ((e & 7) == 2 || (e & 7) == 3);
}

/* Instructions left out of the comparison:
 *   - HALT, and two prefixes in a row (CEmu traps them, ez80sim takes the last);
 *   - the suffixes .SIS .LIS .LIL (40h 49h 5Bh), which ez80sim runs as LD r,r, and .SIL
 *     (52h) but on ADD, ADC and SBC HL,rr with rr not SP, which it runs (the others stop
 *     it: with the suffix, SP is SPS, the Z80 mode's stack pointer, not modelled);
 *   - interrupts and their modes, and I/O: EI DI IM RETI RETN, IN OUT and the eZ80's IN0
 *     OUT0 TST TSTIO OTIM...: ez80sim models no interrupt and only port 1, and pkforth
 *     uses none of them but OUT (1),A on the plain eZ80;
 *   - the ED opcodes that ez80sim does not run (ed_modelled()): among them LD A,I, LD A,R,
 *     LD I,A and LD R,A, as the R register is not compared. */
static int skip(const uint8_t *c)
{
    int op = c[0], k = 0;
    if (op == 0xDD || op == 0xFD) { k = 1; op = c[1]; if (op == 0xDD || op == 0xFD || op == 0xED) return 1; }
    if (op == 0x52 && !k) {                     /* .SIL: only ADD/ADC/SBC HL,rr */
        if ((c[1] & 0xCF) == 0x09) return c[1] == 0x39;            /* not SP: SPS is not modelled */
        return !(c[1] == 0xED && (c[2] & 0xC7) == 0x42 && (c[2] & 0x30) != 0x30);
    }
    if (op == 0x76 || op == 0x40 || op == 0x49 || op == 0x52 || op == 0x5B) return 1;
    if (op == 0xF3 || op == 0xFB || op == 0xD3 || op == 0xDB) return 1;
    if (op == 0xED && !ed_modelled(c[k + 1])) return 1;
    return 0;
}

/* the instruction is a block repeat (LDIR LDDR CPIR CPDR): BC is made small */
static int repeats(const uint8_t *c) { return c[0] == 0xED && (c[1] == 0xB0 || c[1] == 0xB8 || c[1] == 0xB1 || c[1] == 0xB9); }

int main(int argc, char **argv)
{
    long n = argc > 1 ? atol(argv[1]) : 200000, k, tested = 0, bad = 0, trapped = 0, tdiff = 0;
    static CPU sim;
    int i;
    if (argc > 2) seed ^= (unsigned long long)atoll(argv[2]) * 2654435761ULL;
#ifdef _WIN32
    if (!freopen("NUL", "w", stdout)) return 2;
#else
    if (!freopen("/dev/null", "w", stdout)) return 2;
#endif
    tables();
    cemu_init();
    sim.m = malloc(MEMSIZE);
    if (!sim.m) return 2;
    for (i = 0; i < (int)MEMSIZE; i += 4) { unsigned r = rnd(); memcpy(cemu_mem + i, &r, 4); }
    memcpy(sim.m, cemu_mem, MEMSIZE);
    for (k = 0; k < n; k++) {
        uint8_t code[5];
        uint32_t pc = 0x000100 + rnd() % 0xFFFE00;
        uint64_t ccycles;
        XRegs x;
        int trap, diff, mdiff = 0, w;
        for (i = 0; i < 5; i++) code[i] = (uint8_t)rnd();
        if (k % 4 == 1) code[0] = 0xCB;
        else if (k % 4 == 2) code[0] = 0xED;
        else if (k % 4 == 3) { code[0] = (rnd() & 1) ? 0xDD : 0xFD; if ((rnd() % 8) == 0) code[1] = 0xCB; }
        if (k % 32 == 4) {                      /* .SIL ADD HL,rr / ADC HL,rr / SBC HL,rr */
            code[0] = 0x52;
            if (rnd() & 1) code[1] = (uint8_t)(0x09 | (rnd() & 3) << 4);
            else { code[1] = 0xED; code[2] = (uint8_t)(0x42 | (rnd() & 3) << 4 | (rnd() & 1) << 3); }
        }
        if (skip(code)) continue;
        for (i = 0; i < 5; i++) cemu_mem[pc + i] = sim.m[pc + i] = code[i];
        x.a = (uint8_t)rnd(); x.f = (uint8_t)rnd(); x.i = (uint8_t)rnd();
        x.bc = repeats(code) ? rnd() % 64 : rnd24(); x.de = rnd24(); x.hl = rnd24();
        x.ix = rnd24(); x.iy = rnd24(); x.sp = rnd24(); x.pc = pc;
        x.af2 = rnd() & 0xFFFF; x.bc2 = rnd24(); x.de2 = rnd24(); x.hl2 = rnd24();
        sim.a = x.a; sim.f = x.f; sim.i = x.i;
        sim.bc = x.bc; sim.de = x.de; sim.hl = x.hl; sim.ix = x.ix; sim.iy = x.iy; sim.sp = x.sp; sim.pc = x.pc;
        sim.af2 = x.af2; sim.bc2 = x.bc2; sim.de2 = x.de2; sim.hl2 = x.hl2;
        sim.t = 0; sim.halted = 0; sim.iff1 = sim.iff2 = 0; con_n = con_at = 0;
        sim_nwrites = 0;
        trap = cemu_step(&x, &ccycles);
        if (trap) {                             /* an opcode the eZ80 does not have */
            trapped++;
            for (i = 0; i < cemu_nwrites; i++) cemu_mem[cemu_writes[i]] = sim.m[cemu_writes[i]];
            continue;
        }
        {   /* ez80sim to the end of the instruction: a block repeat steps back to it */
            int guard = 0;
            do step(&sim); while (repeats(code) && sim.pc == pc && !sim.halted && ++guard < 100000);
        }
        tested++;
        for (i = 0; i < cemu_nwrites && !mdiff; i++) if (cemu_mem[cemu_writes[i]] != sim.m[cemu_writes[i]]) mdiff = 1;
        for (i = 0; i < sim_nwrites && !mdiff; i++) if (cemu_mem[sim_writes[i]] != sim.m[sim_writes[i]]) mdiff = 1;
        diff = x.a != sim.a || ((x.f ^ sim.f) & 0xD7) || x.bc != sim.bc || x.de != sim.de || x.hl != sim.hl
            || x.ix != sim.ix || x.iy != sim.iy || x.sp != sim.sp || x.pc != sim.pc || x.af2 != ((uint32_t)sim.af2 & 0xFFFF)
            || x.bc2 != sim.bc2 || x.de2 != sim.de2 || x.hl2 != sim.hl2 || mdiff;
        if (ccycles != sim.t) tdiff++;
        if (diff && bad++ < 20)
            fprintf(stderr, "%02X %02X %02X %02X %02X:\n"
                    "  ez80sim A=%02X F=%02X BC=%06X DE=%06X HL=%06X IX=%06X IY=%06X SP=%06X PC=%06X\n"
                    "  CEmu    A=%02X F=%02X BC=%06X DE=%06X HL=%06X IX=%06X IY=%06X SP=%06X PC=%06X%s\n",
                    code[0], code[1], code[2], code[3], code[4],
                    sim.a, sim.f, sim.bc, sim.de, sim.hl, sim.ix, sim.iy, sim.sp, sim.pc,
                    x.a, x.f, x.bc, x.de, x.hl, x.ix, x.iy, x.sp, x.pc, mdiff ? " (memory differs)" : "");
        /* the same memory again for the next instruction */
        for (w = 0; w < cemu_nwrites; w++) sim.m[cemu_writes[w]] = cemu_mem[cemu_writes[w]];
        for (w = 0; w < sim_nwrites; w++) sim.m[sim_writes[w]] = cemu_mem[sim_writes[w]];
    }
    fprintf(stderr, "%ld random instructions compared, %ld differ (%ld trapped by CEmu, not compared; cycles differ in %ld)\n",
            tested, bad, trapped, tdiff);
    return bad ? 1 : 0;
}
