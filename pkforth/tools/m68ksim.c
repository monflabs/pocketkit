/* m68ksim.c - a plain 68000 machine, to run pkforth's code for the 68000 (--target m68k)
 * without any real hardware: 16 MB of RAM and a console byte at FFFF01h. The 68000 itself
 * is Karl Stenerud's Musashi (tools/ext/musashi/, MIT licence), configured by
 * tools/m68ksim_conf.h. C99, standard library only.
 *
 *   m68ksim [options] prog.bin
 *     --org ADDR       load and start address (default 001000h; 0x.., ..h or decimal)
 *     --max N          stop after N cycles (default 4000000000)
 *     --dump ADDR LEN  after the run, print LEN bytes of memory from ADDR (repeatable)
 *     --in TEXT        console input: a read of FFFF01h returns its bytes, then 0
 *     --keys TEXT     the same for a program compiled with --playground, which can wait for a
 *                      key: FFFF03h is 1 if a byte is left, else 0; FFFF05h the same, and ends the
 *                      run if there is none. <N> is the byte N
 *     --ti92p          prog.9xz is a TI-92 Plus program file (see below)
 *
 * Memory starts as zeros. The program runs in supervisor mode and is called like a
 * subroutine: its return address, 000400h, is on a small stack below the program, so its
 * final RTS reaches 000400h and stops the machine. Every exception vector (2 to 255) points
 * into 000500h-0008FFh: an exception (an address error, an illegal instruction, a division
 * by zero, a TRAP...) stops the machine there. A byte written to FFFF01h goes to stdout
 * (also reachable as $FF01.w, since addresses have 24 bits). There are no interrupts.
 *
 * Time is counted in 68000 clock cycles, as Musashi counts them.
 *
 * --ti92p runs a TI-92 Plus program (--target ti92p, packed by pkforth -o prog.9xz) as AMS would,
 * with stand-ins for the ROM calls it makes, so that pkforth's code is tested, not AMS:
 *   - the file is checked (signature **TI92P*, type 21h, sizes, checksum, the F3h tag); the
 *     variable goes to 040000h, the program to 040002h, and its relocation table is applied
 *     (read backwards from the tag up to a 0000h location; each entry adds 040002h);
 *   - the jump table (its address at 0000C8h) leads each ROM call n to an RTS at
 *     010000h + 4n; the stand-ins are DrawChar (1A4h), ClrScr (19Eh), FontSetSys (18Fh) and
 *     ScrRectScroll (18Bh), and ScrRect (2Fh) is a rectangle of 0,0 to 239,119. Any other
 *     call stops the machine. Each stand-in changes D0-D2/A0-A1, as AMS may;
 *   - the stand-ins keep a screen of 40 x 15 characters of 6 x 8 dots: DrawChar must be
 *     called with A_REPLACE at a character position, the font being F_6x8 (the font starts as
 *     F_8x10). ScrRectScroll must scroll ScrRect by 8 rows, clearing (A_REVERSE): the top line
 *     goes to stdout. ClrScr and the end of the program write the screen's lines up to the
 *     last one drawn on. So stdout holds the text, line by line, as on a console;
 *   - D3-D7/A2-A6 must be as they were when the program returns.
 *
 * At the end, on stderr:
 *   m68ksim: returned states=N        (or "exception V at", "timeout at" or "waiting for input at XXXXXXh")
 *   dump XXXXXX HEXBYTES               one line per --dump
 * where V is the exception's vector number and XXXXXX the address of the instruction that
 * was running. The exit status is 0 when the program returned, 1 otherwise, 2 for a usage
 * error.
 */
#include "m68k.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "simapi.h"      /* the console, and the functions the playground calls */

#define MEMSIZE 0x1000000UL
#define M24 0xFFFFFFUL
#define EXIT_PC 0x000400UL
#define EXC_BASE 0x000500UL
#define CONSOLE 0xFFFF01UL
/* --ti92p */
#define TI_VAR 0x040000UL               /* the variable: its size word, then the program */
#define TI_JT 0x008000UL                /* the jump table */
#define TI_RECT 0x009000UL              /* ScrRect's rectangle */
#define TI_STUB 0x010000UL              /* ROM call n: an RTS at TI_STUB + 4n */
#define TI_CALLS 0x800
#define TI_COLS 40
#define TI_ROWS 15

static unsigned char *mem;
static int done;                        /* 1: returned, 2: exception */
static unsigned long exc_vector, this_pc;
static int ti92p, ti_font = 2, ti_used;  /* ti_used: the screen's rows drawn on, from the top */
static char ti_scr[TI_ROWS][TI_COLS];
static const char *ti_error;            /* done == 3: a ROM call the stand-ins refuse */

