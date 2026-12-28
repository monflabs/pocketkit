/* vxsim.c - Casio's FX-870P and VX-4 pocket computers, to run a program under the machine's own
 * ROM: the HD61700 at 921 kHz with its interrupts, RAM (32 KB; 8 or 40 KB for the VX-4), the internal
 * ROM and the 128 KB external one, the 191 x 32 LCD behind its HD44352 controller, the keyboard,
 * and the serial port of the gate array. The processor is in hd61700core.h. The ROM images are
 * Casio's firmware: they are not part of this repository. C99, standard library only.
 *
 *   vxsim [--model fx870p|vx4|vx4-40k] ROMFOLDER < COMMANDS
 *     ROMFOLDER      holds rom0.bin (the internal ROM, 6 KB), rom1.bin (128 KB) and charset.bin (the
 *                    display controller's characters, 2 KB)
 *     --model NAME   the RAM: 32 KB for the FX-870P (the default), 8 KB for the VX-4, and 40 KB
 *                    for the VX-4 with Casio's 32 KB RP-33. The RP-33 is where the ROM looks for
 *                    it, just after the 8 KB: the ROM then says "RAM :  8KB + 32KB"
 *
 * Commands, one per line; addresses have 18 bits, in hexadecimal: the RAM is at 10000 to 1FFFF:
 *   run MS                run for MS milliseconds (decimal)
 *   type TEXT             press and release the keys that type TEXT (to the end of the line)
 *   key NAME...           press and release keys: exe brk cls shift caps bs ins left right up down
 *                         memo ... (KEYS below), or one character
 *   skey NAME...          the same, each after the red S key
 *   hold NAME... / release    press keys until release
 *   load ADDR FILE        put a file in memory
 *   wait ADDR MS          run until the processor reaches the address ADDR (at most MS
 *                         milliseconds): prints "reached states=N" or "not reached"
 *   return MS             run until the program returns to the one that called it with its stack
 *                         as it was at the last wait: prints "returned states=N" (the time when
 *                         it did, perhaps before this command) or "not returned states=N"
 *   text                  the screen, as 4 rows of 32 characters (? for one that is no character)
 *   lcd                   the screen, as 32 rows of 191 dots
 *   dump ADDR LEN         LEN bytes of memory (hexadecimal)
 *   poke ADDR BYTE...     change memory
 *   regs                  the registers
 *   trace FILE|off        write every instruction's address and registers to FILE
 *   watch ADDR FILE|off   write the byte in $16 to FILE each time the processor reaches ADDR
 *   serial FILE           send a file to the machine's serial port
 *   sendto FILE|off       write what the machine sends to its serial port to a file
 *   echo TEXT             print TEXT
 *
 * What is not emulated: the cassette and disk interfaces, the serial port's lines other than the
 * data, the buzzer's sound (the changes of its two pins are counted: "beeps"), the battery's state. */
#include <stdio.h>
#include <ctype.h>
#include "hd61700core.h"

#define HZ 921600

static uint8_t rom0[0x1800], rom1[0x20000], ram[0x10000];
static uint32_t ram_from = 0, ram_to = 0x8000;          /* the RAM, in bank 1 */
static Hd c;
static int beeps;
static FILE *trace, *watch;
static long watch_at = -1;

/* ------------------------------------------------ the LCD controller */

/* Nibbles come one after the other: up to 6 of a command, then its data. The picture is two halves
 * of 96 columns (the second one's last column is the signs beside the display), each 4 rows of
 * characters; a column of a row is two nibbles, the top one first, bit 3 at the top. */
static uint8_t chars[256][16];
static uint8_t cmd[6], half[2][768], lcd_ctl_bits, lcd_byte, cur_mode;
static uint8_t cur_dots[2][16];
static int lcd_n, lcd_at, lcd_second, top_row, char_w = 8, lcd_on;
static int on_period = 8192;                            /* the timer that asks for the ON interrupt */
static int cur_col[2], cur_page[2], cur_row[2], cur_off[2];

static int logic(int op, int x, int y)
{
    switch (op) {
    case 0: x = ~x & y; break;
    case 1: x ^= y; break;
    case 2: case 6: x = 0; break;
    case 3: x &= ~y; break;
    case 4: x = y; break;
    case 5: x |= y; break;
    default: break;
    }
    return x & 15;
}

