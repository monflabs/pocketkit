/* z1sim.c - Casio's Z-1 family of pocket computers (FX-890P, Z-1, Z-1GR), to run a program
 * under the machine's own ROM: an 80C188EB at 3.6864 MHz with its timers and interrupt
 * controller, RAM, the 128 KB ROM at E0000h, the 192 x 32 LCD behind its HD66108 controller,
 * the keyboard matrix, and the decimal arithmetic chip that the ROM calculates with. The
 * processor is in i86core.h. The ROM image is Casio's firmware: it is not part of this
 * repository. C99, standard library only.
 *
 *   z1sim [--model fx890p|z1|z1gr] [--module 8|32] ROM.bin < COMMANDS
 *     --model NAME   the RAM: 64 KB for the FX-890P (the default), 32 KB for the Z-1 and Z-1GR
 *     --module KB    and that of a memory module: 8 or 32
 *
 * Commands, one per line; numbers are hexadecimal unless said otherwise:
 *   run MS                run for MS milliseconds (decimal)
 *   type TEXT             press and release the keys that type TEXT (to the end of the line)
 *   key NAME...           press and release keys: ret brk cls menu cal caps bs del ins left right up
 *                         down tab ... (KEYS below), or one character
 *   skey NAME...          the same with SHIFT held
 *   hold NAME... / release    press keys until release
 *   load ADDR FILE        put a file in memory at the linear address ADDR
 *   wait ADDR MS          run until the processor reaches the linear address ADDR (at most MS
 *                         milliseconds): prints "reached states=N" or "not reached"
 *   return MS             run until the program returns to the one that called it with its stack
 *                         as it was at the last wait: prints "returned states=N" (the time when
 *                         it did, perhaps before this command) or "not returned states=N"
 *   text                  the screen, as 4 rows of 32 characters (? for one that is no character)
 *   lcd                   the screen, as 32 rows of 192 dots
 *   dump ADDR LEN         LEN bytes of memory
 *   poke ADDR BYTE...     change memory
 *   regs                  the registers
 *   trace FILE|off        write every instruction's address and registers to FILE
 *   ports on|off          write the accesses to ports that the emulator does not know to stderr
 *   watch INT|off         write each INT instruction with its registers to stderr
 *   console FILE|off      write the characters that programs show (INT 41h, function 1) to FILE
 *   serial FILE           send a file to the machine's serial port (BLOAD "COM0:" reads it)
 *   sendto FILE|off       write what the machine sends to its serial port to a file
 *   echo TEXT             print TEXT
 *
 * What is not emulated: the printer and the disk (never ready), the serial port's lines other
 * than the data, the buzzer's sound (its writes are counted: "beeps"), the battery's state, and
 * the power switch. */
#include <stdio.h>
#include <ctype.h>
#include "i86core.h"

#define HZ 3686400

static uint8_t rom[0x20000];
static I86 c;
static uint32_t chip_size[3] = { 0x8000, 0x8000, 0 };   /* the RAM's three chips, see ram() */
static uint8_t chips[3][0x8000];
static int log_ports, log_ints, beeps;
static FILE *trace, *console;

/* ------------------------------------------------ the LCD controller, at A0000h */

static uint8_t lcd_index, lcd_fcr, lcd_x, lcd_y;
static uint8_t lcd_ram[32][65];                         /* [x][y] */
static uint8_t dots[32][192];

/* A0000h: the number of a register; A0001h: its value. Register 0 is the display memory at
 * (x, y), which then moves in x or in y (FCR bit 7); FCR bit 6: 6 dots in a byte, else 8. The
 * panel is two halves of 96 dots: y 0-31 the left one, y 32-63 the right one. */
