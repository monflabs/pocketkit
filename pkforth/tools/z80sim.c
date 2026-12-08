/* z80sim.c - a plain Z80 machine, to run and time pkforth's code without any real
 * hardware: 64 KB of RAM and a console on I/O port 1. C99, standard library only.
 *
 *   z80sim [options] prog.bin
 *     --org ADDR       load and start address (default 0100h; 0x.., ..h or decimal)
 *     --max N          stop after N T-states (default 4000000000)
 *     --dump ADDR LEN  after the run, print LEN bytes of memory from ADDR (repeatable)
 *     --in TEXT        console input: IN A,(1) returns its bytes, then 0
 *
 * Memory starts as zeros, with a HALT (76h) at 0000h. The program is called like a
 * subroutine: its return address 0000h is on a small stack below 0100h, so the program's
 * final RET reaches the HALT and stops the machine. OUT (1),A writes A to stdout; other
 * ports read FFh and ignore writes. There are no interrupts.
 *
 * At the end, on stderr:
 *   z80sim: returned states=N        (or "halt at XXXXh", "timeout at XXXXh")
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
#include "../src/z80/z80cpu.h"   /* the CPU, shared with the compiler */

static uint8_t port_in(Z80 *z, uint16_t port)
{
    if ((port & 255) == 1) return (z->in && *z->in) ? *z->in++ : 0;
    return 0xFF;
}

static void port_out(Z80 *z, uint16_t port, uint8_t v)
{
    (void)z;
    if ((port & 255) == 1) putchar(v);
}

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
    fputs("usage: z80sim [--org ADDR] [--max N] [--dump ADDR LEN]... [--in TEXT] prog.bin\n", stderr);
    exit(2);
}

int main(int argc, char **argv)
{
    static Z80 zz;
    Z80 *z = &zz;
    const char *bin = NULL;
    long org = 0x100, dumps[32][2];
    unsigned long long max = 4000000000ULL;
    int i, nd = 0;
    FILE *f;
    size_t n;

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--org") && i + 1 < argc) org = parse_num(argv[++i]);
        else if (!strcmp(argv[i], "--max") && i + 1 < argc) max = strtoull(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--in") && i + 1 < argc) z->in = (const unsigned char *)argv[++i];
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
    tables();
    z->m[0] = 0x76;                     /* HALT: where the program returns to */
    z->sp = 0x0100;
    push(z, 0x0000);
    z->pc = (uint16_t)org;
    z->a = 0xFF; z->f = 0xFF;
    {
        uint64_t before = 0, last = 0;         /* T-states before the last two instructions */
        while (!z->halted && z->t < max) { before = last; last = z->t; step(z); }
        if (z->halted && z->halt_at == 0) z->t = before;    /* without the return and the HALT */
    }
    fflush(stdout);
    if (z->halted && z->halt_at == 0) fprintf(stderr, "z80sim: returned states=%llu\n", (unsigned long long)z->t);
    else if (z->halted) fprintf(stderr, "z80sim: halt at %04Xh states=%llu\n", z->halt_at, (unsigned long long)z->t);
    else fprintf(stderr, "z80sim: timeout at %04Xh states=%llu\n", z->pc, (unsigned long long)z->t);
    for (i = 0; i < nd; i++) {
        long k;
        fprintf(stderr, "dump %04lX ", dumps[i][0]);
        for (k = 0; k < dumps[i][1]; k++) fprintf(stderr, "%02X", z->m[(dumps[i][0] + k) & 0xFFFF]);
        fputc('\n', stderr);
    }
    return z->halted && z->halt_at == 0 ? 0 : 1;
}