static void lcd_reset(void)
{
    memset(half, 0, sizeof half);
    memset(cmd, 0, sizeof cmd);
    lcd_n = lcd_at = lcd_second = top_row = lcd_on = 0;
    char_w = 8;
    on_period = 8192;
}

static void lcd_command(int v)
{
    int k = cmd[1] & 1;
    if (lcd_n < 6) cmd[lcd_n++] = (uint8_t)v;
    switch (cmd[0]) {
    case 1: case 2: case 3:                             /* where: column, page, row */
        if (lcd_n == 3) lcd_at = v;
        else if (lcd_n == 4) { lcd_at += (v & 7) << 4; if (lcd_at >= 96) lcd_at -= 32; if (v & 8) lcd_at += 96; }
        else if (lcd_n == 5) lcd_at += 192 * (v & 3);
        lcd_second = 0;
        break;
    case 4: if (lcd_n == 2) lcd_on = v & 1; break;
    case 6: case 7: lcd_at = lcd_second = 0; if (lcd_n == 3) cur_off[k] = v; break;
    case 8: if (lcd_n == 2) { top_row = 48 * (v & 12); char_w = 8 - (v & 3); } break;
    case 9: if (lcd_n == 2) cur_mode = (uint8_t)v; break;
    case 11: lcd_at = 0; break;
    case 13: if (lcd_n == 2) on_period = v == 0 ? 8192 : v < 10 ? 2 << v : v < 12 ? 2048 : 4096; break;
    case 14:
        if (lcd_n == 3) cur_col[k] = v;
        else if (lcd_n == 4) { cur_col[k] += (v & 7) << 4; cur_page[k] = v & 8 ? 96 : 0; }
        else if (lcd_n == 5) cur_row[k] = 192 * (v & 3);
        break;
    default: break;
    }
}

static void lcd_put(int at, int v, int op)
{
    uint8_t *p = &half[cmd[1] & 1][(at + top_row) % 768];
    *p = (uint8_t)logic(op, *p, v);
}

static int lcd_data(int v)
{
    int k = cmd[1] & 1, i, r = 15;
    switch (cmd[0]) {
    case 1:
        lcd_at %= 768;
        if (cmd[1] >> 1 == 7) r = half[k][(lcd_at + top_row) % 768];
        lcd_at++;
        break;
    case 2: lcd_at %= 768; lcd_put(lcd_at ^ 1, v, cmd[1] >> 1); lcd_at++; break;
    case 3: case 7:
        if (!lcd_second) lcd_byte = (uint8_t)v;
        else {
            lcd_byte = (uint8_t)(lcd_byte << 4 | v);
            if (cmd[0] == 7) memcpy(cur_dots[k], chars[lcd_byte], 16);
            else for (i = 0; i < 2 * char_w; i++) { lcd_at %= 768; lcd_put(lcd_at, chars[lcd_byte][i], cmd[1] >> 1); lcd_at++; }
        }
        lcd_second = !lcd_second;
        break;
    case 6: cur_dots[k][(lcd_at++ & 15) ^ 1] = (uint8_t)v; break;
    case 11: chars[0xFC | cmd[2]][(lcd_at++ & 15) ^ 1] = (uint8_t)v; break;
    default: break;
    }
    return r;
}

static int lcd_nibble(Hd *p, int v)
{
    (void)p;
    if (!(lcd_ctl_bits & 0x80)) lcd_reset();            /* no power */
    else if (lcd_ctl_bits & 6) { if (lcd_ctl_bits & 1) lcd_command(v); else return lcd_data(v); }
    return 15;
}

static void lcd_control(Hd *p, int v)
{
    (void)p;
    if (v >= 0) lcd_ctl_bits = (uint8_t)v;
    else lcd_n = 0;                                     /* a new transfer */
}

