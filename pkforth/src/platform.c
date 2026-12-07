/* platform.c - the machines a program can be compiled for (see platform.h).
 * To add one: a Platform entry here, its modules in rt/<name>/ (at least rt_emit and
 * rt_xy, plus rt_break if it has a BREAK test), and an -a <name>_rt_modules group in
 * the Makefile. */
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
    "g850", "Sharp PC-G850V / PC-G850VS (ROM routines from g850.inc, 24x6 screen)",
    "g850.inc", 0x0100, 0x7B00, 0x7C00,
    g850_start, g850_exit, g850_brk,
    g850_rt_modules, &g850_rt_nmodules
};

const Platform *const platforms[] = { &g850, NULL };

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
