/* m6809xcheck.cpp - pkforth's 6809 (tools/m6809core.h) against MAME's: random registers and
 * memory, one random instruction, then the registers, the flags, the memory written and the
 * cycles are compared. Built and run by m6809check.py, which makes mame_6809.hxx.
 *
 *   m6809xcheck [N] [SEED]
 *
 * Left out: the instructions that m6809core.h refuses (undocumented ones and postbytes,
 * interrupts, SYNC, CWAI, SWI), whose number is printed, and the two flags that Motorola
 * leaves undefined, V after DAA (and H after a subtraction, which both leave alone). */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- the memory of each, and what was written */
static uint8_t mem0[0x10000], mem1[0x10000];
static uint16_t written[64];
static int nwritten;
static void put(uint8_t *m, uint16_t a, uint8_t v) { m[a] = v; if (nwritten < 64) written[nwritten++] = a; }
static uint8_t m9_rd(uint16_t a) { return mem0[a]; }
static void m9_wr(uint16_t a, uint8_t v) { put(mem0, a, v); }
#include "m6809core.h"

/* ---- what MAME's class needs of MAME */
#define ATTR_FORCE_INLINE
#define UNEXPECTED(x) (x)
#define BIT(x, n) ((x) >> (n) & 1)
#define ASSERT_LINE 1
#define CLEAR_LINE 0
#define INPUT_LINE_NMI 0
#define M6809_FIRQ_LINE 1
#define M6809_IRQ_LINE 0
#define debugger_instruction_hook(x) ((void)0)
#define debugger_exception_hook(x) ((void)0)
#define debugger_wait_hook() ((void)0)
#define standard_irq_callback(a, b) ((void)0)
#define fatalerror(s) (puts(s), exit(2))
#define logerror(...) ((void)0)
#if (defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
union PAIR16 { struct { uint8_t h, l; } b; uint16_t w; };
#else
#define LSB_FIRST
union PAIR16 { struct { uint8_t l, h; } b; uint16_t w; };
#endif

struct Memory {
    uint8_t read(uint16_t a) { return mem1[a]; }
    uint8_t read_opcode(uint16_t a) { return mem1[a]; }
    uint8_t read_opcode_arg(uint16_t a) { return mem1[a]; }
    void write(uint16_t a, uint8_t v) { put(mem1, a, v); }
};

struct Shim {
    Memory memory, *m_mintf;
    struct { bool isunset() { return true; } uint8_t operator()(int) { return 0; } } m_vector_read_func;
    void m_lic_func(int) {}
    void m_syncack_write_func(int) {}
};

#include "mame_6809.hxx"
void m6809_base_device::log_illegal() {}

/* ---- */
static unsigned long long seed = 88172645463325252ULL;
static unsigned rnd(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return (unsigned)(seed >> 8); }

static m6809_base_device mame;

int main(int argc, char **argv)
{
    long n = argc > 1 ? atol(argv[1]) : 1000000, k, tested = 0, bad = 0, refused = 0;
    int i;
    if (argc > 2) seed ^= (unsigned long long)atoll(argv[2]) * 2654435761ULL;
    for (i = 0; i < 0x10000; i++) mem0[i] = mem1[i] = (uint8_t)rnd();
    mame.m_mintf = &mame.memory;
    for (k = 0; k < n; k++) {
        uint16_t pc = (uint16_t)rnd();
        M9 was;
        int cycles, mcycles, diff;
        uint8_t code[5], old[5];
        for (i = 0; i < 5; i++) {
            old[i] = mem0[(uint16_t)(pc + i)];
            code[i] = (uint8_t)rnd();
        }
        if (k % 8 == 1) code[0] = (uint8_t)(0x10 | (rnd() & 1));
        for (i = 0; i < 5; i++) mem0[(uint16_t)(pc + i)] = mem1[(uint16_t)(pc + i)] = code[i];
        m9.a = (uint8_t)rnd(); m9.b = (uint8_t)rnd(); m9.dp = (uint8_t)rnd(); m9.cc = (uint8_t)rnd();
        m9.x = (uint16_t)rnd(); m9.y = (uint16_t)rnd(); m9.u = (uint16_t)rnd(); m9.s = (uint16_t)rnd();
        if (k % 16 == 3) m9.b = m9.a = (uint8_t)(rnd() & 1 ? 0 : 0x80);
        if (k % 16 == 5) m9.x = m9.y = (uint16_t)(rnd() & 3);
        m9.pc = pc;
        was = m9;
        nwritten = 0;
        cycles = m9_step();
        if (!cycles) refused++;
        else {
            mame.m_q.r.a = was.a; mame.m_q.r.b = was.b; mame.m_dp = was.dp; mame.m_cc = was.cc;
            mame.m_x.w = was.x; mame.m_y.w = was.y; mame.m_u.w = was.u; mame.m_s.w = was.s; mame.m_pc.w = was.pc;
            mame.m_nmi_line = mame.m_nmi_asserted = mame.m_firq_line = mame.m_irq_line = mame.m_free_run = false;
            mame.m_state = 0;                   /* MAIN */
            mame.m_icount = 1000;               /* more than an instruction, which returns at its end */
            mame.execute_one();
            while (mame.m_state) mame.execute_one();    /* its parts */
            mcycles = 1000 - mame.m_icount;
            tested++;
            diff = m9.a != mame.m_q.r.a || m9.b != mame.m_q.r.b || m9.dp != mame.m_dp || m9.x != mame.m_x.w || m9.y != mame.m_y.w
                || m9.u != mame.m_u.w || m9.s != mame.m_s.w || m9.pc != mame.m_pc.w || cycles != mcycles
                || ((m9.cc ^ mame.m_cc) & (code[0] == 0x19 ? ~M9_V : 0xFF));
            for (i = 0; i < nwritten; i++) if (mem0[written[i]] != mem1[written[i]]) diff = 1;
            if (diff && bad++ < 20)
                printf("%02X %02X %02X %02X %02X:\n"
                       "  m6809core A=%02X B=%02X CC=%02X DP=%02X X=%04X Y=%04X U=%04X S=%04X PC=%04X cycles %d\n"
                       "  MAME      A=%02X B=%02X CC=%02X DP=%02X X=%04X Y=%04X U=%04X S=%04X PC=%04X cycles %d\n",
                       code[0], code[1], code[2], code[3], code[4], m9.a, m9.b, m9.cc, m9.dp, m9.x, m9.y, m9.u, m9.s, m9.pc, cycles,
                       mame.m_q.r.a, mame.m_q.r.b, mame.m_cc, mame.m_dp, mame.m_x.w, mame.m_y.w, mame.m_u.w, mame.m_s.w, mame.m_pc.w, mcycles);
        }
        for (i = 0; i < nwritten; i++) mem1[written[i]] = mem0[written[i]];
        for (i = 0; i < 5; i++) mem0[(uint16_t)(pc + i)] = mem1[(uint16_t)(pc + i)] = old[i];
    }
    printf("m6809check: %ld random instructions as MAME runs them, cycles included, %ld differ (%ld undocumented ones not compared)\n", tested, bad, refused);
    return bad ? 1 : 0;
}