/* the picture, with the cursors when they are on */
static void lcd_dots(uint8_t dots[32][192], int cursors)
{
    int h, i, k, x, row;
    memset(dots, 0, 32 * 192);
    if (!lcd_on || !(lcd_ctl_bits & 0x80)) return;
    for (h = 0; h < 2; h++) {
        uint8_t pic[768];
        for (i = 0; i < 768; i++) pic[i] = half[h][(i + top_row) % 768];
        if (cursors && (cur_mode & 1))
            for (i = 0; i < 2 * char_w && cur_col[h] + i < 96; i++) {
                k = cur_row[h] + cur_page[h] + cur_col[h] + i;
                pic[k] = (uint8_t)logic(cur_mode >> 1, pic[k], cur_dots[h][(cur_off[h] - cur_col[h] + i) & 15]);
            }
        for (row = 0; row < 4; row++)
            for (x = 0; x < 96 - h; x++)
                for (k = 0; k < 8; k++) dots[row * 8 + k][h * 96 + x] = pic[row * 192 + x * 2 + (k >> 2)] >> (3 - (k & 3)) & 1;
    }
}

/* ------------------------------------------------ the keyboard */

/* Lines KO1 to KO9 (IA bits 0-3; 13: all of them), read in KY */
static uint16_t matrix[10];

static const struct { const char *name; int line; uint16_t bit; } KEYS[] = {
    { "brk", 1, 0x80 },
    { "off", 2, 0x80 }, { "calc", 2, 0x20 }, { "in", 2, 0x40 }, { "down", 2, 0x10 }, { "right", 2, 8 }, { "shift", 2, 4 },
    { "fx", 2, 1 }, { "casl", 2, 2 }, { "x2", 2, 0x4000 }, { "degr", 2, 0x8000 },
    { "memo", 3, 0x80 }, { "out", 3, 0x40 }, { "up", 3, 0x20 }, { "left", 3, 0x10 }, { "ins", 3, 8 }, { "7", 3, 4 },
    { "ln", 3, 1 }, { "log", 3, 2 }, { "mode", 3, 0x4000 }, { "sqr", 3, 0x8000 },
    { "q", 4, 0x80 }, { "e", 4, 0x40 }, { "t", 4, 0x20 }, { "u", 4, 0x10 }, { "o", 4, 8 }, { "eng", 4, 4 },
    { "hyp", 4, 1 }, { "mr", 4, 2 }, { "cos", 4, 0x4000 }, { "sin", 4, 0x8000 },
    { "w", 5, 0x80 }, { "r", 5, 0x40 }, { "y", 5, 0x20 }, { "i", 5, 0x10 }, { "p", 5, 8 }, { "4", 5, 4 },
    { "(", 5, 1 }, { "m+", 5, 2 }, { "tan", 5, 0x4000 }, { ")", 5, 0x8000 },
    { "reset", 6, 0x80 }, { "s", 6, 0x40 }, { "f", 6, 0x20 }, { "h", 6, 0x10 }, { "k", 6, 8 }, { "ans", 6, 4 },
    { "9", 6, 1 }, { "8", 6, 2 }, { "cls", 6, 0x4000 }, { "^", 6, 0x8000 },
    { "a", 7, 0x80 }, { "d", 7, 0x40 }, { "g", 7, 0x20 }, { "j", 7, 0x10 }, { "l", 7, 8 }, { "1", 7, 4 },
    { "6", 7, 1 }, { "5", 7, 2 }, { "/", 7, 0x4000 }, { "bs", 7, 0x8000 },
    { "caps", 8, 0x80 }, { "x", 8, 0x40 }, { "v", 8, 0x20 }, { "n", 8, 0x10 }, { ",", 8, 8 }, { " ", 8, 4 },
    { "3", 8, 1 }, { "2", 8, 2 }, { "-", 8, 0x4000 }, { "*", 8, 0x8000 },
    { "z", 9, 0x80 }, { "c", 9, 0x40 }, { "b", 9, 0x20 }, { "m", 9, 0x10 }, { "=", 9, 8 }, { "0", 9, 4 },
    { "exp", 9, 1 }, { ".", 9, 2 }, { "exe", 9, 0x4000 }, { "+", 9, 0x8000 },
};

static int key_lines(int line)
{
    int v = 0, i;
    if (line >= 1 && line <= 9) return matrix[line];
    if (line == 13) for (i = 1; i < 10; i++) v |= matrix[i];
    return v;
}

