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
 *   i86sim: returned states=N           (or "unknown opcode XXh at XXXXh", "interrupt XXh at
 *                                        XXXXh", "halt at XXXXh", "timeout at XXXXh", "unbalanced")
 *   dump XXXX HEXBYTES                  one line per --dump
 * The exit status is 0 when the program returned, 1 otherwise, 2 for a usage error. */
#include <stdio.h>
#include "i86core.h"

#define SEG 0x1000

static uint8_t mem[0x100000];
static unsigned char in_text[1024];
static int in_n, in_at;                                     /* its bytes, and those read */

static int in_char(void) { return in_at < in_n ? in_text[in_at++] : 0; }
static int dos, dos_exit, stopped_int = -1;

static int port_in(I86 *c, int port, int size)
{
    (void)c; (void)size;
    return port == 1 ? in_char() : 0;
}

static void port_out(I86 *c, int port, int v, int size)
{
    (void)c; (void)size;
    if (port == 1) putchar(v & 255);
}

static int cur_x, cur_y;                                    /* the cursor, for INT 10h */

static void dos_char(int ch)
{
    if (ch == 13) { cur_x = 0; return; }
    putchar(ch);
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
                flag(c, F_Z, in_at >= in_n);
                setr(c, 0, AX, in_char());
                return 1;
            }                                               /* fall through */
        case 0x02:
            dos_char(c->r[DX] & 255);
            setr(c, 0, AX, c->r[DX]);
            return 1;
        case 0x07: case 0x08: setr(c, 0, AX, in_char()); return 1;
        case 0x0B: setr(c, 0, AX, in_at < in_n ? 0xFF : 0); return 1;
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
        case 0x00: putchar(12); cur_x = cur_y = 0; return 1;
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
    static I86 c;
    const char *bin = NULL, *how = NULL;
    long org = 0x0100, dumps[32][2];
    unsigned long long max = 4000000000ULL;
    int i, nd = 0, ok = 0, bad = 0, dseg = SEG, ss_set = 0;
    size_t n;
    FILE *f;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--org") && i + 1 < argc) org = parse_num(argv[++i]);
        else if (!strcmp(argv[i], "--max") && i + 1 < argc) max = strtoull(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--in") && i + 1 < argc) {
            const char *p = argv[++i];
            for (; *p && in_n < (int)sizeof in_text; p++) {
                char *e;
                long v = *p == '<' ? strtol(p + 1, &e, 10) : 0;
                if (*p == '<' && *e == '>') { in_text[in_n++] = (unsigned char)v; p = e; }
                else in_text[in_n++] = (unsigned char)*p;
            }
        }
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
        fputs("usage: i86sim [--cpu 8086|80186] [--bus8] [--org ADDR] [--max N] [--dump ADDR LEN]... [--in TEXT] prog.bin\n"
              "       i86sim --dos [--cpu 8086|80186] [--max N] [--dump ADDR LEN]... [--in TEXT] prog.com\n", stderr);
        return 2;
    }
    if (dos) org = 0x0100;
    f = fopen(bin, "rb");
    if (!f) { perror(bin); return 2; }
    n = fread(mem + ((uint32_t)SEG << 4) + org, 1, dos ? (size_t)(0x10000 - org) : (size_t)(0x40000 - org), f);   /* code and data segments */
    if (n == 0 && ferror(f)) { perror(bin); return 2; }
    fclose(f);
    c.mem = mem;
    c.in = port_in;
    c.out = port_out;
    c.hook_int = interrupt;
    c.flags = F_I;
    c.s[CS] = SEG;
    c.ip = (uint16_t)org;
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
    while (!how && c.cyc < max) {
        int ss = c.s[SS], op = mem[i86_lin(c.s[CS], c.ip)];
        i86_step(&c);
        if (!ss_set && (op == 0x8E || c.s[SS] != ss) && c.inhibit && !dos) {    /* mov ss */
            if (op == 0x8E && (mem[i86_lin(c.s[CS], c.ip0 + 1)] >> 3 & 7) == SS) { ss_set = 1; dseg = c.s[SS]; }
        }
        if (c.stop || c.halted) how = c.stop ? c.stop : "halt";
        else if (dos_exit) { how = "returned"; ok = 1; }
        else if (!dos && c.s[CS] == SEG && c.ip == 0) { how = "returned"; ok = 1; }
    }
    if (ok && !dos && (c.s[SS] != 0x0800 || c.s[DS] != 0x0900 || c.s[ES] != 0x0A00 || c.r[SP] != 0x0100)) {
        how = "unbalanced (SS, SP, DS or ES not given back)";
        ok = 0;
    }
    fflush(stdout);
    if (!how) how = "timeout";
    fprintf(stderr, "i86sim: %s", how);
    if (stopped_int >= 0) fprintf(stderr, " %02Xh", stopped_int);
    else if (c.stop) fprintf(stderr, " %02Xh", i86_rb(&c, c.s[CS], c.ip0));
    if (!ok) fprintf(stderr, " at %04X:%04X", c.s[CS], c.ip0);
    fprintf(stderr, " states=%llu\n", (unsigned long long)c.cyc);
    for (i = 0; i < nd; i++) {
        long k;
        fprintf(stderr, "dump %04lX ", (unsigned long)dumps[i][0]);
        for (k = 0; k < dumps[i][1]; k++) fprintf(stderr, "%02X", mem[i86_lin(dseg, (int)((dumps[i][0] + k) & 0xFFFF))]);
        fputc('\n', stderr);
    }
    return ok ? 0 : 1;
}
