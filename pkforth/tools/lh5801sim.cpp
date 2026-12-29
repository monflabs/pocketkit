/* lh5801sim.cpp - a plain LH5801 machine (the Sharp PC-1500's processor), to run pkforth's
 * code for the LH5801 (--target lh5801) without a PC-1500: 64 KB of RAM (ME0), 64 KB more as
 * ME1, and a console byte at F001h in ME1. The processor is MAME's LH5801 core, its
 * instruction table tools/ext/mame-lh5801/5801tbl.hxx (Peter Trauner, BSD-3-Clause), compiled
 * unchanged inside the few MAME classes it needs, defined here. C++, standard library only.
 *
 *   lh5801sim [options] prog.bin
 *     --org ADDR       load and start address (default 0100h; 0x.., ..h or decimal)
 *     --max N          stop after N cycles (default 4000000000)
 *     --dump ADDR LEN  after the run, print LEN bytes of ME0 from ADDR (repeatable)
 *     --in TEXT        console input: a read of F001h (ME1) returns its bytes, then 0
 *     --keys TEXT     the same for a program compiled with --playground, which can wait for a
 *                      key: F002h is 1 if a byte is left, else 0; F003h the same, and ends the
 *                      run if there is none. <N> is the byte N
 *     --pc1500         a PC-1500 program (--target pc1500): see below
 *
 * Memory starts as zeros. The program is called like a subroutine (SJP): its return
 * address, 0000h, is on a stack below it (S = ORG - 1), so its final RTN reaches 0000h and
 * stops the machine. A byte written to F001h in ME1 (STA #(0F001h)) goes to stdout. There
 * are no interrupts. An illegal opcode stops the machine.
 *
 * Time is counted in the LH5801's cycles, as MAME counts them.
 *
 * --pc1500 runs a PC-1500 program as BASIC's CALL would, with stand-ins for the ROM routines
 * it calls (their addresses and what they change are those of Jeff Birt's disassembly of the
 * PC-1500's ROM), so that pkforth's code is tested, not the ROM:
 *   - the program must end below 7000h, where the PC-1500's own RAM starts (the display
 *     buffer, the CPU stack, the system variables);
 *   - the program starts at its address (default 40C5h) with S = 784Dh, in the CPU stack of
 *     the PC-1500 (7800h-784Fh), and must return with S as it was;
 *   - ED4Dh (CHAR_OUT): the character in A goes to column CURSOR_PTR / 6 (CURSOR_PTR at
 *     7875h) of a line of 26, and CURSOR_PTR goes up by 6; past the end of the line, the
 *     machine stops. It changes A, X and U;
 *   - EE71h (LCD_CLR): clears the line; it changes A and U;
 *   - E243h (WAIT_4_KB): the line, as it is, goes to stdout, and A gets the code of ENTER
 *     (0Dh); it changes X, Y and U;
 *   - at the end, a line that was not shown that way goes to stdout too.
 *   Any other address from E000h up stops the machine.
 *
 * --pc1500 --rom FILE runs it with the PC-1500's own ROM instead (16 KB, C000h-FFFFh; Sharp's
 * firmware, not in this repository), as a person would. The ROM starts from its RESET, with RAM
 * from 4000h to 6FFFh (--ram ADDR: to ADDR), and finds keys typed at its prompt:
 *     NEW0
 *     NEW &XXXX     in PRO mode, XXXX being the end of the program: BASIC's memory above it
 *     CALL &40C5    in RUN mode, once the program is in memory
 *   The ROM does everything, but for the wait for a key (E243h), since there is no keyboard: at
 *   the prompt it gives the next key typed; in the program, ENTER, and the characters that the
 *   program gave to ED4Dh since it last cleared the display go to stdout as a line.
 *     --type TEXT    lines typed at the prompt (each ends with a newline) in the place of CALL:
 *                    BASIC, to compare with it (--dump shows its variables); prog.bin may be -,
 *                    for no program
 *   The time is that of the program only, from its first instruction to its return. "not-called"
 *   means that BASIC never reached it.
 *
 * At the end, on stderr:
 *   lh5801sim: returned states=N       (or "illegal opcode at XXXXh", "timeout at XXXXh",
 *                                        "waiting for input at XXXXh",
 *                                        "ROM XXXXh: ...")
 *   dump XXXX HEXBYTES                 one line per --dump
 * The exit status is 0 when the program returned, 1 otherwise, 2 for a usage error.
 */
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include "simapi.h"      /* the console, and the functions the playground calls */