static int read_ky(Hd *p) { return (p->ky & 0x0F00) | key_lines(p->r8[R_IA] & 15); }

/* IA bit 7: a key asks for the interrupt; bits 4-5: the ones that do */
static void key_event(void)
{
    static const uint16_t which[4] = { 0, 0x0080, 0x00C0, 0xF0FF };
    int ia = c.r8[R_IA];
    if (c.off && (matrix[1] | matrix[2]) & 0x80) {          /* BRK turns the machine on */
        c.off = 0;
        hd_flag(&c, FL_APO, 0);
    }

    if ((ia & 0x80) && (key_lines(ia & 15) & which[ia >> 4 & 3])) hd_interrupt(&c, 8);
}

/* ------------------------------------------------ the gate array: the serial port */

static uint8_t ga[8], ga_length;
static FILE *ser_in, *ser_out;
static int64_t tx_left, rx_left;                        /* the clocks until the byte is over */
static int rx_byte, stopped;

static int64_t byte_time(void)
{
    static const int rate[8] = { 9600, 4800, 2400, 1200, 600, 300, 150, 75 };
    int bits = 9 + (ga_length & 4 ? 1 : 0) + (ga_length & 16 ? 1 : 0) + (ga_length & 128 ? 1 : 0);
    return (int64_t)HZ * bits / rate[ga[4] & 7];
}

static int ga_read(int k)
{
    int v = ga[k];
    if (k == 2) { ga[3] &= 0xC5; c.ky |= 0x0800; }      /* the byte is read: no error, no request */
    return v;
}

static void ga_write(int k, int v)
{
    switch (k) {
    case 2:
        if (!(ga[4] & 0x80)) break;
        ga[3] &= 0xFE;
        tx_left = byte_time();
        if (v == 0x13) stopped = 1; else if (v == 0x11) stopped = 0;
        if (ser_out) putc(v, ser_out);
        break;
    case 3: if (v & 0x40) ga_length = (uint8_t)v; break;
    case 4: case 5: case 7: ga[k] = (uint8_t)v; break;
    default: break;
    }
}

static void serial(int clocks)
{
    if (tx_left > 0 && (tx_left -= clocks) <= 0) ga[3] |= 1;
    if ((ga[4] & 0x50) != 0x40 || (ga[5] & 4)) return;      /* the receiver is off, or the cassette's */
    if (rx_left > 0) {
        if ((rx_left -= clocks) > 0) return;
        ga[2] = (uint8_t)rx_byte;
        c.ky &= ~0x0800;
        ga[3] |= ga[3] & 2 ? 0x10 : 2;                  /* not read in time: overrun */
    }
    if (ser_in && !stopped) {
        if ((rx_byte = getc(ser_in)) == EOF) { fclose(ser_in); ser_in = NULL; }
        else rx_left = byte_time();
    }
}

/* ------------------------------------------------ memory and the port */

static int in_ram(uint32_t a) { return a >= 0x10000 + ram_from && a < 0x10000 + ram_to; }

static int mem_read(Hd *p, uint32_t a)
{
    (void)p;
    if (in_ram(a)) return ram[a & 0xFFFF];
    if (a < 0x10000) return a >= 0x0C00 ? rom1[a] : rom0[a * 2];
    if (a >= 0x20000 && a < 0x30000) return rom1[a - 0x10000];
    if ((a & 0x3FFF0) == 0x30000) return ga_read(a & 7);
    return 0xFF;
}

static void mem_write(Hd *p, uint32_t a, int v)
{
    (void)p;
    if (in_ram(a)) ram[a & 0xFFFF] = (uint8_t)v;
    else if ((a & 0x3FFF0) == 0x30000) ga_write(a & 7, v);
}

static int mem_word(Hd *p, uint32_t a) { (void)p; return a < 0x0C00 ? rom0[a * 2] | rom0[a * 2 + 1] << 8 : -1; }

/* the port: bits 6 and 7 are the buzzer's; bit 5 low: the printer is ready */
static int port_pins(Hd *p) { return ((p->r8[R_PD] & p->r8[R_PE]) | (0xDF & ~p->r8[R_PE])) & 255; }

