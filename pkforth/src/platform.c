/* platform.c - the machines a program can be compiled for (see platform.h).
 * To add one: a Platform entry here, its modules in rt/z80/targets/<name>/ (at least rt_emit,
 * plus rt_break if it has a BREAK test and rt_xy for AT-XY and the cursor words), an
 * -a target_<name>_modules group in the Makefile and its declaration in target.h. */
#include "platform.h"
#include <ctype.h>
#include <stddef.h>

/* ---- Sharp PC-G850V / PC-G850VS: the program runs from the USER area (MON, USERnnnn),
 * is started with G100 in the monitor or CALL &H100 in BASIC, and returns there. */

static const char *const g850_start[] = {
    "        ld      sp, (7FFEh)             ; top of the USER area",
    NULL
};

static const char *const g850_exit[] = {
    "        ld      hl, 7D00h               ; clean the BASIC input buffer, as Forth850 does",
    "        ld      de, 7D01h",
    "        ld      bc, 255",
    "        ld      (hl), 0Dh",
    "        ldir",
    NULL
};

/* port 1Fh bit 7 is the BREAK key (ON) */
static const char *const g850_brk[] = {
    "        in      a, (1Fh)",
    "        add     a, a",
    "        call    c, rt_break",
    NULL
};

static const Platform g850 = {
    "g850", "Sharp PC-G850V / PC-G850VS: ROM output routines, 24x6 screen, BREAK key",
    NULL, 0x0100, 0x7B00, 0x7C00,
    g850_start, g850_exit, g850_brk,
    target_g850_modules, &target_g850_nmodules
};

/* ---- a plain Z80 machine: 64 KB of RAM and a console on I/O port 1, nothing else. It is
 * the machine of pkforth's own emulator, tools/z80sim.c, which calls the program at 0100h
 * with its return address on a small stack below 0100h. */

static const char *const z80_start[] = {
    "        ld      sp, 0                   ; the data stack grows down from FFFFh",
    NULL
};

static const char *const z80_exit[] = { NULL };

static const Platform z80 = {
    "z80", "plain Z80: 64 KB RAM, console on I/O port 1 (pkforth's tools/z80sim)",
    NULL, 0x0100, 0xFB00, 0xFC00,
    z80_start, z80_exit, NULL,
    target_z80_modules, &target_z80_nmodules
};

const Platform *const platforms[] = { &g850, &z80, NULL };

const Platform *platform_find(const char *name)
{
    int i;
    for (i = 0; platforms[i]; i++) {
        const char *a = platforms[i]->name, *b = name;
        while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) a++, b++;
        if (!*a && !*b) return platforms[i];
    }
    return NULL;
}
