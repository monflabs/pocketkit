/*
 * rt850 — headless PC-G850VS ROM runner for verifying ROM routines.
 * Uses the Z80 core (z80.c) of maruhiro's g800 emulator (BSD licence).
 *
 * Reads commands from stdin, one per line (all numbers hex). README.md documents each one
 * and its output; in short:
 *   rom DIR                 load DIR/base.bin + DIR/romNN.bin (default ../../roms)
 *   boot STATES             reset, copy base.bin to 0000, PC=0, run STATES T-states, no interrupts
 *   save FILE | load FILE   RAM (0000-7FFF) + current bank snapshot
 *   w ADDR BYTES...         write bytes (e.g. "w 7F10 00 00 10 00 00 00 00 00" or "w 7F10 0000100000000000")
 *   reg NAME VALUE          set a/f/bc/de/hl/ix/iy/sp (16-bit names accept 4 hex digits)
 *   call ADDR [MAXSTATES]   SP=7FF2 with sentinel return; run until the routine returns
 *   jump ADDR [MAXSTATES]   like call without the sentinel (programs that exit); to HALT or MAX
 *   cont [MAXSTATES]        resume where the last call/jump/cont stopped
 *   r ADDR LEN              print bytes
 *   regs                    print registers
 *   bank N                  map ROM bank N at C000 (also sets 7900h)
 *   echo TEXT               print TEXT
 *   screen                  text seen through PUTCHR (8440h) so far
 *   key CODE [HOLD]         press BIOS key CODE (see INKEY table) for HOLD states, release, run until HALT
 *   keys CODE...            queue key presses, delivered whenever the CPU waits in HALT; CODE+80h = with
 *                           SHIFT (port 13h bit 0); 100 = ON/BREAK (port 1Fh bit 7 + IRQ bit 1)
 *   keybusy N               also deliver queued keys after N T-states without HALT (busy-polling code)
 *   timer 0/1               HALT waits for the 1 s timer (tick = half period, default 4000000)
 *   tick N                  the timer's half period, in T-states
 *   lcd | pixels            visible VRAM as hex rows / ASCII art
 *   ports | clrports        I/O write counts and last values, beeps, elapsed T-states
 *   loadbin ADDR FILE       load a binary into RAM
 *   brk 0/1                 hold ON/BREAK (port 1Fh bit 7)
 *   savevram F | loadvram F the LCD memory and its start line
 * The keyboard and timer interrupts are delivered when enabled (keys, brk, timer); there is no
 * serial port, printer or real-time power-off. The LCD is emulated in VRAM (lcd, pixels).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "z80.h"

/* g800's z80.h declares int8 as plain char, which is unsigned on some systems (ARM Linux):
 * build with -fsigned-char (rtbuild.py and the Makefile do), or this stops the build. */
typedef char int8_must_be_signed[(int8)-1 < 0 ? 1 : -1];

uint8 memory[0x10000];
static uint8 *rom;
static int nbanks, curbank, port19;
static uint8 keymat[10], irqflags, irqmask = 0x0F;
static int strobe;
static Z80stat z;
/* LCD (SED1560-type, G850 layout: 8 pages x 166 columns) */
static uint8 vram[8][166];
static int lcdX, lcdY, lcdX2, lcdMod, lcdRead, lcdTop, lcdOn = 1;
/* 1 s timer: port 14h bit 0 toggles every TICK states, IRQ bit 2 */
static long tick = 4000000, tickcnt, now;
static uint8 timer14;
/* port write log */
static long outcount[256];
static uint8 outlast[256];
static int beeps;                    /* number of 0->1 transitions of port 18h bits 6/7 */
static uint8 port18;
/* queued key presses: pressed when the CPU halts waiting for input */
#define KEYQ_MAX 65536
static int keyq[KEYQ_MAX], keyqn, keyqh, keydown = -1;
static long keyhold;
static int brk, timeron, shiftdown;
/* Serial data, off until a sio/sioin command. sioin: bytes to receive; sio 1: record what is sent.
 * Two devices share them:
 * - the 11-pin port in its legacy mode (TEXT > SIO, MON R/W, LPRINT): as g800 (sio.c) does it, one
 *   bit per access, so the ROM's delay loops do not matter. Out 18h: bit 0 BUSY, bit 1 DOUT,
 *   bit 7 XOUT. In 1Fh bit 2 = XIN, when port 15h bit 7 is set. Receiving, each read of 1Fh with
 *   BUSY on gives the next of 14 samples per byte (2 idle, start, 8 data, parity, 2 end); BUSY and
 *   DOUT both off starts again from the first byte. Sending, each write of 18h with DOUT on is one
 *   of 10 bits (start, 8 data, stop); XOUT is inverted. ACK (1Fh bit 1) is always on: the other
 *   side is ready.
 * - the G850V(S) USART (8251-type, ports 70h-74h; the ROM's driver is in bank 0Eh): 72h data,
 *   71h status (bit 0 TxRDY, bit 1 RxRDY, bit 2 TxEMPTY), 63h bit 2 RTS (written by the machine),
 *   bit 3 CTS (always on here). A received byte raises IRQ bit 7, which the ROM never masks. Bytes
 *   arrive one at a time, siogap states apart, while RTS is on. */
