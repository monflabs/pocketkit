/* platform.c - the machines a program can be compiled for (see platform.h).
 * To add one: a Platform entry here (on a Cpu of cpu.c), its modules in rt/z80/targets/<name>/ (at least rt_emit,
 * plus rt_break if it has a BREAK test, and the routines of the machine words it has, see
 * MACHINE_LIST in ir/prims.h), an -a target_<name>_modules group in the Makefile and its
 * declaration in target.h. */
#include "platform.h"
#include "util.h"
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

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
    "g850", "Sharp PC-G850V / PC-G850VS: ROM output routines, 24x6 screen, BREAK key", &cpu_z80,
    NULL, 0x0100, 0x7B00, 0x7C00,
    g850_start, g850_exit, g850_brk,
    target_g850_modules, &target_g850_nmodules,
    target_g850_lib, &target_g850_nlib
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
    "z80", "plain Z80: 64 KB RAM, console on I/O port 1 (pkforth's tools/z80sim)", &cpu_z80,
    NULL, 0x0100, 0xFB00, 0xFC00,
    z80_start, z80_exit, NULL,
    target_z80_modules, &target_z80_nmodules,
    NULL, NULL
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

static int token_char(int c) { return isalnum(c) || c == '_'; }

int module_provides(const EmbeddedFile *m, const char *name)
{
    const char *p = strstr(m->text, ";! provides:");
    const char *e;
    size_t n = strlen(name);
    if (!p) return 0;
    e = strchr(p, '\n');
    if (!e) e = p + strlen(p);
    for (p += 12; p + n <= e; p++)
        if (strncmp(p, name, n) == 0 && !token_char((unsigned char)p[n]) && !token_char((unsigned char)p[-1])) return 1;
    return 0;
}

int platform_provides(const Platform *pl, const char *name)
{
    int j;
    for (j = 0; j < *pl->nrt; j++)
        if (module_provides(&pl->rt[j], name)) return 1;
    return 0;
}

const char *platforms_providing(const char *name, char *buf, size_t size)
{
    int i, n = 0, total = 0;
    size_t len = 0;
    for (i = 0; platforms[i]; i++) total += platform_provides(platforms[i], name);
    if (!total) { snprintf(buf, size, "no target"); return buf; }
    buf[0] = 0;
    for (i = 0; platforms[i]; i++) {
        if (!platform_provides(platforms[i], name)) continue;
        n++;
        snprintf(buf + len, size - len, "%s%s", n == 1 ? "--target " : n == total ? " or " : ", ", platforms[i]->name);
        len = strlen(buf);
        if (len + 1 >= size) break;
    }
    return buf;
}

/* does the text define name? (a defining word, then the name, case-insensitive; comments are
 * not skipped, so a prelude must not mention ": NAME" in one) */
static int text_defines(const char *t, const char *name)
{
    static const char *const definers[] = { ":", "CONSTANT", "2CONSTANT", "VARIABLE", "2VARIABLE",
        "VALUE", "2VALUE", "CREATE", "DEFER", "BUFFER:", NULL };
    char prev[64] = "", tok[64];
    size_t n;
    int k;
    while (*t) {
        while (*t && isspace((unsigned char)*t)) t++;
        for (n = 0; t[n] && !isspace((unsigned char)t[n]); n++) ;
        if (!n) break;
        if (n < sizeof tok) {
            memcpy(tok, t, n);
            tok[n] = 0;
            for (k = 0; definers[k]; k++)
                if (prev[0] && str_ieq(prev, definers[k]) && str_ieq(tok, name)) return 1;
            memcpy(prev, tok, n + 1);
        } else prev[0] = 0;
        t += n;
    }
    return 0;
}

const char *platforms_defining(const char *name, char *buf, size_t size)
{
    int i, j, n = 0;
    size_t len = 0;
    buf[0] = 0;
    for (i = 0; platforms[i]; i++) {
        int found = 0;
        for (j = 0; platforms[i]->lib && j < *platforms[i]->nlib && !found; j++)
            found = text_defines(platforms[i]->lib[j].text, name);
        if (!found) continue;
        snprintf(buf + len, size - len, "%s%s", n++ ? " or " : "--target ", platforms[i]->name);
        len = strlen(buf);
    }
    return n ? buf : NULL;
}