static unsigned rd8(unsigned long a)
{
    a &= M24;
    if (a == CONSOLE) return (unsigned)con_get();
    if (con_keyboard && a == CONSOLE + 2) return (unsigned)con_ready();
    if (con_keyboard && a == CONSOLE + 4) {
        unsigned ready = (unsigned)con_wait();
        if (con_stop) m68k_end_timeslice();
        return ready;
    }
    return mem[a];
}

static void wr8(unsigned long a, unsigned v)
{
    a &= M24;
    if (a == CONSOLE) {
        con_put((int)(v & 0xFF));
        if (con_stop) m68k_end_timeslice();
        return;
    }
    mem[a] = (unsigned char)v;
}

unsigned int m68k_read_memory_8(unsigned int a) { return rd8(a); }
unsigned int m68k_read_memory_16(unsigned int a) { return rd8(a) << 8 | rd8(a + 1); }
unsigned int m68k_read_memory_32(unsigned int a) { return m68k_read_memory_16(a) << 16 | m68k_read_memory_16(a + 2); }
void m68k_write_memory_8(unsigned int a, unsigned int v) { wr8(a, v); }
void m68k_write_memory_16(unsigned int a, unsigned int v) { wr8(a, v >> 8); wr8(a + 1, v); }
void m68k_write_memory_32(unsigned int a, unsigned int v) { m68k_write_memory_16(a, v >> 16); m68k_write_memory_16(a + 2, v); }

static unsigned long get32(unsigned long a);
static unsigned get16(unsigned long a) { return (unsigned)(mem[a & M24] << 8 | mem[(a + 1) & M24]); }

/* write the screen's rows up to the last one drawn on, and clear it */
static void ti_flush(void)
{
    int r, c;
    for (r = 0; r < ti_used; r++) {
        for (c = TI_COLS; c > 0 && ti_scr[r][c - 1] == ' '; c--) ;
        fwrite(ti_scr[r], 1, (size_t)c, stdout);
        putchar('\n');
    }
    memset(ti_scr, ' ', sizeof ti_scr);
    ti_used = 0;
}

/* a ROM call of a TI-92 Plus program: its arguments are on the stack, above the return address */
static void ti_call(unsigned n)
{
    unsigned long sp = m68k_get_reg(NULL, M68K_REG_SP) & M24;
    unsigned long d0 = 0x5A5A5A5AUL;
    switch (n) {
    case 0x1A4: {                                               /* DrawChar (x, y, c, Attr) */
        unsigned x = get16(sp + 4), y = get16(sp + 6), c = get16(sp + 8) & 0xFF, attr = get16(sp + 10);
        if (ti_font != 1) { ti_error = "DrawChar: the font is not F_6x8"; break; }
        if (attr != 4) { ti_error = "DrawChar: the attribute is not A_REPLACE"; break; }
        if (x % 6 || y % 8 || x / 6 >= TI_COLS || y / 8 >= TI_ROWS) { ti_error = "DrawChar: not at a character position"; break; }
        ti_scr[y / 8][x / 6] = c >= 32 && c < 127 ? (char)c : '?';
        if ((int)(y / 8) >= ti_used) ti_used = (int)(y / 8) + 1;
        break;
    }
    case 0x19E: ti_flush(); break;                              /* ClrScr */
    case 0x18F: d0 = (unsigned long)ti_font; ti_font = (int)get16(sp + 4); break;   /* FontSetSys */
    case 0x18B: {                                               /* ScrRectScroll (rect, clip, NumRows, Attr) */
        int c;
        if (get32(sp + 4) != TI_RECT || get32(sp + 8) != TI_RECT || get16(sp + 12) != 8 || get16(sp + 14) != 0) {
            ti_error = "ScrRectScroll: not ScrRect, 8 rows up, A_REVERSE";
            break;
        }
        for (c = TI_COLS; c > 0 && ti_scr[0][c - 1] == ' '; c--) ;
        fwrite(ti_scr[0], 1, (size_t)c, stdout);
        putchar('\n');
        memmove(ti_scr[0], ti_scr[1], sizeof ti_scr - TI_COLS);
        memset(ti_scr[TI_ROWS - 1], ' ', TI_COLS);
        if (ti_used > 0) ti_used--;
        break;
    }
    default: ti_error = "a ROM call that m68ksim does not stand in for"; break;
    }
    if (ti_error) { done = 3; exc_vector = n; m68k_end_timeslice(); return; }
    m68k_set_reg(M68K_REG_D0, (unsigned)d0);                    /* what AMS may change */
    m68k_set_reg(M68K_REG_D1, 0xA5A5A5A5u);
    m68k_set_reg(M68K_REG_D2, 0xA5A5A5A5u);
    m68k_set_reg(M68K_REG_A0, 0x00F0F0F1u);
    m68k_set_reg(M68K_REG_A1, 0x00F0F0F1u);
}