#define SIO_MAX 0x40000
static uint8 siorx[SIO_MAX], siotx[SIO_MAX], port63, siodata, port15, pinbyte;
static int sioon, siomode, siorxn, siorxh, siotxn, siordy;   /* siomode 1 receive, 2 send */
static long pintx = -1;                                          /* 11-pin send: bit counter */
static long siogap = 0x1000, siosince;
static long keybusy, sincekey;          /* keybusy>0: also press queued keys after N busy states */                       /* ON/BREAK held (port 1Fh bit 7) */

int z80subroutine(Z80stat *s, uint16 a) { return -1; }
int z80bank(const Z80stat *s, uint16 a) { return a >= 0xC000 ? curbank : 0; }
void z80log(const Z80stat *s) {}

/* 11-pin receive: XIN for this read of port 1Fh. The ROM (00:9110h) reads the start bit three
 * times (detect, check half a bit later, then once more into the shifted-out bit), then the data
 * bits (8, or 7 when 78EEh bit 7 is clear), then the parity bit when 78EEh bit 6 is set; it does not
 * read the stop bit. Each byte is preceded by 2 idle reads. XIN set = a 0 bit (and the start bit). */
static int pinpos;                                        /* read number within the current frame */
static uint8 pinread(void)
{
	if (siomode != 1) return 0;
	if (port18 & 0x01) {                                  /* BUSY: receiving */
		if (siorxh >= siorxn) return 0;
		uint8 c = siorx[siorxh], fmt = memory[0x78EE];
		int nbits = fmt & 0x80 ? 8 : 7, par = fmt & 0x40 ? 1 : 0, k = pinpos++ - 2, x = 0;
		if (k < 0) return 0;                              /* idle */
		if (k < 3) return 0x04;                           /* start */
		if (k < 3 + nbits) return (c >> (k - 3)) & 1 ? 0 : 0x04;
		if (par && k == 3 + nbits) {                      /* even parity if 78EEh bit 5, else odd */
			int n = 0; for (int b = 0; b < nbits; b++) n += c >> b & 1;
			x = ((n & 1) ^ ((fmt & 0x20) ? 0 : 1)) ? 0 : 0x04;
		}
		if (k >= 3 + nbits + par - 1) { siorxh++; pinpos = 0; }
		return x;
	}
	if (!(port18 & 0x02)) pinpos = 0;                     /* stopped */
	return 0;
}

/* 11-pin send: a write of port 18h (g800's sioWrite/putBit) */
static void pinwrite(void)
{
	if (siomode != 2) return;
	if (pintx >= 0) {
		if (port18 & 0x02) {                              /* DOUT: one bit */
			int k = pintx % 10;
			if (k >= 1 && k <= 8) { if (!(port18 & 0x80)) pinbyte |= 1 << (k - 1); else pinbyte &= ~(1 << (k - 1)); }
			if (k == 9 && siotxn < SIO_MAX) siotx[siotxn++] = pinbyte;
			if (k == 9) pinbyte = 0;
			pintx++;
		} else pintx = -1;                                /* end of the transmission */
	} else if (port18 & 0x02) { pintx = 0; pinbyte = 0; } /* start */
}