static void lcd_write(uint32_t a, int v)
{
    int k, n, x, y;
    if (!(a & 1)) { lcd_index = (uint8_t)v; return; }
    switch (lcd_index & 7) {
    case 0:
        if (lcd_x < 32 && lcd_y < 65) {
            lcd_ram[lcd_x][lcd_y] = (uint8_t)v;
            n = lcd_fcr & 0x40 ? 6 : 8;
            x = (n == 6 ? (lcd_x - 6) * 6 : lcd_x * 8 - 36);
            y = lcd_y & 31;
            if (lcd_y < 64)
                for (k = 0; k < n; k++)
                    if (x + k >= 0 && x + k < 96) dots[y][(lcd_y >> 5) * 96 + x + k] = v >> (n - 1 - k) & 1;
        }
        if (lcd_fcr & 0x80) lcd_x = (lcd_x + 1) & 31; else lcd_y++;
        break;
    case 1: lcd_x = (uint8_t)v; break;
    case 2: lcd_y = (uint8_t)v; break;
    case 3: lcd_fcr = (uint8_t)v; break;
    default: break;
    }
}

/* ------------------------------------------------ the arithmetic chip */

/* X at 400h-408h, Y at 410h-418h: a mantissa of 14 decimal digits (7 bytes, the lowest first),
 * then an exponent and a sign byte, calculated with as 4 digits. Port 220h: an operation, on X
 * and Y; its result goes to the register T. Port 221h: T to X or Y, clear, exchange, and what is
 * read at 400h: X, or the result of the last operation. */
static uint8_t bcd_op, bcd_t[9];
static int bcd_mapped, bcd_carry, bcd_zero;

static int bcd_part(uint8_t *r, const uint8_t *a, const uint8_t *b, int n, int sub, int cy)
{
    int i;
    for (i = 0; i < n; i++) {
        int x = (a[i] >> 4) * 10 + (a[i] & 15), y = b ? (b[i] >> 4) * 10 + (b[i] & 15) : 0, v;
        v = sub ? x - y - cy : x + y + cy;
        cy = v < 0 || v > 99;
        if (v < 0) v += 100;
        v %= 100;
        r[i] = (uint8_t)(v / 10 << 4 | v % 10);
    }
    return cy;
}

static void bcd_result(uint8_t *r, int shift)
{
    const uint8_t *x = chips[0] + (bcd_op & 2 ? 0x410 : 0x400), *y = chips[0] + (bcd_op & 2 ? 0x400 : 0x410);
    static const uint8_t one[2] = { 1, 0 };
    uint8_t five[1];
    int sub = bcd_op & 1, i;
    memcpy(r, x, 9);
    five[0] = 5;
    bcd_carry = 0;
    if ((bcd_op & 0x30) == 0 && !(shift && (bcd_op & 8))) bcd_carry = bcd_part(r, x, y, 7, sub, 0);
    switch (bcd_op >> 4 & 7) {
    case 0: bcd_part(r + 7, x + 7, y + 7, 2, sub, 0); break;
    case 1: case 3: bcd_part(r + 7, x + 7, one, 2, sub, 0); break;
    case 2: bcd_part(r + 8, x + 8, five, 1, sub, 0); break;
    default: break;
    }
    for (bcd_zero = 1, i = 0; i < 7; i++) if (r[i]) bcd_zero = 0;
    if (shift && (bcd_op & 8)) {
        if (bcd_op & 4) {
            for (i = 0; i < 6; i++) r[i] = (uint8_t)(x[i] >> 4 | x[i + 1] << 4);
            r[6] = x[6] >> 4;
        } else {
            for (i = 6; i > 0; i--) r[i] = (uint8_t)(x[i] << 4 | x[i - 1] >> 4);
            r[0] = (uint8_t)(x[0] << 4);
        }
    }
}

static void bcd_command(int v)
{
    uint8_t *r = chips[0] + (v & 1 ? 0x410 : 0x400);
    int i;
    if ((v & 0x0E) == 0x04) memcpy(r, bcd_t, 9);
    else if ((v & 0x0E) == 0x08) bcd_mapped = 1;
    else if ((v & 0x0E) == 0x0E) bcd_mapped = 0;
    if (v & 0x10) memset(r, 0, 9);
    if (v & 0x80) for (i = 0; i < 9; i++) { uint8_t t = chips[0][0x400 + i]; chips[0][0x400 + i] = chips[0][0x410 + i]; chips[0][0x410 + i] = t; }
}