/* ---- what 5801tbl.hxx needs of MAME */

#define BIT(x, n) (((x) >> (n)) & 1)

union PAIR {                                    /* MAME's PAIR, on a host that stores the low byte first */
    struct { uint8_t l, h, h2, h3; } b;
    struct { uint16_t l, h; } w;
    uint32_t d;
};

static uint8_t me0[0x10000], me1[0x10000];
static int rom_on;                              /* --rom: what is there on a PC-1500 */
static int ram_end = 0x7000;

/* a PC-1500's ME0: 2 no memory, 1 ROM, 0 RAM */
static int kind(int a) { return a >= 0xC000 ? 1 : a < 0x4000 || (a >= ram_end && a < 0x7600) || a >= 0x8000 ? 2 : 0; }
#define CONSOLE 0xF001

class address_space {
public:
    int one;                                    /* 1: ME1 */
    uint8_t read_byte(int a)
    {
        a &= 0xFFFF;
        if (one && a == CONSOLE) return (uint8_t)con_get();
        if (one && con_keyboard && a == CONSOLE + 1) return (uint8_t)con_ready();
        if (one && con_keyboard && a == CONSOLE + 2) return (uint8_t)con_wait();
        if (rom_on && !one && kind(a) == 2) return 0xFF;
        return one ? me1[a] : me0[a];
    }
    void write_byte(int a, uint8_t v)
    {
        a &= 0xFFFF;
        if (one && a == CONSOLE) { con_put(v); return; }
        if (rom_on && !one && kind(a)) return;
        (one ? me1 : me0)[a] = v;
    }
};

class memory_access {
public:
    address_space s;
    uint8_t read_byte(int a) { return s.read_byte(a); }
    void write_byte(int a, uint8_t v) { s.write_byte(a, v); }
    address_space &space() { return s; }
};

struct in_func { uint8_t operator()() { return rom_on ? 0xFF : 0; } };   /* no key down */

class lh5801_cpu_device {
public:
    memory_access m_cache, m_program, m_io;
    in_func m_in_func;
    PAIR m_s, m_p, m_u, m_x, m_y;
    int m_tm;
    uint8_t m_t, m_a;
    int m_bf, m_dp, m_pu, m_pv;
    int m_icount;
    int illegal;

    void logerror(const char *, ...) { illegal = 1; }

    void lh5801_instruction_fd();
    void lh5801_instruction();
    uint8_t lh5801_add_generic(int left, int right, int carry);
    uint16_t lh5801_readop_word();
    void lh5801_adc(uint8_t data);
    void lh5801_add_mem(address_space &space, int addr, uint8_t data);
    void lh5801_adr(PAIR *reg);
    void lh5801_sbc(uint8_t data);
    void lh5801_cpa(uint8_t a, uint8_t b);
    uint8_t lh5801_decimaladd_generic(int left, int right, int carry);
    void lh5801_dca(uint8_t data);
    void lh5801_dcs(uint8_t data);
    void lh5801_and(uint8_t data);
    void lh5801_and_mem(address_space &space, int addr, uint8_t data);
    void lh5801_bit(uint8_t a, uint8_t b);
    void lh5801_eor(uint8_t data);
    void lh5801_ora(uint8_t data);
    void lh5801_ora_mem(address_space &space, int addr, uint8_t data);
    void lh5801_lda(uint8_t data);
    void lh5801_lde(PAIR *reg);
    void lh5801_sde(PAIR *reg);
    void lh5801_lin(PAIR *reg);
    void lh5801_sin(PAIR *reg);
    void lh5801_dec(uint8_t *adr);
    void lh5801_inc(uint8_t *adr);
    void lh5801_pop();
    void lh5801_pop_word(PAIR *reg);
    void lh5801_rtn();
    void lh5801_rti();
    void lh5801_push(uint8_t data);
    void lh5801_push_word(uint16_t data);
    void lh5801_jmp(uint16_t adr);
    void lh5801_branch_plus(int taken);
    void lh5801_branch_minus(int taken);
    void lh5801_lop();
    void lh5801_sjp();
    void lh5801_vector(int taken, int nr);
    void lh5801_aex();
    void lh5801_drl(address_space &space, int adr);
    void lh5801_drr(address_space &space, int adr);
    void lh5801_rol();
    void lh5801_ror();
    void lh5801_shl();
    void lh5801_shr();
    void lh5801_am(int value);
    void lh5801_ita();
};