static inline int imask(void) { return irqmask | (sioon ? 0x80 : 0); }

static void setbank(int b)
{
	curbank = b;
	if (b < nbanks) memcpy(&memory[0xC000], rom + 0x4000 * b, 0x4000);
	else memset(&memory[0xC000], 0xFF, 0x4000);
}

int z80inport(Z80stat *s, uint8 *v, uint16 port)
{
	switch (port & 0xFF) {
	case 0x19: *v = (port19 & 0x70) | (curbank & 0x0F); break;
	case 0x69: *v = curbank; break;
	case 0x14: *v = timer14; break;
	case 0x18: *v = port18; break;
	case 0x1F: *v = (brk ? 0x80 : 0) | ((port15 & 0x80) ? pinread() : 0) | (siomode == 2 ? 0x02 : 0); break;   /* ACK: always ready */
	case 0x15: *v = port15; break;
	case 0x13: *v = shiftdown; break;
	case 0x10: { uint8 x = 0; for (int i = 0; i < 10; i++) if (strobe & (1 << i)) x |= keymat[i]; *v = x; break; }
	case 0x16: *v = irqflags; break;
	case 0x17: *v = irqmask; break;
	case 0x71: *v = sioon ? 0x05 | (siordy ? 0x02 : 0) : 0; break;
	case 0x72: *v = siodata; if (siordy) { siordy = 0; irqflags &= ~0x80; siosince = 0; } break;
	case 0x63: *v = sioon ? (port63 & ~0x08) | 0x08 : 0; break;
	default:
		if ((port & 0xFF) >= 0x40 && (port & 0xFF) <= 0x5F) {
			if (!(port & 1)) { *v = 0; break; }           /* status: never busy */
			if (!lcdRead) { lcdRead = 1; *v = 0; break; }  /* dummy read */
			*v = (lcdX < 166 && lcdY < 8) ? vram[lcdY][lcdX] : 0xFF;
			if (!lcdMod) lcdX++;
			break;
		}
		*v = 0; break;                 /* no peripherals */
	}
	return 0;
}

int z80outport(Z80stat *s, uint16 port, uint8 v)
{
	switch (port & 0xFF) {
	case 0x69: setbank(v); break;
	case 0x11: strobe = (strobe & 0x300) | v; break;
	case 0x12: strobe = (strobe & 0x0FF) | ((v & 3) << 8); break;
	case 0x16: irqflags &= ~v; break;
	case 0x17: irqmask = v; break;
	case 0x19: port19 = v; if ((v & 0x0F) != (curbank & 0x0F)) setbank(v & 0x0F); break;
	case 0x14: timer14 = 0; break;
	case 0x18: if ((v & 0xC0) & ~port18) beeps++; port18 = v; pinwrite(); break;
	case 0x15: port15 = v; break;
	case 0x63: port63 = v; break;
	case 0x72: if (sioon && siotxn < SIO_MAX) siotx[siotxn++] = v; break;
	default:
		if ((port & 0xFF) >= 0x40 && (port & 0xFF) <= 0x5F) {
			lcdRead = 0;
			if (port & 1) { if (lcdX < 166 && lcdY < 8) vram[lcdY][lcdX] = v; lcdX++; break; }
			switch (v & 0xF0) {
			case 0x00: if (!lcdMod) lcdX = (lcdX & 0xF0) | (v & 0x0F); break;
			case 0x10: if (!lcdMod) lcdX = ((v & 0x0F) << 4) | (lcdX & 0x0F); break;
			case 0x20: if (v == 0x24) lcdOn = 0; else if (v == 0x25) lcdOn = 1; break;
			case 0x40: case 0x50: case 0x60: case 0x70: lcdTop = v - 0x40; break;
			case 0xB0: lcdY = v & 0x0F; break;
			case 0xE0: if (v == 0xE0) { lcdMod = 1; lcdX2 = lcdX; } else if (v == 0xEE) { lcdMod = 0; lcdX = lcdX2; } else if (v == 0xE2) lcdMod = 0; break;
			}
		}
		break;
	}
	outcount[port & 0xFF]++; outlast[port & 0xFF] = v;
	return 0;
}