/* ------------------------------------------------ the keyboard */

/* The matrix: 12 lines (port 200h, a bit for each), read at port 202h; 8000h: no key */
static uint16_t matrix[12], strobe;

static const struct { const char *name; int line, bit; } KEYS[] = {
    { "brk", 0, 0 },
    { "tab", 1, 1 }, { "q", 1, 2 }, { "reset", 1, 3 }, { "a", 1, 4 }, { "caps", 1, 5 }, { "z", 1, 6 },
    { "w", 2, 1 }, { "e", 2, 2 }, { "s", 2, 3 }, { "d", 2, 4 }, { "x", 2, 5 }, { "c", 2, 6 }, { "srch", 2, 7 }, { "in", 2, 8 },
    { "r", 3, 1 }, { "t", 3, 2 }, { "f", 3, 3 }, { "g", 3, 4 }, { "v", 3, 5 }, { "b", 3, 6 }, { "out", 3, 7 }, { "calc", 3, 8 },
    { "y", 4, 1 }, { "u", 4, 2 }, { "h", 4, 3 }, { "j", 4, 4 }, { "n", 4, 5 }, { "m", 4, 6 }, { " ", 4, 7 }, { "=", 4, 8 },
    { "i", 5, 1 }, { "o", 5, 2 }, { "k", 5, 3 }, { "l", 5, 4 }, { ",", 5, 5 }, { "ins", 5, 6 }, { "left", 5, 7 }, { "down", 5, 8 },
    { "p", 6, 1 }, { "2nd", 6, 2 }, { ";", 6, 3 }, { ":", 6, 4 }, { "up", 6, 5 }, { "del", 6, 6 }, { "right", 6, 7 }, { "0", 6, 8 },
    { "menu", 7, 1 }, { "log", 7, 2 }, { "mr", 7, 3 }, { "7", 7, 4 }, { "4", 7, 5 }, { "1", 7, 6 }, { ".", 7, 7 }, { "exp", 7, 8 }, { "ret", 7, 9 },
    { "cal", 8, 1 }, { "ln", 8, 2 }, { "m+", 8, 3 }, { "8", 8, 4 }, { "5", 8, 5 }, { "2", 8, 6 }, { "3", 8, 7 }, { "+", 8, 8 }, { "-", 8, 9 },
    { "degr", 9, 1 }, { "sin", 9, 2 }, { "(", 9, 3 }, { ")", 9, 4 }, { "9", 9, 5 }, { "6", 9, 6 }, { "*", 9, 7 }, { "/", 9, 8 }, { "bs", 9, 9 },
    { "sqr", 10, 1 }, { "x2", 10, 2 }, { "eng", 10, 3 }, { "cls", 10, 4 }, { "cos", 10, 5 }, { "^", 10, 6 }, { "ans", 10, 7 }, { "tan", 10, 9 },
    { "shift", 11, 11 },
};

/* ------------------------------------------------ the 80C188EB's own peripherals */

enum { V_TMR0 = 8, V_INT0 = 12, V_TMR1 = 18, V_TMR2 = 19, V_RX = 20 };

static uint16_t pcb[128];                               /* its registers, at ports 00h-FFh */
static uint32_t pending;                                /* a bit for each interrupt type */
static uint32_t in_service;
static uint64_t timer_at;                               /* the time that the timers are counted to */

#define T_CNT(n) pcb[(0x30 + 8 * (n)) >> 1]
#define T_CMPA(n) pcb[(0x32 + 8 * (n)) >> 1]
#define T_CMPB(n) pcb[(0x34 + 8 * (n)) >> 1]
#define T_CON(n) pcb[(0x36 + 8 * (n)) >> 1]

