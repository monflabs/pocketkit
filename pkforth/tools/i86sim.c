/* i86sim.c - a plain 8086 machine, to run pkforth's code for the 8086 family (--target 8086):
 * 1 MB of RAM and a console on I/O port 1. The processor is in i86core.h: an 8086 or an 80186
 * (--cpu), which stops at an instruction it does not have. C99, standard library only.
 *
 *   i86sim [options] prog.bin
 *     --cpu 8086|80186  the processor (default 8086)
 *     --bus8            its data bus has 8 bits (8088, 80188): for the cycle count
 *     --org ADDR        load and start offset (default 0100h; 0x.., ..h, $.. or decimal)
 *     --max N           stop after N cycles (default 4000000000)
 *     --dump ADDR LEN   after the run, print LEN bytes from offset ADDR of the program's data
 *                       segment (repeatable)
 *     --in TEXT         console input: a read of port 1 returns its bytes, then 0; <N> is the byte N
 *     --keys TEXT       the same for a program compiled with --playground, which can wait for a
 *                       key: port 2 is 1 if a byte is left, else 0; port 3 the same, and ends
 *                       the run if there is none
 *     --dos prog.com    a DOS program: see below
 *
 * Memory starts as zeros. The program is loaded at 1000h:ORG and called with a near CALL: its
 * return address is offset 0, where the machine stops. DS, ES and SS are not the program's
 * segment, and it must give them back with SP as they were, else the run is "unbalanced". The
 * program's data segment is what it first puts in SS. A byte written to port 1 goes to
 * stdout. There are no interrupts, and nothing behind INT: a division overflow (INT 0)
 * stops the machine.
 *
 * --dos runs a .COM program as DOS would (CS = DS = ES = SS, at 0100h, SP = FFFEh over a word
 * 0, INT 20h at offset 0), with stand-ins for the DOS functions it calls: INT 20h; INT 21h's 02h
 * (character out), 06h, 07h and 08h (character in), 0Bh (is there one?), 40h (write), 4Ch
 * (exit), and the BIOS's INT 10h: 00h (set the mode: writes a form feed), 02h and 03h (the cursor,
 * on a screen of 80 columns without an end), 0Fh (the mode). pkforth's code is tested, not DOS.
 *
 * At the end, on stderr:
 *   i86sim: returned states=N           (or "waiting for input at XXXXh", "unknown opcode XXh at XXXXh", "interrupt XXh at
 *                                        XXXXh", "halt at XXXXh", "timeout at XXXXh", "unbalanced")
 *   dump XXXX HEXBYTES                  one line per --dump
 * The exit status is 0 when the program returned, 1 otherwise, 2 for a usage error. */
#include <stdio.h>
#include "i86core.h"
#include "simapi.h"      /* the console, and the functions the playground calls */

#define SEG 0x1000

static uint8_t mem[0x100000];
static int dos, dos_exit, stopped_int = -1;

static int port_in(I86 *c, int port, int size)
{
    (void)c; (void)size;
    if (port == 1) return con_get();
    if (con_keyboard && port == 2) return con_ready();
    if (con_keyboard && port == 3) return con_wait();
    return 0;
}

static void port_out(I86 *c, int port, int v, int size)
{
    (void)c; (void)size;
    if (port == 1) con_put(v & 255);
}

static int cur_x, cur_y;                                    /* the cursor, for INT 10h */

static void dos_char(int ch)
{
    if (ch == 13) { cur_x = 0; return; }
    con_put(ch);
    if (ch == 10) cur_y++;
    else if (ch == 8) cur_x -= cur_x > 0;
    else if (ch >= 32 && ++cur_x == 80) { cur_x = 0; cur_y++; }
}

/* DOS's functions; any other interrupt stops the machine */
static int interrupt(I86 *c, int n)
{
    int ah = c->r[AX] >> 8, i;
    if (dos && n == 0x20) { dos_exit = 1; return 1; }
    if (dos && n == 0x21) {
        c->cyc += 100;
        switch (ah) {
        case 0x06:
            if ((c->r[DX] & 255) == 0xFF) {
                flag(c, F_Z, !con_ready());
                setr(c, 0, AX, con_get());
                return 1;
            }                                               /* fall through */
        case 0x02:
            dos_char(c->r[DX] & 255);
            setr(c, 0, AX, c->r[DX]);
            return 1;
        case 0x07: case 0x08: setr(c, 0, AX, con_get()); return 1;
        case 0x0B: setr(c, 0, AX, con_ready() ? 0xFF : 0); return 1;
        case 0x40:
            for (i = 0; i < c->r[CX]; i++) dos_char(i86_rb(c, c->s[DS], c->r[DX] + i));
            c->r[AX] = c->r[CX];
            flag(c, F_C, 0);
            return 1;
        case 0x4C: dos_exit = 1; return 1;
        default: break;
        }
    }
    if (dos && n == 0x10) {
        c->cyc += 100;
        switch (ah) {
        case 0x00: con_put(12); cur_x = cur_y = 0; return 1;
        case 0x02: cur_x = c->r[DX] & 255; cur_y = c->r[DX] >> 8; return 1;
        case 0x03: c->r[DX] = (uint16_t)((cur_y & 255) << 8 | cur_x); c->r[CX] = 0x0607; return 1;
        case 0x0F: c->r[AX] = 80 << 8 | 3; c->r[BX] &= 0x00FF; return 1;
        default: break;
        }
    }
    stopped_int = n;
    c->stop = "interrupt";
    return 1;
}

/* ---- running a program */