static int loadfile(const char *path, uint8 *p, int size)
{
	FILE *f = fopen(path, "rb");
	int n;
	if (!f) return 0;
	n = fread(p, 1, size, f);
	fclose(f);
	return n;
}

static void loadrom(const char *dir)
{
	char path[1024];
	uint8 tmp[0x4000];
	rom = realloc(rom, 0x4000 * 0x20);
	for (nbanks = 0; nbanks < 0x20; nbanks++) {
		snprintf(path, sizeof path, "%s/rom%02x.bin", dir, nbanks);
		if (loadfile(path, tmp, 0x4000) != 0x4000) break;
		memcpy(rom + 0x4000 * nbanks, tmp, 0x4000);
	}
	if (nbanks == 0) { fprintf(stderr, "no ROM in %s\n", dir); exit(1); }
	memcpy(&memory[0x8000], rom, 0x4000);
	setbank(0);
	snprintf(path, sizeof path, "%s/base.bin", dir);
	loadfile(path, memory, 0x40);
}

static char screen[6][25];

/* Single-step so we can observe PUTCHR (bank-0 8440: A=char, D=row, E=col). */
static int run(long maxstates)
{
	int r = Z80_RUN;
	long used = 0;
	z.i.total_states = 0;
	while (used < maxstates) {
		if (z.r16.pc == 0x8440 && z.r.d < 6 && z.r.e < 24)
			screen[z.r.d][z.r.e] = (z.r.a >= 0x20 && z.r.a < 0x7F) ? z.r.a : '.';
		if (keydown >= 0 && keyhold <= 0) {          /* release a queued key */
			if (keydown == 0x1000) brk = 0; else keymat[keydown / 8] &= ~(1 << (keydown % 8));
			keydown = -1; shiftdown = 0; keyhold = 0x30000; sincekey = 0;
		}
		if (keydown < 0 && keyqh < keyqn && keyhold <= 0 &&
		    ((z.r.halt && !(irqflags & imask())) || (keybusy > 0 && sincekey >= keybusy))) {
			int k = keyq[keyqh++];                    /* press next queued key */
			if (k == 0x100) { brk = 1; keydown = 0x1000; irqflags |= 0x02; }   /* ON/BREAK */
			else { shiftdown = (k & 0x80) ? 1 : 0; k &= 0x7F;
			       keydown = k - 1; keymat[keydown / 8] |= 1 << (keydown % 8); irqflags |= 0x01; }
			keyhold = 0x30000; sincekey = 0;
		}
		if (z.r.halt && !(irqflags & imask())) {
			if (0) {
			} else if (keyhold > 0 || keydown >= 0) {        /* time passes while halted */
				long d = keyhold > 0 ? keyhold : 4; used += d; now += d; tickcnt += d; keyhold -= d; siosince += d;
			} else if (siomode == 1 && !siordy && siorxh < siorxn && (port63 & 0x04)) {   /* wait for the next byte */
				long d = siogap - siosince; if (d < 1) d = 1; used += d; now += d; tickcnt += d; siosince += d;
			} else if (timeron && (irqmask & 0x04)) {        /* wait for the timer */
				long d = tick - tickcnt; if (d < 1) d = 1; used += d; now += d; tickcnt += d; siosince += d;
			} else { r = Z80_HALT; break; }
		}
		if (tickcnt >= tick) { tickcnt -= tick; timer14 ^= 1; irqflags |= 0x04; }
		if (siomode == 1 && !siordy && siorxh < siorxn && (port63 & 0x04) && siosince >= siogap) {
			siodata = siorx[siorxh++]; siordy = 1; irqflags |= 0x80;      /* a byte arrives */
		}
		if ((irqflags & imask()) && z80int1chk(&z)) {
			z80int1(&z);
		}
		if (z.r.halt && !(irqflags & imask())) continue;   /* fast-forwarded above */
		z.i.states = 1;
		r = z80exec(&z);
		if (r == Z80_HALT) { r = Z80_RUN; used += 4; now += 4; tickcnt += 4; siosince += 4; if (keyhold > 0) keyhold -= 4; continue; }
		{ long d = 1 - z.i.states; used += d; now += d; tickcnt += d; siosince += d; sincekey += d; if (keyhold > 0) keyhold -= d; }
		if (r != Z80_RUN) break;
	}
	z.i.total_states = (int)used;
	return r;
}