/* timer n counts one; 1 if it reached its maximum */
static int timer_tick(int n)
{
    int con = T_CON(n), b = n < 2 && (con & 2) && (con & 0x1000);
    uint16_t top = b ? T_CMPB(n) : T_CMPA(n);
    if (!(con & 0x8000)) return 0;
    if (++T_CNT(n) != top) return 0;
    T_CNT(n) = 0;
    T_CON(n) |= 0x20;                                   /* MC */
    if (con & 0x2000) pending |= 1u << (n == 0 ? V_TMR0 : n == 1 ? V_TMR1 : V_TMR2);
    if (n < 2 && (con & 2)) T_CON(n) ^= 0x1000;         /* the other maximum */
    if (!(con & 1) && !(n < 2 && (con & 2) && !b)) T_CON(n) &= 0x7FFF;      /* once only */
    return 1;
}

static void timers(void)                                /* every 4 clocks */
{
    while (timer_at + 4 <= c.cyc) {
        int t2;
        timer_at += 4;
        t2 = timer_tick(2);
        if (!(T_CON(0) & 4) && (!(T_CON(0) & 8) || t2)) timer_tick(0);
        if (!(T_CON(1) & 4) && (!(T_CON(1) & 8) || t2)) timer_tick(1);
    }
}

/* The serial port: a file received, a byte every 10 bits of the rate that the ROM set, while the
 * machine has not sent XOFF; what it sends is written to a file at once. */
static FILE *ser_in, *ser_out;
static uint8_t ser_byte;
static int ser_full, ser_stopped;
static uint64_t ser_at;

static void serial(void)
{
    int b;
    if (!ser_in || ser_stopped || c.cyc < ser_at || !(pcb[0x64 >> 1] & 0x20)) return;   /* REN */
    ser_at = c.cyc + 80u * ((pcb[0x60 >> 1] & 0x7FFF) + 1u);
    if ((b = getc(ser_in)) == EOF) { fclose(ser_in); ser_in = NULL; return; }
    ser_byte = (uint8_t)b;
    if (ser_full) pcb[0x66 >> 1] |= 4;                  /* the last one was not read: overrun */
    ser_full = 1;
    pending |= 1u << V_RX;
}

static void serial_send(int v)
{
    if (v == 0x13) ser_stopped = 1;
    else if (v == 0x11) ser_stopped = 0;
    if (ser_out) putc(v, ser_out);
}

/* the mask bit is in each source's control register (IMASK, port 08h, shows the same bits) */
static int masked(int v) { return pcb[(v == V_INT0 ? 0x18 : v == V_RX ? 0x14 : 0x12) >> 1] & 8; }

static void interrupts(void)
{
    static const int order[] = { V_TMR0, V_TMR1, V_TMR2, V_RX, V_INT0 };
    int i;
    if (!pending || c.inhibit || !(c.flags & F_I)) return;
    for (i = 0; i < 5; i++) {
        int v = order[i];
        if (!(pending >> v & 1) || (in_service >> v & 1) || masked(v)) continue;
        pending &= ~(1u << v);
        in_service |= 1u << v;
        i86_int(&c, v);
        return;
    }
}

static int port_byte(int port)
{
    int v = 0, i;
    if (port < 0x100) {
        if (port == 0x5A) return 0x84;                  /* port 2's pins */
        if (port == 0x66) {                             /* S0STS: received, ready to send; reading clears the errors */
            v = (ser_full ? 0x40 : 0) | 0x28 | (pcb[0x66 >> 1] & 4);
            pcb[0x66 >> 1] = 0;
            return v;
        }
        if (port == 0x68) { ser_full = 0; return ser_byte; }
        return pcb[port >> 1] >> (port & 1 ? 8 : 0) & 255;
    }
    switch (port) {
    case 0x202: case 0x203:
        for (i = 0; i < 12; i++) if (strobe >> i & 1) v |= matrix[i];
        if (!v) v = 0x8000;
        return port & 1 ? v >> 8 : v & 255;
    case 0x220: { uint8_t r[9]; bcd_result(r, 0); return (bcd_zero ? 0x40 : 0) | bcd_carry; }
    default: break;
    }
    if (log_ports) fprintf(stderr, "in  %04X at %04X:%04X\n", port, c.s[CS], c.ip0);
    return 0;
}

