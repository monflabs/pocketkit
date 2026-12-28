/* hd61700sim.c - a plain HD61700 machine, to run pkforth's code for it (--target hd61700): 64 KB of
 * RAM, in the bank that holds the program, and a console byte at FFF0h. The processor is in
 * hd61700core.h, which stops at an instruction nobody has described. C99, standard library only.
 *
 *   hd61700sim [options] prog.bin
 *     --org ADDR        load and start address (default 1000h; 0x.., ..h, $.. or decimal)
 *     --max N           stop after N cycles (default 4000000000)
 *     --dump ADDR LEN   after the run, print LEN bytes from ADDR (repeatable)
 *     --in TEXT         console input: a read of FFF0h returns its bytes, then 0; <N> is the byte N
 *     --keys TEXT       the same for a program compiled with --playground, which can wait for a
 *                       key: FFF1h is 1 if a byte is left, else 0; FFF2h the same, and ends
 *                       the run if there is none
 *
 * Memory starts as zeros. As on Casio's machines, UA is 55h (the program, the stacks and the data
 * in bank 1), SX, SY and SZ are 31, 30 and 0, $30 is 1 and $31 is 0: a program must leave them so,
 * with SS as it was, else the run is "unbalanced". The program is called with a return address on
 * a small stack below 0200h, and returns with RTN. A byte written to FFF0h goes to stdout.
 *
 * At the end, on stderr:
 *   hd61700sim: returned states=N       (or "waiting for input at XXXXh", "unknown opcode XXh at XXXXh", "timeout at XXXXh",
 *                                        "unbalanced")
 *   dump XXXX HEXBYTES                  one line per --dump
 * The exit status is 0 when the program returned, 1 otherwise, 2 for a usage error. */
#include <stdio.h>
#include "hd61700core.h"
#include "simapi.h"      /* the console, and the functions the playground calls */

#define CONSOLE 0x1FFF0
#define STACK 0x01FE
#define BACK 0x0004                 /* where the program returns to */

static uint8_t mem[0x40000];
static int rb(Hd *c, uint32_t a)
{
    (void)c;
    if (a == CONSOLE) return con_get();
    if (con_keyboard && a == CONSOLE + 1) return con_ready();
    if (con_keyboard && a == CONSOLE + 2) return con_wait();
    return mem[a];
}

static void wb(Hd *c, uint32_t a, int v)
{
    (void)c;
    if (a == CONSOLE) con_put(v);
    else mem[a] = (uint8_t)v;
}

/* ---- running a program */

static Hd c;
static const char *how;                                     /* how it ended, NULL: not yet */

/* call the program at org, with the registers as on Casio's machines */
static void start(uint16_t org)
{
    int i;
    c.rb = rb;
    c.wb = wb;
    c.r8[R_UA] = c.fetch_ua = 0x55;
    for (i = 0; i < 30; i++) c.m[i] = (uint8_t)(0x5A + i);
    c.m[30] = 1;
    c.s[0] = 31; c.s[1] = 30;
    c.ix = 0x5A5A; c.iy = 0x5B5B; c.iz = 0x5C5C; c.us = 0x5D5D;
    c.ss = STACK;
    mem[0x10000 + STACK] = BACK - 1;
    c.pc = org;
}

/* run until the program ends, cycle max is reached or the console wants a stop */
static int run(uint64_t max)
{
    con_stop = 0;
    while (!how && c.cyc < max && !con_stop) {
        hd_step(&c);
        if (c.stop || c.off) how = c.stop ? c.stop : "power off";
        else if (c.pc == BACK) {
            if (c.ss == STACK + 2 && c.m[30] == 1 && !c.m[31] && c.s[0] == 31 && c.s[1] == 30 && !c.s[2] && c.r8[R_UA] == 0x55)
                return SIM_RETURNED;
            how = "unbalanced (SS, $30, $31, SX, SY, SZ or UA not given back)";
        }
    }
    return how ? SIM_ERROR : con_stop ? con_stop : SIM_SLICE;
}

/* what to say of a run that stopped: end is what run() returned */
static const char *message(int end)
{
    static char msg[120];
    int n;
    if (end == SIM_RETURNED) return "returned";
    n = snprintf(msg, sizeof msg, "%s", how ? how : end == SIM_INPUT ? "waiting for input" : "timeout");
    if (c.stop) n += snprintf(msg + n, sizeof msg - (size_t)n, " %02Xh", c.op);
    snprintf(msg + n, sizeof msg - (size_t)n, " at %04Xh", c.pc0);
    return msg;
}

#ifdef SIM_LIBRARY

int sim_load(const unsigned char *program, int size)
{
    if (size < 0 || size > 0xFFF0 - 0x1000) return 0;
    memcpy(mem + 0x11000, program, (size_t)size);
    start(0x1000);
    return 1;
}

int sim_run(double cycles) { return run(c.cyc + (uint64_t)cycles); }
double sim_cycles(void) { return (double)c.cyc; }
const char *sim_message(void) { return message(SIM_ERROR); }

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
    long org = 0x1000, dumps[32][2];
    unsigned long long max = 4000000000ULL;
    int i, nd = 0, end, bad = 0;
    size_t n;
    FILE *f;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--org") && i + 1 < argc) org = parse_num(argv[++i]);
        else if (!strcmp(argv[i], "--max") && i + 1 < argc) max = strtoull(argv[++i], NULL, 10);
        else if (con_option(argv[i], argv[i + 1], 1)) i++;
        else if (!strcmp(argv[i], "--dump") && i + 2 < argc && nd < 32) {
            dumps[nd][0] = parse_num(argv[++i]);
            dumps[nd][1] = parse_num(argv[++i]);
            nd++;
        }
        else if (argv[i][0] == '-' || bin) bad = 1;
        else bin = argv[i];
    }
    if (bad || !bin || org < 0x200 || org > 0xFFEF) {
        fputs("usage: hd61700sim [--org ADDR] [--max N] [--dump ADDR LEN]... [--in TEXT | --keys TEXT] prog.bin\n", stderr);
        return 2;
    }
    f = fopen(bin, "rb");
    if (!f) { perror(bin); return 2; }
    n = fread(mem + 0x10000 + org, 1, (size_t)(0xFFF0 - org), f);
    if (n == 0 && ferror(f)) { perror(bin); return 2; }
    fclose(f);
    start((uint16_t)org);
    end = run(max);
    fflush(stdout);
    fprintf(stderr, "hd61700sim: %s states=%llu\n", message(end), (unsigned long long)c.cyc);
    for (i = 0; i < nd; i++) {
        long k;
        fprintf(stderr, "dump %04lX ", (unsigned long)dumps[i][0]);
        for (k = 0; k < dumps[i][1]; k++) fprintf(stderr, "%02X", mem[0x10000 + ((dumps[i][0] + k) & 0xFFFF)]);
        fputc('\n', stderr);
    }
    return end == SIM_RETURNED ? 0 : 1;
}

#endif