static void wrote(Hd *p, int reg)
{
    static int old;
    if (reg == R_PD || reg == R_PE) {
        int v = p->r8[R_PD] & p->r8[R_PE] & 0xC0;
        beeps += v != old;
        old = v;
    } else if (reg == R_IA) key_event();
}

/* ------------------------------------------------ running, and the commands */

static long back = -1;                                  /* where the program that wait stopped at returns to */
static uint64_t back_at;
static uint16_t back_ss;

static long pc_now(void) { return (long)hd_addr(&c, c.serv ? 0 : c.fetch_ua & 3, c.pc); }

/* what the machine's parts do in the time of an instruction */
static void devices(int clocks)
{
    static int pulse, second, on;
    static uint16_t old_ky = 0x0C00;
    int ie = c.r8[R_IE];
    serial(clocks);
    if ((c.ky ^ old_ky) & 0x0800 && !(c.ky & 0x0800) == !(ie & 2)) hd_interrupt(&c, 16);
    old_ky = c.ky;
    if (!(c.ky & 0x0400) == !(ie & 1)) hd_interrupt(&c, 4);
    if ((lcd_ctl_bits & 0xC0) == 0xC0 && (on += clocks) >= on_period) {
        on = 0;
        c.ky ^= 0x0200;
        if (!(c.ky & 0x0200)) hd_interrupt(&c, 1);
    }
    if ((pulse += clocks * (c.r8[R_IA] & 0x40 ? 1 : 256)) >= HZ) {
        pulse -= HZ;
        if (!(c.r8[R_IA] & 0x80)) hd_interrupt(&c, 8);
    }
    if ((second += clocks) >= HZ) {
        second -= HZ;
        if ((++c.r8[R_TM] & 63) == 60) { c.r8[R_TM] = (uint8_t)(c.r8[R_TM] + 4); hd_interrupt(&c, 2); }
    }
}

/* until time `until`, or until the processor is at the address `at` (-1: none): 1 if it is */
static int run_to(uint64_t until, long at)
{
    while (c.cyc < until && !c.stop) {
        uint64_t t = c.cyc;
        long pc = pc_now();
        if (back >= 0 && !back_at && pc == back && c.ss == back_ss) back_at = c.cyc;
        if (at >= 0 && pc == at) return 1;
        if (watch && pc == watch_at) putc(c.m[16], watch);
        if (trace) {
            int i;
            fprintf(trace, "%05lX ", (unsigned long)pc);
            for (i = 0; i < 24; i++) fprintf(trace, "%s%02X", i % 4 ? "" : " ", c.m[i]);
            fprintf(trace, "  ix=%04X iz=%04X us=%04X ss=%04X ua=%02X f=%02X\n", c.ix, c.iz, c.us, c.ss, c.r8[R_UA], c.f);
        }
        hd_step(&c);
        devices((int)(c.cyc - t));
    }
    if (c.stop) {
        printf("stopped: %s %02X at %05lX\n", c.stop, c.op, (unsigned long)c.pc0);
        exit(1);
    }
    return 0;
}

static void run_ms(long ms) { run_to(c.cyc + (uint64_t)ms * HZ / 1000, -1); }

static int press(const char *name)
{
    size_t i;
    for (i = 0; i < sizeof KEYS / sizeof KEYS[0]; i++)
        if (!strcmp(KEYS[i].name, name)) { matrix[KEYS[i].line] |= KEYS[i].bit; return 1; }
    fprintf(stderr, "vxsim: no key %s\n", name);
    return 0;
}

static void tap(const char *name, int shift)
{
    if (shift) tap("shift", 0);
    if (!press(name)) exit(2);
    key_event();
    run_ms(80);
    memset(matrix, 0, sizeof matrix);
    run_ms(80);
}

/* the characters above the letters, with the red S key. A letter is typed by its key: a capital,
 * unless CAPS was pressed. */
static void type_char(int ch)
{
    static const char shifted[] = "!\"#$%&'\\|`@~?{}[]<>;:", keys[] = "qwertyuiopasdfghjkl,=";
    const char *at = strchr(shifted, ch);
    char k[2] = { 0, 0 };
    k[0] = (char)(at ? keys[at - shifted] : tolower(ch));
    tap(k, at != NULL);
}