static void port_byte_out(int port, int v)
{
    switch (port) {
    case 0x200: strobe = (uint16_t)((strobe & 0xFF00) | v); return;
    case 0x201: strobe = (uint16_t)((strobe & 0xFF) | v << 8); return;
    case 0x206: beeps += v == 3; return;
    case 0x220: bcd_op = (uint8_t)v; bcd_result(bcd_t, 1); return;
    case 0x221: bcd_command(v); return;
    default: break;
    }
    if (log_ports) fprintf(stderr, "out %04X, %02X at %04X:%04X\n", port, v, c.s[CS], c.ip0);
}

static int port_in(I86 *p, int port, int size)
{
    (void)p;
    timers();
    return size == 2 ? port_byte(port) | port_byte(port + 1) << 8 : port_byte(port);
}

static void port_out(I86 *p, int port, int v, int size)
{
    (void)p;
    timers();
    if (port < 0x100) {
        uint16_t *r = &pcb[port >> 1];
        int old = *r;
        *r = (uint16_t)(size == 2 || !(port & 1) ? v : (v & 255) << 8 | (*r & 255));    /* a byte written: a whole word */
        if (port == 2) {                                /* EOI: the one in service, or a given one */
            if (v & 0x8000) in_service = 0; else in_service &= ~(1u << (v & 31));
        } else if (port == 0x36 || port == 0x3E || port == 0x46) {
            if (!(v & 0x4000)) *r = (uint16_t)((*r & 0x7FFF) | (old & 0x8000));         /* EN needs INH */
            *r &= 0xBFFF;
        } else if (port == 0x6A) serial_send(v & 255);
        else if (port == 0x08) {                      /* IMASK */
            pcb[0x12 >> 1] = (uint16_t)((pcb[0x12 >> 1] & ~8) | (v & 1) << 3);
            pcb[0x18 >> 1] = (uint16_t)((pcb[0x18 >> 1] & ~8) | (v & 0x10) >> 1);
        } else if (log_ports && port != 0xB8) fprintf(stderr, "out %04X, %04X at %04X:%04X\n", port, v, c.s[CS], c.ip0);
        return;
    }
    port_byte_out(port, v & 255);
    if (size == 2) port_byte_out(port + 1, v >> 8 & 255);
}

/* ------------------------------------------------ memory */

/* The RAM is up to three chips, each behind a chip select whose range the ROM sets: 32 KB, the
 * FX-890P's other 32 KB, and the memory module's (8 or 32 KB). A chip repeats all over its range:
 * the ROM finds the sizes so, and then sets the ranges one after the other. */
static uint8_t *ram(uint32_t a)
{
    static const int regs[3] = { 0xA0, 0x80, 0x84 };
    int i;
    for (i = 0; i < 3; i++) {
        uint32_t from = (uint32_t)(pcb[regs[i] >> 1] & 0xFFC0) << 4, to = (uint32_t)(pcb[(regs[i] + 2) >> 1] & 0xFFC0) << 4;
        if (chip_size[i] && (pcb[(regs[i] + 2) >> 1] & 8) && a >= from && a < to) return &chips[i][(a - from) & (chip_size[i] - 1)];
    }
    return NULL;
}

static int mem_read(I86 *p, uint32_t a)
{
    uint8_t *r;
    (void)p;
    if (a >= 0xE0000) return rom[a - 0xE0000];
    if (bcd_mapped && a >= 0x400 && a <= 0x418) {
        uint8_t t[9];
        bcd_result(t, 0);
        return (a & 15) < 9 ? t[a & 15] : 0;
    }
    if ((r = ram(a)) != NULL) return *r;
    if (a >= 0xA0000 && a < 0xB0000) return a & 1 ? 0 : lcd_index;
    return a & 255;                                     /* nothing there */
}