static void printscreen(void)
{
	for (int y = 0; y < 6; y++) {
		printf("|");
		for (int x = 0; x < 24; x++) putchar(screen[y][x] ? screen[y][x] : ' ');
		printf("|\n");
	}
}

static void printregs(void)
{
	printf("AF=%04X BC=%04X DE=%04X HL=%04X IX=%04X IY=%04X SP=%04X PC=%04X bank=%02X Cy=%d Z=%d iff=%d irq=%02X/%02X\n",
	       z.r16.af, z.r16.bc, z.r16.de, z.r16.hl, z.r16.ix, z.r16.iy, z.r16.sp, z.r16.pc, curbank,
	       z.r.f & 1, (z.r.f >> 6) & 1, z.r.iff, irqflags, irqmask);
}

static int parsebytes(char *s, uint8 *out)
{
	int n = 0;
	char hex[3] = {0};
	for (; *s; s++) {
		if (!isxdigit((unsigned char)*s)) continue;
		if (!hex[0]) hex[0] = *s; else { hex[1] = *s; out[n++] = strtol(hex, NULL, 16); hex[0] = 0; }
	}
	return n;
}

int main(int argc, char **argv)
{
	char line[4096], cmd[64], a1[1024];
	z80init(&z);
	z.m = memory;
	z.i.emulate_subroutine = 0;
	z.i.stack_under = 0xFFFF;
	loadrom(argc > 1 ? argv[1] : "../../roms");
	while (fflush(stdout), fgets(line, sizeof line, stdin)) {   /* flushed: usable through a pipe */
		char *rest;
		if (sscanf(line, "%63s", cmd) != 1 || cmd[0] == '#') continue;
		rest = line + strspn(line, " \t") + strlen(cmd);
		if (!strcmp(cmd, "rom")) { sscanf(rest, "%1023s", a1); loadrom(a1); }
		else if (!strcmp(cmd, "echo")) { printf("%s", rest + strspn(rest, " \t")); }
		else if (!strcmp(cmd, "boot")) {
			long n = strtol(rest, NULL, 16);
			z80reset(&z); z.r.im = 1; z.r.iff = 0;
			memset(memory, 0, 0x8000);
			loadrom(argc > 1 ? argv[1] : "../../roms");
			z.r16.pc = 0; z.r16.sp = 0x7FFF; z.i.stack_under = 0xFFFF;
			int r = run(n);
			printf("boot: result=%d ", r); printregs();
		} else if (!strcmp(cmd, "save")) {
			FILE *f; sscanf(rest, "%1023s", a1);
			if ((f = fopen(a1, "wb"))) { fwrite(memory, 1, 0x8000, f); fputc(curbank, f); fwrite(vram, 1, sizeof vram, f); fputc(lcdTop, f); fclose(f); }
		} else if (!strcmp(cmd, "load")) {
			static uint8 buf[0x8001 + sizeof vram + 1]; sscanf(rest, "%1023s", a1);
			int n = loadfile(a1, buf, sizeof buf);
			if (n < 0x8001) { fprintf(stderr, "bad snapshot %s\n", a1); exit(1); }
			memcpy(memory, buf, 0x8000); setbank(buf[0x8000]);
			z.r.im = 1;                              /* the ROM always runs in IM 1 */
			if (n == sizeof buf) { memcpy(vram, buf + 0x8001, sizeof vram); lcdTop = buf[n - 1]; }
		} else if (!strcmp(cmd, "w")) {
			uint8 b[2048]; char *p; long ad = strtol(rest, &p, 16); int n = parsebytes(p, b);
			for (int i = 0; i < n; i++) if (ad + i < 0x8000) memory[ad + i] = b[i];
		} else if (!strcmp(cmd, "reg")) {
			char nm[8]; unsigned v;
			if (sscanf(rest, "%7s %x", nm, &v) == 2) {
				if (!strcmp(nm, "a")) z.r.a = v; else if (!strcmp(nm, "f")) z.r.f = v;
				else if (!strcmp(nm, "af")) z.r16.af = v; else if (!strcmp(nm, "bc")) z.r16.bc = v;
				else if (!strcmp(nm, "de")) z.r16.de = v; else if (!strcmp(nm, "hl")) z.r16.hl = v;
				else if (!strcmp(nm, "ix")) z.r16.ix = v; else if (!strcmp(nm, "iy")) z.r16.iy = v;
				else if (!strcmp(nm, "sp")) z.r16.sp = v;
			}
		} else if (!strcmp(cmd, "bank")) { int b = strtol(rest, NULL, 16); setbank(b); memory[0x7900] = b; }
		else if (!strcmp(cmd, "call")) {
			char *p; long ad = strtol(rest, &p, 16); long mx = strtol(p, NULL, 16);
			if (mx <= 0) mx = 0x4000000;
			z.r16.sp = 0x7FF2;                       /* sentinel return address at 7FF2 */
			memory[0x7FF2] = 0x00; memory[0x7FF3] = 0x00;
			z.i.stack_under = 0x7FF2; z.r.halt = 0; z.r.iff = 0;
			z.r16.pc = ad;
			int r = run(mx);
			printf("call %04lX: %s states=%d ", ad,
			       r == Z80_UNDERFLOW ? "returned" : r == Z80_HALT ? "HALT" : "TIMEOUT", z.i.total_states);
			printregs();
		} else if (!strcmp(cmd, "cont")) {     /* cont [MAX]: resume where the last call/jump/cont
		                                          stopped (e.g. in HALT after new keys or memory) */
			long mx = strtol(rest, NULL, 16);
			if (mx <= 0) mx = 0x4000000;
			int r = run(mx);
			printf("cont: %s states=%d ", r == Z80_UNDERFLOW ? "returned" : r == Z80_HALT ? "HALT" : "TIMEOUT",
			       z.i.total_states);
			printregs();
		} else if (!strcmp(cmd, "jump")) {    /* jump ADDR [MAX]: like call, but no return sentinel
		                                          (for programs that exit to BASIC); runs to HALT or MAX */
			char *p; long ad = strtol(rest, &p, 16); long mx = strtol(p, NULL, 16);
			if (mx <= 0) mx = 0x4000000;
			z.r16.sp = 0x7FF2; z.i.stack_under = 0xFFFF; z.r.halt = 0; z.r.iff = 0;
			z.r16.pc = ad;
			int r = run(mx);
			printf("jump %04lX: %s states=%d ", ad,
			       r == Z80_UNDERFLOW ? "returned" : r == Z80_HALT ? "HALT" : "TIMEOUT", z.i.total_states);
			printregs();
		} else if (!strcmp(cmd, "r")) {
			char *p; long ad = strtol(rest, &p, 16); long n = strtol(p, NULL, 16);
			printf("%04lX:", ad);
			for (long i = 0; i < n; i++) printf(" %02X", memory[(ad + i) & 0xFFFF]);
			printf("\n");
		} else if (!strcmp(cmd, "regs")) printregs();
		else if (!strcmp(cmd, "screen")) printscreen();
		else if (!strcmp(cmd, "key")) {          /* key CODE [HOLDSTATES]: press, run, release, run to idle */
			char *p; int k = strtol(rest, &p, 16) - 1; long hold = strtol(p, NULL, 16);
			if (hold <= 0) hold = 0x40000;
			keymat[k / 8] |= 1 << (k % 8); irqflags |= 0x01;
			run(hold);
			keymat[k / 8] &= ~(1 << (k % 8));
			int r = run(0x2000000);
			printf("key %02X: %s ", k + 1, r == Z80_HALT ? "idle" : "busy"); printregs();
		}
		else if (!strcmp(cmd, "lcd")) {           /* raw visible VRAM: 6 rows of 144 bytes, plus symbol column */
			for (int row = 0; row < 6; row++) {
				printf("L%d:", row);
				for (int x = 0; x < 145; x++) {
					int pg = (row + lcdTop / 8) % 8;
					printf("%02X", x < 144 ? vram[pg][x] : vram[pg][144]);
				}
				printf("\n");
			}
		} else if (!strcmp(cmd, "pixels")) {      /* ASCII-art of the 144x48 display */
			for (int y = 0; y < 48; y++) {
				for (int x = 0; x < 144; x++) {
					int pg = ((y + lcdTop) / 8) % 8, b = (y + lcdTop) % 8;
					putchar(vram[pg][x] >> b & 1 ? '#' : '.');
				}
				putchar('\n');
			}
		} else if (!strcmp(cmd, "keys")) {        /* keys CODE...: queue keys (100 = BREAK) for the next call */
			char *p = rest; long k;
			if (keyqh == keyqn) keyqh = keyqn = 0;   /* all pressed: start again at the front */
			while ((k = strtol(p, &p, 16)) > 0) {
				if (keyqn >= KEYQ_MAX) { fprintf(stderr, "rt850: key queue full\n"); break; }
				keyq[keyqn++] = k;
			}
		} else if (!strcmp(cmd, "brk")) brk = strtol(rest, NULL, 16);
		else if (!strcmp(cmd, "timer")) timeron = strtol(rest, NULL, 16);
		else if (!strcmp(cmd, "keybusy")) keybusy = strtol(rest, NULL, 16);
		else if (!strcmp(cmd, "tick")) tick = strtol(rest, NULL, 16);
		else if (!strcmp(cmd, "sio")) {          /* sio 0/1: the USART off / on (empty queues) */
			sioon = strtol(rest, NULL, 16) != 0; siomode = sioon ? 2 : 0;
			siorxn = siorxh = siotxn = siordy = 0; siosince = siogap; pintx = -1; pinpos = 0;
		} else if (!strcmp(cmd, "sioin")) {      /* sioin FILE: the USART on, FILE's bytes to be received */
			sscanf(rest, "%1023s", a1);
			FILE *t = fopen(a1, "rb"); if (!t) { fprintf(stderr, "no %s\n", a1); exit(1); } fclose(t);
			int n = loadfile(a1, siorx, SIO_MAX);
			sioon = 1; siomode = 1; siorxn = n; siorxh = 0; siordy = 0; siosince = siogap; pinpos = 0;
		} else if (!strcmp(cmd, "sioout")) {     /* sioout FILE: write the bytes sent so far, and forget them */
			FILE *f; sscanf(rest, "%1023s", a1);
			if ((f = fopen(a1, "wb"))) { fwrite(siotx, 1, siotxn, f); fclose(f); }
			printf("sioout: %d bytes sent, %d of %d received\n", siotxn, siorxh, siorxn); siotxn = 0;
		} else if (!strcmp(cmd, "siogap")) siogap = strtol(rest, NULL, 16);
		else if (!strcmp(cmd, "ports")) {         /* write counts and last values */
			for (int i = 0; i < 256; i++) if (outcount[i]) printf("out %02X: n=%ld last=%02X\n", i, outcount[i], outlast[i]);
			printf("beeps=%d keysleft=%d time=%ld\n", beeps, keyqn - keyqh, now);
		} else if (!strcmp(cmd, "clrports")) { memset(outcount, 0, sizeof outcount); beeps = 0; now = 0; }
		else if (!strcmp(cmd, "loadbin")) {       /* loadbin ADDR FILE */
			char *p; long ad = strtol(rest, &p, 16); sscanf(p, "%1023s", a1);
			FILE *f = fopen(a1, "rb"); if (!f) { fprintf(stderr, "no %s\n", a1); exit(1); }
			int n = fread(memory + ad, 1, 0x8000 - ad, f); fclose(f);
			printf("loaded %d bytes at %04lX\n", n, ad);
		} else if (!strcmp(cmd, "savevram") || !strcmp(cmd, "loadvram")) {
			FILE *f; sscanf(rest, "%1023s", a1);
			if (cmd[0] == 's') { if ((f = fopen(a1, "wb"))) { fwrite(vram, 1, sizeof vram, f); fputc(lcdTop, f); fclose(f); } }
			else if ((f = fopen(a1, "rb"))) { fread(vram, 1, sizeof vram, f); lcdTop = fgetc(f); fclose(f); }
		}
		else fprintf(stderr, "unknown command: %s\n", cmd);
		fflush(stdout);
	}
	return 0;
}