/* the register names and flags of MAME's lh5801.cpp */
#define P m_p.w.l
#define S m_s.w.l
#define U m_u.w.l
#define UL m_u.b.l
#define UH m_u.b.h
#define X m_x.w.l
#define XL m_x.b.l
#define XH m_x.b.h
#define Y m_y.w.l
#define YL m_y.b.l
#define YH m_y.b.h
#define C 0x01
#define IE 0x02
#define Z 0x04
#define V 0x08
#define H 0x10

#include "5801tbl.hxx"

#undef P
#undef S
#undef U
#undef X
#undef Y
#undef C
#undef V
#undef H
#undef Z

/* ---- the machine */

#define EXIT_PC 0x0000
static lh5801_cpu_device cpu;
static int pc1500, lcd_shown;
static char lcd[27];
static const char *rom_error;

static void lcd_out(void)
{
    int n = 26;
    while (n > 0 && lcd[n - 1] == ' ') n--;
    fwrite(lcd, 1, (size_t)n, stdout);
    putchar('\n');
    lcd_shown = 1;
}

/* a PC-1500 ROM routine: returns 1 if it stood in for it (and returned) */
static int rom_call(unsigned pc)
{
    switch (pc) {
    case 0xED4D: {                                              /* CHAR_OUT */
        unsigned col = me0[0x7875];
        if (col % 6 || col / 6 >= 26) { rom_error = "CHAR_OUT past the end of the line"; return 0; }
        lcd[col / 6] = cpu.m_a >= 32 && cpu.m_a < 127 ? (char)cpu.m_a : '?';
        me0[0x7875] = (uint8_t)(col < 150 ? col + 6 : 0);    /* as the ROM */
        lcd_shown = 0;
        cpu.m_a = 0xA5; cpu.m_x.w.l = 0x5A5A; cpu.m_u.w.l = 0x5A5A;
        break;
    }
    case 0xEE71:                                                /* LCD_CLR */
        memset(lcd, ' ', 26);
        lcd_shown = 1;
        cpu.m_a = 0; cpu.m_u.w.l = 0x77FF;
        break;
    case 0xE243:                                                /* WAIT_4_KB */
        lcd_out();
        cpu.m_a = 0x0D; cpu.m_x.w.l = 0x5A5A; cpu.m_y.w.l = 0x5A5A; cpu.m_u.w.l = 0x5A5A;
        break;
    default:
        rom_error = "a ROM address that lh5801sim does not stand in for";
        return 0;
    }
    cpu.lh5801_rtn();
    cpu.m_icount -= 11;
    return 1;
}

/* ---- with the PC-1500's ROM */

static uint8_t program[0x10000];
static size_t program_size;
static unsigned program_org;
static const char *typed;               /* what is still to be typed at the prompt; LOAD: the program comes */
#define LOAD '\001'
static int in_program, called;
static unsigned back_pc, back_s;
static unsigned long long t0, t_program;

/* before the instruction at pc: 1 if it is done, -1 if there is nothing more to type */
static int rom_step(unsigned pc, unsigned long long now)
{
    if (pc == 0xD9CE && me0[pc] == 0x72) {      /* STR$ starts on a byte of data, DEC VL, not in Sharp's manual */
        cpu.m_p.w.l++;
        cpu.m_icount -= 5;
        return 1;
    }
    if (in_program && pc == back_pc && cpu.m_s.w.l == back_s) { in_program = 0; t_program += now - t0; }
    if (!in_program && program_size && pc == program_org) {
        in_program = called = 1;
        t0 = now;
        back_pc = me0[(cpu.m_s.w.l + 1) & 0xFFFF] << 8 | me0[(cpu.m_s.w.l + 2) & 0xFFFF];
        back_s = cpu.m_s.w.l + 2;
    }
    if (pc == 0xED4D && in_program) {
        unsigned col = me0[0x7875];
        if (col / 6 < 26) lcd[col / 6] = cpu.m_a >= 32 && cpu.m_a < 127 ? (char)cpu.m_a : '?';
        lcd_shown = 0;
    } else if (pc == 0xEE71 && in_program) {
        memset(lcd, ' ', 26);
        lcd_shown = 1;
    } else if (pc == 0xE243) {
        if (in_program) { lcd_out(); cpu.m_a = 0x0D; }
        else {
            if (*typed == LOAD) { memcpy(me0 + program_org, program, program_size); typed++; }
            if (!*typed) return -1;
            cpu.m_a = *typed == '\n' ? 0x0D : (uint8_t)*typed;
            typed++;
        }
        cpu.m_t &= (uint8_t)~0x01;              /* C = 0: not BREAK */
        cpu.lh5801_rtn();
        cpu.m_icount -= 11;
        return 1;
    }
    return 0;
}