static void mem_write(I86 *p, uint32_t a, int v)
{
    uint8_t *r = ram(a);
    (void)p;
    if (r) *r = (uint8_t)v;
    else if (a >= 0xA0000 && a < 0xB0000) lcd_write(a, v);
}

static int soft_int(I86 *p, int n)
{
    if (console && n == 0x41 && p->r[AX] >> 8 == 1) putc((p->r[DX] & 255) == 13 ? 10 : p->r[DX] & 255, console);
    if (log_ints)
        fprintf(stderr, "int %02X ax=%04X bx=%04X cx=%04X dx=%04X si=%04X di=%04X ds=%04X es=%04X at %04X:%04X\n", n,
                p->r[AX], p->r[BX], p->r[CX], p->r[DX], p->r[SI], p->r[DI], p->s[DS], p->s[ES], p->s[CS], p->ip0);
    return 0;
}

/* ------------------------------------------------ running, and the commands */

/* the program that wait stopped at, as CALL runs one: the address its IRET goes to, and when it did */
static long back = -1;
static uint64_t back_at;

/* until time `until`, or until the processor is at the address `at` (-1: none): 1 if it is */
static int run_to(uint64_t until, long at)
{
    while (c.cyc < until && !c.stop) {
        if (back >= 0 && !back_at && (long)i86_lin(c.s[CS], c.ip) == back) back_at = c.cyc;
        if (at >= 0 && (long)i86_lin(c.s[CS], c.ip) == at) return 1;
        if (c.halted) c.cyc += 4;
        else {
            if (trace)
                fprintf(trace, "%04X:%04X ax=%04X bx=%04X cx=%04X dx=%04X si=%04X di=%04X bp=%04X sp=%04X ds=%04X es=%04X ss=%04X\n",
                        c.s[CS], c.ip, c.r[AX], c.r[BX], c.r[CX], c.r[DX], c.r[SI], c.r[DI], c.r[BP], c.r[SP], c.s[DS], c.s[ES], c.s[SS]);
            i86_step(&c);
        }
        timers();
        serial();
        interrupts();
    }
    if (c.stop) {
        printf("stopped: %s at %04X:%04X\n", c.stop, c.s[CS], c.ip0);
        exit(1);
    }
    return 0;
}

static void run_ms(long ms) { run_to(c.cyc + (uint64_t)ms * (HZ / 1000), -1); }

static void key_event(void) { pending |= 1u << V_INT0; }

static int press(const char *name)
{
    size_t i;
    for (i = 0; i < sizeof KEYS / sizeof KEYS[0]; i++)
        if (!strcmp(KEYS[i].name, name)) { matrix[KEYS[i].line] |= (uint16_t)(1 << KEYS[i].bit); return 1; }
    fprintf(stderr, "z1sim: no key %s\n", name);
    return 0;
}

static void release_all(void) { memset(matrix, 0, sizeof matrix); }

static void tap(const char *name, int shift)
{
    if (shift) press("shift");
    if (!press(name)) exit(2);
    key_event();
    run_ms(60);
    release_all();
    key_event();
    run_ms(60);
}

/* the characters above the letters, with SHIFT, as the ROM gives them. A letter is typed by
 * its key: a capital, unless CAPS was pressed. */
static void type_char(int ch)
{
    static const char shifted[] = "!\"#$%&'\\|`@~?{}[]<>_", keys[] = "qwertyuiopasdfghjkl;";
    const char *at = strchr(shifted, ch);
    char k[2] = { 0, 0 };
    k[0] = (char)(at ? keys[at - shifted] : tolower(ch));
    tap(k, at != NULL);
}

static void show_lcd(void)
{
    int x, y;
    for (y = 0; y < 32; y++) {
        for (x = 0; x < 192; x++) putchar(dots[y][x] ? '#' : '.');
        putchar('\n');
    }
}