static void show_lcd(void)
{
    static uint8_t dots[32][192];
    int x, y;
    lcd_dots(dots, 0);
    for (y = 0; y < 32; y++) {
        for (x = 0; x < 191; x++) putchar(dots[y][x] ? '#' : '.');
        putchar('\n');
    }
}

/* the characters, by the ROM's font: 6 columns a character from the space on, at 20000h */
static void show_text(void)
{
    static uint8_t dots[32][192];
    int row, col, x, k, ch;
    lcd_dots(dots, 0);
    for (row = 0; row < 4; row++) {
        char text[33];
        for (col = 0; col < 32; col++) {
            uint8_t g[5] = { 0 };
            for (x = 0; x < 5; x++) for (k = 0; k < 8; k++) g[x] = (uint8_t)(g[x] << 1 | dots[row * 8 + k][col * 6 + x]);
            for (ch = 32; ch < 127; ch++) if (!memcmp(rom1 + 0x10000 + 6 * (ch - 32), g, 5)) break;
            text[col] = (char)(ch < 127 ? ch : '?');
        }
        text[32] = 0;
        printf("%d |%s|\n", row, text);
    }
}

static int load_rom(const char *folder, const char *name, uint8_t *to, size_t n)
{
    char path[1024];
    FILE *f;
    size_t got;
    snprintf(path, sizeof path, "%s/%s", folder, name);
    f = fopen(path, "rb");
    if (!f) { perror(path); return 0; }
    got = fread(to, 1, n, f);
    fclose(f);
    if (got != n) { fprintf(stderr, "vxsim: %s: %lu bytes expected\n", path, (unsigned long)n); return 0; }
    return 1;
}

