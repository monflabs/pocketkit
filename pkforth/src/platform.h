/* platform.h - the machines a program can be compiled for.
 *
 * A machine runs on one processor (cpu.h), which sets the cell size and picks the back end.
 * What depends on the machine itself is collected in one Platform entry: the start and exit
 * code, the BREAK-key test, fixed buffer addresses, and the runtime modules that use the ROM
 * or the hardware (EMIT and its cursor). The processor's shared modules are in rt/<cpu>/
 * (<cpu>: the name of its family),
 * the machine's own in rt/<cpu>/targets/<name>/. */
#ifndef PLATFORM_H
#define PLATFORM_H

#include "target.h"
#include "cpu.h"

#define START_FRAMES "; frames"

enum { BASIC_G850, BASIC_PC1500 };

typedef struct Platform {
    const char *name;               /* --target NAME */
    const char *desc;               /* one line for --target help */
    const Cpu *cpu;                 /* its processor: the cell size and the back end */
    const char *include;            /* an asm file to include, or NULL (the modules define what they use) */
    const char *const *head;        /* asm lines right after the org: the header the machine's
                                       loader wants, or the first code to run (NULL: none) */
    int org;                        /* default load address */
    int pad, tib;                   /* addresses of PAD and TIB; 0: in the program, as the runtime's
                                       rt_pad and rt_tib (a machine that loads programs anywhere) */
    const char *const *start;       /* asm lines: SP = top of the data stack (the caller's SP is saved); after a
                                      START_FRAMES, those that only a program with recursive words needs */
    const char *const *exit;        /* asm lines before returning to the caller (its SP is back) */
    const char *const *brk;         /* asm lines: the BREAK test, calling rt_break when pressed;
                                       NULL: no BREAK key (as --no-break) */
    int zero_page;                  /* 6502: the first of the zero-page bytes the program uses
                                       (an even address); 6809: the same in the direct page, which
                                       is page 0; 0 on the other processors */
    int model;                      /* 8086: the default of --model, MODEL_TINY or MODEL_SMALL
                                       (ir.h); 0 on the other processors */
    const char *ret;                /* 8086: the instruction that returns to the caller; NULL: ret */
    int one_segment;                /* 8086: its ROM wants DS = CS: no --model small */
    int room;                       /* the bytes a program needs after its own, for what a .z1 says; or 0 */
    const char *like;               /* the target whose modules and prelude it uses; NULL: its own */
    int basic;                      /* --float bcd: whose numbers and variables: BASIC_G850 or
                                       BASIC_PC1500 (src/front/compile.c) */
} Platform;
/* Found by name among the embedded files, so a new machine needs no registration:
 * (or by the name of the target it is like):
 *   its runtime modules     rt/<cpu>/targets/<name>/, .asm    platform_rt()
 *   its own prelude         lib/targets/<name>/prelude.fs, compiled after lib/ (none if missing)
 *                                                               platform_lib()
 *
 * --playground gives a plain machine, which has its processor's name (z80, 6502...), a
 * keyboard: the modules of rt/<cpu>/playground/ and the words of lib/playground/prelude.fs. */

extern const Platform *const platforms[];      /* NULL-terminated; the first one is the default */

const Platform *platform_find(const char *name);   /* NULL if unknown (case-insensitive) */
int platform_select(const Platform *pl, int playground);    /* the one to compile for; 0 if it has no --playground */
const EmbeddedDir *platform_playground(void);       /* the modules of --playground: none without it */
const EmbeddedDir *cpu_rt(const Cpu *c);            /* rt/<cpu>/: the modules its family shares */
const EmbeddedDir *platform_rt(const Platform *pl); /* rt/<cpu>/targets/<name>/ */
const EmbeddedFile *platform_lib(const Platform *pl);   /* lib/targets/<name>/prelude.fs, or NULL */

int module_provides(const EmbeddedFile *m, const char *name);  /* name is on its ";! provides:" line */
int platform_provides(const Platform *pl, const char *name);   /* one of the machine's own modules provides name */
/* "--target a" or "--target a or b": the targets whose modules provide name, into buf
 * ("no target" if none) */
const char *platforms_providing(const char *name, char *buf, size_t size);
/* the same for a word that the preludes of some targets define (": NAME", "CONSTANT NAME"...):
 * NULL if no target's prelude defines it */
const char *platforms_defining(const char *name, char *buf, size_t size);

#endif