/* the characters, by the ROM's own font: 8 rows of 6 dots from the space on, found by its 0 */
static void show_text(void)
{
    static const uint8_t zero[8] = { 0x1C, 0x22, 0x26, 0x2A, 0x32, 0x22, 0x1C, 0 };
    const uint8_t *font = NULL;
    int row, col, y, x, ch;
    long i;
    for (i = 0x100; i < 0x2000 && !font; i++) if (!memcmp(rom + i, zero, 8)) font = rom + i - 8 * ('0' - ' ');
    if (!font) { puts("no font"); return; }
    for (row = 0; row < 4; row++) {
        char text[33];
        for (col = 0; col < 32; col++) {
            uint8_t g[8];
            for (y = 0; y < 8; y++)
                for (g[y] = 0, x = 0; x < 6; x++) g[y] = (uint8_t)(g[y] << 1 | dots[row * 8 + y][col * 6 + x]);
            for (ch = 32; ch < 127; ch++) if (!memcmp(font + 8 * (ch - 32), g, 8)) break;
            if (ch == 127 && g[7] == 0x3F)                          /* the cursor is on it */
                for (ch = 32; ch < 127; ch++) if (!memcmp(font + 8 * (ch - 32), g, 7)) break;
            text[col] = (char)(ch < 127 ? ch : '?');
        }
        text[32] = 0;
        printf("%d |%s|\n", row, text);
    }
}