/* Musashi calls this before each instruction (M68K_INSTRUCTION_HOOK in m68ksim_conf.h) */
void m68ksim_hook(unsigned int pc)
{
    pc &= M24;
    if (ti92p && pc >= TI_STUB && pc < TI_STUB + 4 * TI_CALLS) {
        ti_call((pc - TI_STUB) / 4);
        return;                                                 /* then the RTS */
    }
    if (pc == EXIT_PC) done = 1;
    else if (pc >= EXC_BASE && pc < EXC_BASE + 4 * 256) {
        done = 2;
        exc_vector = (pc - EXC_BASE) / 4;
    } else {
        this_pc = pc;
        return;
    }
    m68k_end_timeslice();
}

static void put32(unsigned long a, unsigned long v)
{
    mem[a] = (unsigned char)(v >> 24); mem[a + 1] = (unsigned char)(v >> 16);
    mem[a + 2] = (unsigned char)(v >> 8); mem[a + 3] = (unsigned char)v;
}

static unsigned long get32(unsigned long a) { return (unsigned long)get16(a) << 16 | get16(a + 2); }

/* load a TI-92 Plus program file as AMS would: see the top of this file. Returns NULL or an error. */
static const char *ti_load(const char *path)
{
    static unsigned char f[0x20000];
    FILE *fp = fopen(path, "rb");
    size_t n, size, i;
    unsigned sum = 0;
    unsigned long p, base = TI_VAR + 2;
    if (!fp) return "cannot open the file";
    n = fread(f, 1, sizeof f, fp);
    fclose(fp);
    if (n < 0x56 + 2 + 2 + 1 + 2 || memcmp(f, "**TI92P*", 8)) return "not a TI-92 Plus file";
    if (f[0x48] != 0x21) return "not an ASM program (type 21h)";
    if ((size_t)(f[0x4C] | f[0x4D] << 8 | (unsigned long)f[0x4E] << 16 | (unsigned long)f[0x4F] << 24) != n)
        return "the file size in the header is wrong";
    size = (size_t)(f[0x56] << 8 | f[0x57]);
    if (0x56 + 2 + size + 2 != n) return "the variable's size is wrong";
    for (i = 0x56; i < 0x58 + size; i++) sum += f[i];
    if ((sum & 0xFFFF) != (unsigned)(f[n - 2] | f[n - 1] << 8)) return "bad checksum";
    if (f[0x58 + size - 1] != 0xF3) return "no ASM tag (F3h) at the end";
    memcpy(mem + TI_VAR, f + 0x56, 2 + size);
    p = TI_VAR + 2 + size - 1;                                  /* the tag */
    for (;;) {
        unsigned loc, tgt;
        if (p < base + 2) return "no end to the relocation table";
        loc = get16(p - 2);
        if (loc == 0) break;
        if (p < base + 4) return "no end to the relocation table";
        tgt = get16(p - 4);
        if (loc & 1) return "a relocation at an odd offset";
        if (get32(base + loc) != tgt) return "a relocated field does not hold its target";
        put32(base + loc, base + tgt);
        p -= 4;
    }
    for (i = 0; i < TI_CALLS; i++) {
        put32(TI_JT + 4 * i, TI_STUB + 4 * i);
        mem[TI_STUB + 4 * i] = 0x4E; mem[TI_STUB + 4 * i + 1] = 0x75;      /* rts */
    }
    put32(TI_JT + 4 * 0x2F, TI_RECT);
    mem[TI_RECT] = 0; mem[TI_RECT + 1] = 0; mem[TI_RECT + 2] = 239; mem[TI_RECT + 3] = 8 * TI_ROWS - 1;
    memset(ti_scr, ' ', sizeof ti_scr);
    return NULL;
}

/* call the program at org: the vectors, the return address, the processor's reset */
static void start(unsigned long org)
{
    unsigned long v;
    put32(0, org - 4);                  /* the reset vector: SSP, with the return address below the program */
    put32(4, org);                      /* and PC */
    for (v = 2; v < 256; v++) put32(4 * v, EXC_BASE + 4 * v);
    put32(org - 4, EXIT_PC);
    if (ti92p) {                                                /* the program's stack, below the variable */
        put32(0, TI_VAR - 0x100);
        put32(TI_VAR - 0x100, EXIT_PC);
        put32(0xC8, TI_JT);
    }
    m68k_init();
    m68k_set_cpu_type(M68K_CPU_TYPE_68000);
    m68k_pulse_reset();
}

static unsigned long long t;            /* cycles */

/* run until the program ends, cycle max is reached or the console wants a stop */
static int run(unsigned long long max)
{
    con_stop = 0;
    while (!done && t < max && !con_stop) {
        unsigned long long left = max - t;
        t += (unsigned long long)m68k_execute(left > 1000000 ? 1000000 : (int)left);
    }
    return done == 1 ? SIM_RETURNED : done ? SIM_ERROR : con_stop ? con_stop : SIM_SLICE;
}