int main(int argc, char **argv)
{
    static uint8_t font[2048];
    char line[1024];
    const char *folder = NULL;
    FILE *f;
    int i, bad = 0;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--model") && i + 1 < argc) {
            i++;
            if (!strcmp(argv[i], "vx4")) { ram_from = 0x1000; ram_to = 0x3000; }
            else if (!strcmp(argv[i], "vx4-40k")) { ram_from = 0x1000; ram_to = 0xB000; }
            else if (strcmp(argv[i], "fx870p")) bad = 1;
        } else if (argv[i][0] == '-' || folder) bad = 1;
        else folder = argv[i];
    }
    if (bad || !folder) { fputs("usage: vxsim [--model fx870p|vx4|vx4-40k] ROMFOLDER < COMMANDS\n", stderr); return 2; }
    if (!load_rom(folder, "rom0.bin", rom0, sizeof rom0) || !load_rom(folder, "rom1.bin", rom1, sizeof rom1)
        || !load_rom(folder, "charset.bin", font, sizeof font)) return 2;
    for (i = 0; i < 4096; i++) chars[i >> 4][i & 15] = i & 1 ? font[i >> 1] & 15 : font[i >> 1] >> 4;
    c.rb = mem_read;
    c.wb = mem_write;
    c.word = mem_word;
    c.port = port_pins;
    c.wrote = wrote;
    c.keys = read_ky;
    c.lcd = lcd_nibble;
    c.lcd_ctl = lcd_control;
    c.ky = 0x0C00;
    c.f = FL_SW;                                        /* the power switch is on */
    ga[0] = ga[1] = ga[5] = ga[7] = 0xFF;
    ga[3] = 5;
    ga[6] = ram_from ? 0x80 : 0;
    while (fgets(line, sizeof line, stdin)) {
        char *com, *arg, *p;
        line[strcspn(line, "\r\n")] = 0;
        for (com = line; *com == ' '; com++) { }
        if (!*com || *com == '#') continue;
        for (arg = com; *arg && *arg != ' '; arg++) { }
        if (*arg) *arg++ = 0;
        if (!strcmp(com, "run")) run_ms(strtol(arg, NULL, 10));
        else if (!strcmp(com, "echo")) puts(arg);
        else if (!strcmp(com, "type")) for (p = arg; *p; p++) type_char((unsigned char)*p);
        else if (!strcmp(com, "key")) for (p = strtok(arg, " "); p; p = strtok(NULL, " ")) tap(p, 0);
        else if (!strcmp(com, "skey")) for (p = strtok(arg, " "); p; p = strtok(NULL, " ")) tap(p, 1);
        else if (!strcmp(com, "hold")) { for (p = strtok(arg, " "); p; p = strtok(NULL, " ")) press(p); key_event(); }
        else if (!strcmp(com, "release")) memset(matrix, 0, sizeof matrix);
        else if (!strcmp(com, "text")) show_text();
        else if (!strcmp(com, "lcd")) show_lcd();
        else if (!strcmp(com, "regs")) {
            printf("%05lX ", (unsigned long)pc_now());
            for (i = 0; i < 32; i++) printf("%s%02X", i % 4 ? "" : " ", c.m[i]);
            printf(" ix=%04X iy=%04X iz=%04X us=%04X ss=%04X sx=%d sy=%d sz=%d ua=%02X ia=%02X ie=%02X ib=%02X f=%02X off=%d states=%llu beeps=%d\n",
                   c.ix, c.iy, c.iz, c.us, c.ss, c.s[0], c.s[1], c.s[2], c.r8[R_UA], c.r8[R_IA], c.r8[R_IE], c.r8[R_IB], c.f, c.off,
                   (unsigned long long)c.cyc, beeps);
        } else if (!strcmp(com, "trace")) {
            if (trace) fclose(trace);
            trace = strcmp(arg, "off") ? fopen(arg, "w") : NULL;
        } else if (!strcmp(com, "watch")) {
            if (watch) fclose(watch);
            watch = NULL;
            watch_at = strtol(arg, &p, 16);
            while (*p == ' ') p++;
            if (*p && strcmp(p, "off")) watch = fopen(p, "wb");
        } else if (!strcmp(com, "serial")) {
            if (ser_in) fclose(ser_in);
            ser_in = fopen(arg, "rb");
            if (!ser_in) { perror(arg); return 2; }
        } else if (!strcmp(com, "sendto")) {
            if (ser_out) fclose(ser_out);
            ser_out = strcmp(arg, "off") ? fopen(arg, "wb") : NULL;
        } else if (!strcmp(com, "return")) {
            if (back < 0) { fputs("vxsim: return without wait\n", stderr); return 2; }
            if (!back_at) run_to(c.cyc + (uint64_t)strtoull(arg, NULL, 10) * HZ / 1000, back);
            printf("%s states=%llu\n", back_at ? "returned" : "not returned", (unsigned long long)(back_at ? back_at : c.cyc));
        } else if (!strcmp(com, "wait")) {
            long at = strtol(arg, &p, 16), ms = strtol(p, NULL, 10);
            if (run_to(c.cyc + (uint64_t)ms * HZ / 1000, at)) {
                uint32_t sp = hd_addr(&c, c.r8[R_UA] >> 2, c.ss);
                back = ((mem_read(&c, sp) | mem_read(&c, sp + 1) << 8) + 1) & 0xFFFF;
                back_ss = (uint16_t)(c.ss + 2);
                back_at = 0;
                printf("reached states=%llu\n", (unsigned long long)c.cyc);
            } else puts("not reached");
        } else if (!strcmp(com, "dump")) {
            long at = strtol(arg, &p, 16), n = strtol(p, NULL, 16), k;
            printf("dump %05lX ", (unsigned long)at);
            for (k = 0; k < n; k++) printf("%02X", mem_read(&c, (uint32_t)(at + k) & 0x3FFFF));
            putchar('\n');
        } else if (!strcmp(com, "poke")) {
            long at = strtol(arg, &p, 16);
            while (*p) { char *q; long v = strtol(p, &q, 16); if (q == p) break; mem_write(&c, (uint32_t)at++ & 0x3FFFF, (int)v); p = q; }
        } else if (!strcmp(com, "load")) {
            long at = strtol(arg, &p, 16), n = 0;
            int b;
            while (*p == ' ') p++;
            f = fopen(p, "rb");
            if (!f) { perror(p); return 2; }
            while ((b = getc(f)) != EOF) mem_write(&c, (uint32_t)(at + n++) & 0x3FFFF, b);
            printf("loaded %ld bytes\n", n);
            fclose(f);
        } else { fprintf(stderr, "vxsim: unknown command: %s\n", com); return 2; }
        fflush(stdout);
    }
    return 0;
}