int main(int argc, char **argv)
{
    char line[1024];
    const char *image = NULL;
    FILE *f;
    int i;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--model") && i + 1 < argc) chip_size[1] = !strcmp(argv[++i], "fx890p") ? 0x8000 : 0;
        else if (!strcmp(argv[i], "--module") && i + 1 < argc) chip_size[2] = (uint32_t)strtoul(argv[++i], NULL, 10) * 1024;
        else if (argv[i][0] == '-' || image) { image = NULL; break; }
        else image = argv[i];
    }
    if (!image || (chip_size[2] && chip_size[2] != 8192 && chip_size[2] != 32768)) { fputs("usage: z1sim [--model fx890p|z1|z1gr] [--module 8|32] ROM.bin < COMMANDS\n", stderr); return 2; }
    f = fopen(image, "rb");
    if (!f) { perror(image); return 2; }
    if (fread(rom, 1, 0x20000, f) != 0x20000) { fprintf(stderr, "z1sim: %s: 128 KB expected\n", image); return 2; }
    fclose(f);
    c.level = 1;
    c.bus8 = 1;
    c.rb = mem_read;
    c.wb = mem_write;
    c.in = port_in;
    c.out = port_out;
    c.hook_int = soft_int;
    c.s[CS] = 0xFFFF;
    c.flags = 2;
    pcb[0x12 >> 1] = pcb[0x18 >> 1] = 15;               /* the interrupts are masked */
    while (fgets(line, sizeof line, stdin)) {
        char *cmd, *arg, *p;
        line[strcspn(line, "\r\n")] = 0;
        for (cmd = line; *cmd == ' '; cmd++) { }
        if (!*cmd || *cmd == '#') continue;
        for (arg = cmd; *arg && *arg != ' '; arg++) { }
        if (*arg) *arg++ = 0;
        if (!strcmp(cmd, "run")) run_ms(strtol(arg, NULL, 10));
        else if (!strcmp(cmd, "echo")) puts(arg);
        else if (!strcmp(cmd, "type")) for (p = arg; *p; p++) type_char((unsigned char)*p);
        else if (!strcmp(cmd, "key")) for (p = strtok(arg, " "); p; p = strtok(NULL, " ")) tap(p, 0);
        else if (!strcmp(cmd, "skey")) for (p = strtok(arg, " "); p; p = strtok(NULL, " ")) tap(p, 1);
        else if (!strcmp(cmd, "hold")) { for (p = strtok(arg, " "); p; p = strtok(NULL, " ")) press(p); key_event(); }
        else if (!strcmp(cmd, "release")) { release_all(); key_event(); }
        else if (!strcmp(cmd, "text")) show_text();
        else if (!strcmp(cmd, "lcd")) show_lcd();
        else if (!strcmp(cmd, "ports")) log_ports = !strcmp(arg, "on");
        else if (!strcmp(cmd, "watch")) log_ints = strcmp(arg, "off") != 0;
        else if (!strcmp(cmd, "regs"))
            printf("%04X:%04X ax=%04X bx=%04X cx=%04X dx=%04X si=%04X di=%04X bp=%04X sp=%04X ds=%04X es=%04X ss=%04X f=%04X halt=%d states=%llu beeps=%d\n",
                   c.s[CS], c.ip, c.r[AX], c.r[BX], c.r[CX], c.r[DX], c.r[SI], c.r[DI], c.r[BP], c.r[SP], c.s[DS], c.s[ES], c.s[SS], c.flags, c.halted,
                   (unsigned long long)c.cyc, beeps);
        else if (!strcmp(cmd, "trace")) {
            if (trace) fclose(trace);
            trace = strcmp(arg, "off") ? fopen(arg, "w") : NULL;
        } else if (!strcmp(cmd, "serial")) {
            if (ser_in) fclose(ser_in);
            ser_in = fopen(arg, "rb");
            if (!ser_in) { perror(arg); return 2; }
        } else if (!strcmp(cmd, "sendto")) {
            if (ser_out) fclose(ser_out);
            ser_out = strcmp(arg, "off") ? fopen(arg, "wb") : NULL;
        } else if (!strcmp(cmd, "console")) {
            if (console) fclose(console);
            console = strcmp(arg, "off") ? fopen(arg, "wb") : NULL;
        } else if (!strcmp(cmd, "return")) {
            if (back < 0) { fputs("z1sim: return without wait\n", stderr); return 2; }
            if (!back_at) run_to(c.cyc + (uint64_t)strtoull(arg, NULL, 10) * (HZ / 1000), back);
            printf("%s states=%llu\n", back_at ? "returned" : "not returned", (unsigned long long)(back_at ? back_at : c.cyc));
        } else if (!strcmp(cmd, "wait")) {
            long at = strtol(arg, &p, 16), ms = strtol(p, NULL, 10);
            if (run_to(c.cyc + (uint64_t)ms * (HZ / 1000), at)) {
                uint32_t sp = i86_lin(c.s[SS], c.r[SP]);
                back = (long)i86_lin(mem_read(&c, sp + 2) | mem_read(&c, sp + 3) << 8, mem_read(&c, sp) | mem_read(&c, sp + 1) << 8);
                back_at = 0;
                printf("reached states=%llu\n", (unsigned long long)c.cyc);
            }
            else puts("not reached");
        } else if (!strcmp(cmd, "dump")) {
            long at = strtol(arg, &p, 16), n = strtol(p, NULL, 16), k;
            printf("dump %05lX ", (unsigned long)at);
            for (k = 0; k < n; k++) printf("%02X", mem_read(&c, (uint32_t)(at + k) & 0xFFFFF));
            putchar('\n');
        } else if (!strcmp(cmd, "poke")) {
            long at = strtol(arg, &p, 16);
            while (*p) { char *q; long v = strtol(p, &q, 16); if (q == p) break; mem_write(&c, (uint32_t)at++ & 0xFFFFF, (int)v); p = q; }
        } else if (!strcmp(cmd, "load")) {
            long at = strtol(arg, &p, 16);
            while (*p == ' ') p++;
            f = fopen(p, "rb");
            if (!f) { perror(p); return 2; }
            { long n = 0; int b; while ((b = getc(f)) != EOF) { mem_write(&c, (uint32_t)(at + n) & 0xFFFFF, b); n++; } printf("loaded %ld bytes\n", n); }
            fclose(f);
        } else { fprintf(stderr, "z1sim: unknown command: %s\n", cmd); return 2; }
        fflush(stdout);
    }
    return 0;
}
