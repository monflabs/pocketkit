/* m6809sim.c - a plain 6809 machine, to run pkforth's code for the 6809 (--target 6809): 64 KB
 * of RAM and a console byte at FF00h. The processor is tools/m6809core.h: Motorola's 6809 or
 * 6809E (the Dragon, the TRS-80 Color Computer, Thomson's MO5 and TO7, the Vectrex), with its
 * documented instructions and their cycles. C99, standard library only.
 *
 *   m6809sim [options] prog.bin
 *     --org ADDR       load and start address (default 0800h; 0x.., ..h, $.. or decimal)
 *     --max N          stop after N cycles (default 4000000000)
 *     --dump ADDR LEN  after the run, print LEN bytes from ADDR (repeatable)
 *     --in TEXT        console input: a read of FF00h returns its bytes, then 0
 *     --keys TEXT     the same for a program compiled with --playground, which can wait for a
 *                      key: FF01h is 1 if a byte is left, else 0; FF02h the same, and ends the
 *                      run if there is none. <N> is the byte N
 *
 * Memory starts as zeros. The program is called like a subroutine (JSR): its return address,
 * 0000h, is on a stack below it (S = ORG - 2), so its final RTS reaches 0000h and stops the
 * machine; S must then be what it was before the call. DP is 7Fh, not 0, and the other registers
 * hold a pattern: a program that takes them for 0 fails. A byte written to FF00h goes to stdout.
 * There are no interrupts. An instruction that the 6809 does not document stops the machine.
 *
 * At the end, on stderr:
 *   m6809sim: returned states=N         (or "illegal opcode XXh at XXXXh", "timeout at XXXXh",
 *                                        "waiting for input at XXXXh", "unbalanced")
 *   dump XXXX HEXBYTES                  one line per --dump
 * The exit status is 0 when the program returned, 1 otherwise, 2 for a usage error. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "simapi.h"      /* the console, and the functions the playground calls */

#define CONSOLE 0xFF00
#define ORG 0x0800
#define EXIT_PC 0x0000

static uint8_t mem[0x10000];
static unsigned long long cycles;

static uint8_t m9_rd(uint16_t a)
{
    if (a >= CONSOLE && a <= CONSOLE + 2) {
        if (a == CONSOLE) return (uint8_t)con_get();
        if (con_keyboard) return (uint8_t)(a == CONSOLE + 1 ? con_ready() : con_wait());
    }
    return mem[a];
}

static void m9_wr(uint16_t a, uint8_t v)
{
    if (a == CONSOLE) { con_put(v); return; }
    mem[a] = v;
}

#include "m6809core.h"

enum { RETURNED = 1, ILLEGAL, UNBALANCED };
static int done;                                /* how it ended; 0: not yet */
static uint16_t s0;                             /* S before the call */

/* call the program at addr: its return address is EXIT_PC */
static void call(uint16_t addr)
{
    memset(&m9, 0, sizeof m9);
    m9.a = 0xA5; m9.b = 0x5A; m9.x = 0xDEAD; m9.y = 0xBEEF; m9.u = 0xF00D;
    m9.dp = 0x7F;
    m9.cc = M9_F | M9_I;
    m9.s = s0 = addr;
    m9_push16(&m9.s, EXIT_PC);
    m9.pc = addr;
}

/* run until the program ends, cycle max is reached or the console wants a stop */
static int run(unsigned long long max)
{
    con_stop = 0;
    while (!done && cycles < max && !con_stop) {
        int n;
        if (m9.pc == EXIT_PC) { done = m9.s == s0 ? RETURNED : UNBALANCED; break; }
        n = m9_step();
        if (!n) { done = ILLEGAL; break; }
        cycles += (unsigned long long)n;
    }
    return done == RETURNED ? SIM_RETURNED : done ? SIM_ERROR : con_stop ? con_stop : SIM_SLICE;
}

#ifdef SIM_LIBRARY

int sim_load(const unsigned char *program, int size)
{
    if (size < 0 || size > 0xE800 - ORG) return 0;          /* below the data stack */
    memcpy(mem + ORG, program, (size_t)size);
    call(ORG);
    return 1;
}

int sim_run(double n) { return run(cycles + (unsigned long long)n); }
double sim_cycles(void) { return (double)cycles; }

const char *sim_message(void)
{
    static char msg[48];
    if (done == UNBALANCED) snprintf(msg, sizeof msg, "returned with S moved");
    else snprintf(msg, sizeof msg, "illegal opcode %02Xh at %04Xh", mem[m9.pc], m9.pc);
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
    long org = ORG, dumps[32][2];
    unsigned long long max = 4000000000ULL;
    int i, nd = 0, how;
    FILE *f;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--org") && i + 1 < argc) org = parse_num(argv[++i]);
        else if (!strcmp(argv[i], "--max") && i + 1 < argc) max = strtoull(argv[++i], NULL, 10);
        else if (con_option(argv[i], argv[i + 1], 0)) i++;
        else if (!strcmp(argv[i], "--dump") && i + 2 < argc && nd < 32) {
            dumps[nd][0] = parse_num(argv[++i]);
            dumps[nd][1] = parse_num(argv[++i]);
            nd++;
        }
        else if (argv[i][0] == '-' || bin) bin = NULL, i = argc;
        else bin = argv[i];
    }
    if (!bin || org < 0x100 || org > 0xFFFF) {
        fputs("usage: m6809sim [--org ADDR] [--max N] [--dump ADDR LEN]... [--in TEXT | --keys TEXT] prog.bin\n", stderr);
        return 2;
    }
    f = fopen(bin, "rb");
    if (!f) { perror(bin); return 2; }
    if (fread(mem + org, 1, (size_t)(0x10000 - org), f) == 0 && ferror(f)) { perror(bin); return 2; }
    fclose(f);
    call((uint16_t)org);
    how = run(max);
    fflush(stdout);
    switch (done) {
    case RETURNED: fprintf(stderr, "m6809sim: returned states=%llu\n", cycles); break;
    case ILLEGAL: fprintf(stderr, "m6809sim: illegal opcode %02Xh at %04Xh states=%llu\n", mem[m9.pc], m9.pc, cycles); break;
    case UNBALANCED: fprintf(stderr, "m6809sim: unbalanced (returned with S = %04Xh, not %04Xh) states=%llu\n", m9.s, s0, cycles); break;
    default: fprintf(stderr, how == SIM_INPUT ? "m6809sim: waiting for input at %04Xh states=%llu\n" : "m6809sim: timeout at %04Xh states=%llu\n", m9.pc, cycles); break;
    }
    for (i = 0; i < nd; i++) {
        long k;
        fprintf(stderr, "dump %04lX ", (unsigned long)dumps[i][0]);
        for (k = 0; k < dumps[i][1]; k++) fprintf(stderr, "%02X", mem[(dumps[i][0] + k) & 0xFFFF]);
        fputc('\n', stderr);
    }
    return done == RETURNED ? 0 : 1;
}

#endif