#ifdef SIM_LIBRARY

int sim_load(const unsigned char *program, int size)
{
    if (size < 0 || size > 0xEF000 || !(mem = calloc(MEMSIZE, 1))) return 0;     /* below PAD */
    memcpy(mem + 0x1000, program, (size_t)size);
    start(0x1000);
    return 1;
}

int sim_run(double cycles) { return run(t + (unsigned long long)cycles); }
double sim_cycles(void) { return (double)t; }

const char *sim_message(void)
{
    static char msg[48];
    snprintf(msg, sizeof msg, "exception %lu at %06lXh", exc_vector, this_pc);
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

static void usage(void)
{
    fputs("usage: m68ksim [--org ADDR] [--max N] [--dump ADDR LEN]... [--in TEXT | --keys TEXT] [--ti92p] prog.bin|prog.9xz\n", stderr);
    exit(2);
}

int main(int argc, char **argv)
{
    const char *bin = NULL;
    long org = 0x1000, dumps[32][2];
    unsigned long long max = 4000000000ULL;
    int i, nd = 0, how;
    FILE *f;

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--org") && i + 1 < argc) org = parse_num(argv[++i]);
        else if (!strcmp(argv[i], "--max") && i + 1 < argc) max = strtoull(argv[++i], NULL, 10);
        else if (con_option(argv[i], argv[i + 1], 0)) i++;
        else if (!strcmp(argv[i], "--ti92p")) ti92p = 1;
        else if (!strcmp(argv[i], "--dump") && i + 2 < argc && nd < 32) {
            dumps[nd][0] = parse_num(argv[++i]);
            dumps[nd][1] = parse_num(argv[++i]);
            nd++;
        }
        else if (argv[i][0] == '-' || bin) usage();
        else bin = argv[i];
    }
    if (!bin || org < 0x1000 || org > (long)M24 || (org & 1)) usage();
    mem = calloc(MEMSIZE, 1);
    if (!mem) { fputs("m68ksim: out of memory\n", stderr); return 2; }
    if (ti92p) {
        const char *e = ti_load(bin);
        if (e) { fprintf(stderr, "m68ksim: %s: %s\n", bin, e); return 2; }
        org = (long)TI_VAR + 2;
    } else {
        f = fopen(bin, "rb");
        if (!f) { perror(bin); return 2; }
        if (fread(mem + org, 1, (size_t)(MEMSIZE - (unsigned long)org), f) == 0 && ferror(f)) { perror(bin); return 2; }
        fclose(f);
    }

    start((unsigned long)org);
    if (ti92p) {                                                /* what AMS's caller keeps */
        for (i = 3; i <= 7; i++) m68k_set_reg((m68k_register_t)(M68K_REG_D0 + i), 0x11111111u * (unsigned)i);
        for (i = 2; i <= 6; i++) m68k_set_reg((m68k_register_t)(M68K_REG_A0 + i), 0x00100000u * (unsigned)i);
    }
    how = run(max);
    if (ti92p && done == 1) {
        ti_flush();
        for (i = 3; i <= 7; i++)
            if (m68k_get_reg(NULL, (m68k_register_t)(M68K_REG_D0 + i)) != 0x11111111u * (unsigned)i) done = 4;
        for (i = 2; i <= 6; i++)
            if (m68k_get_reg(NULL, (m68k_register_t)(M68K_REG_A0 + i)) != 0x00100000u * (unsigned)i) done = 4;
        if (m68k_get_reg(NULL, M68K_REG_SP) != TI_VAR - 0x100 + 4) done = 4;
    }
    fflush(stdout);
    if (done == 4) fprintf(stderr, "m68ksim: returned without keeping D3-D7/A2-A6 or SP states=%llu\n", t);
    else if (done == 3) fprintf(stderr, "m68ksim: ROM call %03lXh: %s states=%llu\n", exc_vector, ti_error, t);
    else if (done == 1) fprintf(stderr, "m68ksim: returned states=%llu\n", t);
    else if (done == 2) fprintf(stderr, "m68ksim: exception %lu at %06lXh states=%llu\n", exc_vector, this_pc, t);
    else fprintf(stderr, "m68ksim: %s at %06lXh states=%llu\n", how == SIM_INPUT ? "waiting for input" : "timeout", (unsigned long)(m68k_get_reg(NULL, M68K_REG_PC) & M24), t);
    for (i = 0; i < nd; i++) {
        long k;
        fprintf(stderr, "dump %06lX ", (unsigned long)dumps[i][0]);
        for (k = 0; k < dumps[i][1]; k++) fprintf(stderr, "%02X", mem[(dumps[i][0] + k) & M24]);
        fputc('\n', stderr);
    }
    return done == 1 ? 0 : 1;
}

#endif
