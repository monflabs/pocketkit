/* platform.h - the machines a program can be compiled for.
 *
 * The code generator emits plain Z80 code. What depends on the machine is collected in
 * one Platform entry: the start and exit code, the BREAK-key test, fixed buffer addresses,
 * and the runtime modules that use the ROM or the hardware (EMIT and its cursor). The
 * shared Z80 modules are in rt/z80/, the machine's own in rt/z80/targets/<name>/. */
#ifndef PLATFORM_H
#define PLATFORM_H

#include "target.h"

typedef struct Platform {
    const char *name;               /* --target NAME */
    const char *desc;               /* one line for --target help */
    const char *include;            /* an asm file to include, or NULL (the modules define what they use) */
    int org;                        /* default load address */
    int pad, tib;                   /* addresses of PAD and TIB */
    const char *const *start;       /* asm lines: SP = top of the data stack (the caller's SP is saved) */
    const char *const *exit;        /* asm lines before returning to the caller (its SP is back) */
    const char *const *brk;         /* asm lines: the BREAK test, calling rt_break when pressed;
                                       NULL: no BREAK key (as --no-break) */
    const EmbeddedFile *rt;         /* the machine's runtime modules (rt/z80/targets/<name>/) */
    const int *nrt;
} Platform;

extern const Platform *const platforms[];      /* NULL-terminated; the first one is the default */

const Platform *platform_find(const char *name);   /* NULL if unknown (case-insensitive) */

#endif