static I86 c;
static const char *how;                                     /* how it ended, NULL: not yet */
static int dseg = SEG, ss_set;                              /* the program's data segment, once known */

/* call the program at org; its caller's segments, stack and registers are not the program's */
static void start(uint16_t org)
{
    int i;
    c.mem = mem;
    c.in = port_in;
    c.out = port_out;
    c.hook_int = interrupt;
    c.flags = F_I;
    c.s[CS] = SEG;
    c.ip = org;
    c.s[SS] = c.s[DS] = c.s[ES] = SEG;
    if (dos) {
        c.r[SP] = 0xFFFE;                                   /* over a word 0: RET goes to INT 20h */
        mem[SEG << 4] = 0xCD;
        mem[(SEG << 4) + 1] = 0x20;
    } else {
        c.s[SS] = 0x0800; c.s[DS] = 0x0900; c.s[ES] = 0x0A00;
        c.r[SP] = 0x00FE;                                   /* over the return address, 0 */
        for (i = 0; i < 8; i++) if (i != SP) c.r[i] = (uint16_t)(0x5A5A + i);
        c.flags |= F_D;                                     /* and the direction flag the wrong way */
    }
}

/* run until the program ends, cycle max is reached or the console wants a stop */
static int run(uint64_t max)
{
    con_stop = 0;
    while (!how && c.cyc < max && !con_stop) {
        int ss = c.s[SS], op = mem[i86_lin(c.s[CS], c.ip)];
        i86_step(&c);
        if (!ss_set && (op == 0x8E || c.s[SS] != ss) && c.inhibit && !dos) {    /* mov ss */
            if (op == 0x8E && (mem[i86_lin(c.s[CS], c.ip0 + 1)] >> 3 & 7) == SS) { ss_set = 1; dseg = c.s[SS]; }
        }
        if (c.stop || c.halted) how = c.stop ? c.stop : "halt";
        else if (dos_exit) return SIM_RETURNED;
        else if (!dos && c.s[CS] == SEG && c.ip == 0) {
            if (c.s[SS] == 0x0800 && c.s[DS] == 0x0900 && c.s[ES] == 0x0A00 && c.r[SP] == 0x0100) return SIM_RETURNED;
            how = "unbalanced (SS, SP, DS or ES not given back)";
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
    if (stopped_int >= 0) n += snprintf(msg + n, sizeof msg - (size_t)n, " %02Xh", stopped_int);
    else if (c.stop) n += snprintf(msg + n, sizeof msg - (size_t)n, " %02Xh", i86_rb(&c, c.s[CS], c.ip0));
    snprintf(msg + n, sizeof msg - (size_t)n, " at %04X:%04X", c.s[CS], c.ip0);
    return msg;
}

#ifdef SIM_LIBRARY

int sim_load(const unsigned char *program, int size)
{
    if (size < 0 || size > 0x40000 - 0x100) return 0;
    memcpy(mem + ((uint32_t)SEG << 4) + 0x100, program, (size_t)size);
    start(0x100);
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
    long org = 0x0100, dumps[32][2];
    unsigned long long max = 4000000000ULL;
    int i, nd = 0, end, bad = 0;
    size_t n;
    FILE *f;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--org") && i + 1 < argc) org = parse_num(argv[++i]);
        else if (!strcmp(argv[i], "--max") && i + 1 < argc) max = strtoull(argv[++i], NULL, 10);
        else if (con_option(argv[i], argv[i + 1], 1)) i++;
        else if (!strcmp(argv[i], "--dos")) dos = 1;
        else if (!strcmp(argv[i], "--bus8")) c.bus8 = 1;
        else if (!strcmp(argv[i], "--cpu") && i + 1 < argc) {
            const char *p = argv[++i];
            if (!strcmp(p, "80186")) c.level = 1;
            else if (strcmp(p, "8086")) bad = 1;
        }
        else if (!strcmp(argv[i], "--dump") && i + 2 < argc && nd < 32) {
            dumps[nd][0] = parse_num(argv[++i]);
            dumps[nd][1] = parse_num(argv[++i]);
            nd++;
        }
        else if (argv[i][0] == '-' || bin) bad = 1;
        else bin = argv[i];
    }
    if (bad || !bin || org < 1 || org > 0xFFFF) {
        fputs("usage: i86sim [--cpu 8086|80186] [--bus8] [--org ADDR] [--max N] [--dump ADDR LEN]... [--in TEXT | --keys TEXT] prog.bin\n"
              "       i86sim --dos [--cpu 8086|80186] [--max N] [--dump ADDR LEN]... [--in TEXT] prog.com\n", stderr);
        return 2;
    }
    if (dos) org = 0x0100;
    f = fopen(bin, "rb");
    if (!f) { perror(bin); return 2; }
    n = fread(mem + ((uint32_t)SEG << 4) + org, 1, dos ? (size_t)(0x10000 - org) : (size_t)(0x40000 - org), f);   /* code and data segments */
    if (n == 0 && ferror(f)) { perror(bin); return 2; }
    fclose(f);
    start((uint16_t)org);
    end = run(max);
    fflush(stdout);
    fprintf(stderr, "i86sim: %s states=%llu\n", message(end), (unsigned long long)c.cyc);
    for (i = 0; i < nd; i++) {
        long k;
        fprintf(stderr, "dump %04lX ", (unsigned long)dumps[i][0]);
        for (k = 0; k < dumps[i][1]; k++) fprintf(stderr, "%02X", mem[i86_lin(dseg, (int)((dumps[i][0] + k) & 0xFFFF))]);
        fputc('\n', stderr);
    }
    return end == SIM_RETURNED ? 0 : 1;
}

#endif