static int done;                        /* 0: not yet, 1: returned, 2: illegal opcode, 3: a ROM call refused */
static unsigned long long t;            /* cycles */

/* call the program at org, with S on a stack for its return address */
static void start(unsigned org, unsigned s)
{
    cpu.m_cache.s.one = cpu.m_program.s.one = 0;
    cpu.m_io.s.one = 1;
    cpu.m_s.w.l = (uint16_t)s;
    cpu.lh5801_push_word(EXIT_PC);
    cpu.m_p.w.l = (uint16_t)org;
}

/* run until the program ends, cycle max is reached or the console wants a stop */
static int run(unsigned long long max)
{
    con_stop = 0;
    while (!done && t < max && !con_stop) {
        unsigned pc = cpu.m_p.w.l;
        cpu.m_icount = 0;
        if (rom_on) {
            int k = rom_step(pc, t);
            if (k < 0) { done = 1; break; }
            if (!k) {
                cpu.lh5801_instruction();
                if (cpu.illegal) { done = 2; cpu.m_p.w.l = (uint16_t)pc; }
            }
            t += (unsigned long long)(-cpu.m_icount);
            continue;
        }
        if (pc == EXIT_PC) { done = 1; break; }
        if (pc1500 && pc >= 0xE000) {
            if (!rom_call(pc)) { done = 3; break; }
        } else {
            cpu.lh5801_instruction();
            if (cpu.illegal) { done = 2; cpu.m_p.w.l = (uint16_t)pc; }
        }
        t += (unsigned long long)(-cpu.m_icount);
    }
    return done == 1 ? SIM_RETURNED : done ? SIM_ERROR : con_stop ? con_stop : SIM_SLICE;
}

#ifdef SIM_LIBRARY

int sim_load(const unsigned char *program, int size)
{
    if (size < 0 || size > 0xC000 - 0x100) return 0;        /* below the data stack */
    memcpy(me0 + 0x100, program, (size_t)size);
    start(0x100, 0xFF);
    return 1;
}

int sim_run(double cycles) { return run(t + (unsigned long long)cycles); }
double sim_cycles(void) { return (double)t; }

const char *sim_message(void)
{
    static char msg[40];
    snprintf(msg, sizeof msg, "illegal opcode at %04Xh", cpu.m_p.w.l);
    return msg;
}

#else

static long parse_num(const char *s)
{
    size_t n = strlen(s);
    if (n > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) return strtol(s + 2, NULL, 16);
    if (n > 1 && (s[n - 1] == 'h' || s[n - 1] == 'H')) return strtol(s, NULL, 16);
    return strtol(s, NULL, 10);
}

int main(int argc, char **argv)
{
    const char *bin = NULL, *rom = NULL, *lines = NULL;
    static char script[70000];
    long org = -1, dumps[32][2];
    unsigned long long max = 4000000000ULL;
    int i, nd = 0, how;
    unsigned s0;
    FILE *f;
    {
        PAIR probe;
        probe.w.l = 0x1234;
        if (probe.b.l != 0x34) { fputs("lh5801sim: needs a host that stores the low byte first\n", stderr); return 2; }
    }
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--org") && i + 1 < argc) org = parse_num(argv[++i]);
        else if (!strcmp(argv[i], "--max") && i + 1 < argc) max = strtoull(argv[++i], NULL, 10);
        else if (con_option(argv[i], argv[i + 1], 0)) i++;
        else if (!strcmp(argv[i], "--pc1500")) pc1500 = 1;
        else if (!strcmp(argv[i], "--rom") && i + 1 < argc) rom = argv[++i];
        else if (!strcmp(argv[i], "--type") && i + 1 < argc) lines = argv[++i];
        else if (!strcmp(argv[i], "--ram") && i + 1 < argc) ram_end = (int)parse_num(argv[++i]) + 1;
        else if (!strcmp(argv[i], "--dump") && i + 2 < argc && nd < 32) {
            dumps[nd][0] = parse_num(argv[++i]);
            dumps[nd][1] = parse_num(argv[++i]);
            nd++;
        }
        else if ((argv[i][0] == '-' && argv[i][1]) || bin) bin = NULL, i = argc;
        else bin = argv[i];
    }
    if (org < 0) org = pc1500 ? 0x40C5 : 0x0100;
    if (!bin || org < 0x10 || org > 0xFFFF || (rom && !pc1500) || ((lines || !strcmp(bin, "-")) && !rom)
        || ram_end < 0x4800 || ram_end > 0x7000) {
        fputs("usage: lh5801sim [--org ADDR] [--max N] [--dump ADDR LEN]... [--in TEXT | --keys TEXT] [--pc1500 [--rom FILE [--ram ADDR] [--type TEXT]]] prog.bin\n", stderr);
        return 2;
    }
    if (rom) {
        f = fopen(rom, "rb");
        if (!f) { perror(rom); return 2; }
        if (fread(me0 + 0xC000, 1, 0x4000, f) != 0x4000 || fgetc(f) != EOF) { fprintf(stderr, "lh5801sim: %s: not 16 KB\n", rom); return 2; }
        fclose(f);
    }
    if (strcmp(bin, "-")) {
        f = fopen(bin, "rb");
        if (!f) { perror(bin); return 2; }
        size_t n = fread(me0 + org, 1, (size_t)(0x10000 - org), f);
        if (n == 0 && ferror(f)) { perror(bin); return 2; }
        fclose(f);
        if (pc1500 && org + (long)n > ram_end - (rom ? 0x100 : 0)) {
            fprintf(stderr, "lh5801sim: too-large (the program ends at %04lXh, past %04Xh%s) states=0\n",
                    (unsigned long)(org + (long)n), (unsigned)(ram_end - (rom ? 0x100 : 0)),
                    ram_end == 0x7000 && !rom ? ", the PC-1500's own RAM" : "");
            return 1;
        }
        program_size = n;
    }
    memset(lcd, ' ', 26);

    start((unsigned)org, (unsigned)(pc1500 ? 0x784D + 2 : org - 1));
    s0 = cpu.m_s.w.l;
    if (rom) {
        /* the ROM's RESET ends at its prompt, in PRO mode: CL, NEW0, NEW &XXXX, MODE (RUN mode) */
        program_org = (unsigned)org;
        memcpy(program, me0 + org, program_size);
        memset(me0 + org, 0, program_size);
        if (program_size) snprintf(script, sizeof script, "\030NEW0\nNEW &%lX\n\037%c", org + (long)program_size, LOAD);
        else snprintf(script, sizeof script, "\030NEW0\n\037");
        if (lines) snprintf(script + strlen(script), sizeof script - strlen(script), "%s", lines);
        else snprintf(script + strlen(script), sizeof script - strlen(script), "CALL &%lX\n", org);
        typed = script;
        rom_on = 1;
        cpu.m_p.w.l = (uint16_t)(me0[0xFFFE] << 8 | me0[0xFFFF]);
    }
    how = run(max);
    if (rom) {
        t = t_program;
        if (!lcd_shown && called) lcd_out();
        if (done == 1 && program_size && (!called || in_program)) done = called ? 4 : 5;
    }
    else if (pc1500 && done == 1) {
        if (!lcd_shown) lcd_out();
        if (cpu.m_s.w.l != (uint16_t)(s0 + 2)) done = 4;
    }
    fflush(stdout);
    if (done == 1) fprintf(stderr, "lh5801sim: returned states=%llu\n", t);
    else if (done == 2) fprintf(stderr, "lh5801sim: illegal opcode at %04Xh states=%llu\n", cpu.m_p.w.l, t);
    else if (done == 3) fprintf(stderr, "lh5801sim: ROM %04Xh: %s states=%llu\n", cpu.m_p.w.l, rom_error, t);
    else if (done == 4) fprintf(stderr, "lh5801sim: unbalanced (returned with S moved) states=%llu\n", t);
    else if (done == 5) fprintf(stderr, "lh5801sim: not-called (BASIC did not call the program) states=0\n");
    else fprintf(stderr, "lh5801sim: %s at %04Xh states=%llu\n", how == SIM_INPUT ? "waiting for input" : "timeout", cpu.m_p.w.l, t);
    for (i = 0; i < nd; i++) {
        long k;
        fprintf(stderr, "dump %04lX ", (unsigned long)dumps[i][0]);
        for (k = 0; k < dumps[i][1]; k++) fprintf(stderr, "%02X", me0[(dumps[i][0] + k) & 0xFFFF]);
        fputc('\n', stderr);
    }
    return done == 1 ? 0 : 1;
}

#endif
