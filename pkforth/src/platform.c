/* platform.c - the machines a program can be compiled for (see platform.h).
 * To add one: a Platform entry here (on a Cpu of cpu.c), its modules in
 * rt/<cpu>/targets/<name>/ (at least rt_emit, plus rt_break if it has a BREAK test, and the
 * routines of the machine words it has, see MACHINE_LIST in ir/prims.h), and its own prelude,
 * if any, in lib/targets/<name>/prelude.fs. The build embeds every file of those folders. */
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
    NULL, NULL, 0x0100, 0x7B00, 0x7C00,
    g850_start, g850_exit, g850_brk, 0, 0, NULL, 0, 0, NULL, 0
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
    NULL, NULL, 0x0100, 0xFB00, 0xFC00,
    z80_start, z80_exit, NULL, 0, 0, NULL, 0, 0, NULL, 0
};

/* ---- a plain eZ80 machine in ADL mode: 16 MB of RAM and a console on I/O port 1, nothing
 * else. It is the machine of pkforth's own emulator, tools/ez80sim.c, which calls the
 * program at 000100h with its return address on a small stack below it. The data stack
 * (IX) grows down from E00000h, the return stack (SP) from F00000h; PAD and the TIB are below
 * 64 KB, with the program (so that z88dk-z80asm, which puts at most 64 KB in a section,
 * assembles it too). */

static const char *const ez80_start[] = {
    "        ld      sp, 0F00000h            ; the return stack",
    "        ld      ix, 0E00000h            ; the data stack",
    NULL
};

static const char *const ez80_exit[] = { NULL };

static const Platform ez80 = {
    "ez80", "plain eZ80 (ADL mode, 24-bit cells): 16 MB RAM, console on I/O port 1 (pkforth's tools/ez80sim)",
    &cpu_ez80, NULL, NULL, 0x000100, 0x00FB00, 0x00FC00,
    ez80_start, ez80_exit, NULL, 0, 0, NULL, 0, 0, NULL, 0
};

/* ---- the TI-84 Plus CE: an eZ80 assembly program (Asm(prgmNAME), or a shell), run by TI-OS
 * in ADL mode. The addresses are those of CE-Programming's include file (src/include/
 * ti84pce.inc in its toolchain, names given here as ti.NAME). The program is loaded at
 * ti.userMem (D1A881h), after the two bytes that mark it (ti.tExtTok, ti.tAsm84CeCmp).
 *
 * TI-OS wants IY = ti.flags (D00080h) in its routines and its interrupt handler, and pkforth's
 * code uses IY: interrupts are off while the program runs, and the console module sets IY
 * for each call to TI-OS. The data stack (IX) is ti.pixelShadow, ti.pixelShadow2 and
 * ti.cmdPixelShadow, 25200 bytes from D031F6h, scratch RAM of the OS; the return stack is the
 * OS's own (ti.stackBot..ti.stackTop, 4 KB). PAD and the TIB are in ti.saveSScreen (D0EA1Fh,
 * 21945 bytes). No BREAK test yet (the ON key). Untested on a calculator. */

static const char *const ti84ce_head[] = {
    "        defb    0EFh, 7Bh               ; ti.tExtTok, ti.tAsm84CeCmp: an eZ80 assembly program",
    NULL
};

static const char *const ti84ce_start[] = {
    "        di                              ; TI-OS's interrupt handler wants IY = ti.flags",
    "        ld      ix, 0D09466h            ; the data stack: the top of ti.cmdPixelShadow",
    "        ld      iy, 0D00080h            ; ti.flags",
    "        call    020810h                 ; ti.ClrScrnFull",
    "        call    020828h                 ; ti.HomeUp",
    NULL
};

static const char *const ti84ce_exit[] = {
    "        ld      iy, 0D00080h            ; ti.flags, for TI-OS",
    "        res     4, (iy+9)               ; ti.onInterrupt, (iy+ti.onFlags): forget the ON key",
    "        ei",
    NULL
};

static const Platform ti84ce = {
    "ti84ce", "TI-84 Plus CE (eZ80, ADL mode, 24-bit cells): TI-OS text output, a .8xp with -o prog.8xp",
    &cpu_ez80, NULL, ti84ce_head, 0xD1A87F, 0xD0EA1F, 0xD0EB1F,
    ti84ce_start, ti84ce_exit, NULL, 0, 0, NULL, 0, 0, NULL, 0
};

/* ---- a plain 68000 machine: 16 MB of RAM and a console byte at FFFF01h, nothing else. It is
 * the machine of pkforth's own emulator, tools/m68ksim.c (Musashi's 68000), which calls the
 * program at 001000h with its return address on a small stack below it. The data stack (A6)
 * grows down from E00000h, the return stack (SP) from F00000h. */

static const char *const m68k_start[] = {
    "        lea     $F00000,sp              ; the return stack",
    "        lea     $E00000,a6              ; the data stack",
    NULL
};

static const char *const m68k_exit[] = { NULL };

static const Platform m68k = {
    "m68k", "plain 68000 (32-bit cells): 16 MB RAM, console byte at FFFF01h (pkforth's tools/m68ksim)",
    &cpu_m68k, NULL, NULL, 0x001000, 0x0F0000, 0x0F0100,
    m68k_start, m68k_exit, NULL, 0, 0, NULL, 0, 0, NULL, 0
};

/* ---- the TI-92 Plus under AMS: an ASM program, packed into a .9xz by pkforth (-o prog.9xz).
 * AMS loads it anywhere in RAM, moves the addresses its relocation table lists, and calls
 * its first byte. From GCC4TI (TIGCC's sources): the program keeps D3-D7/A2-A6
 * (__save_all_regs), the jump table of the ROM calls is at the address in 0000C8h, and the
 * calls take their arguments on the stack (rt/m68k/targets/ti92p/console.asm). The data
 * stack, PAD and TIB are areas of the program itself (data.asm); the return stack is AMS's. */

static const char *const ti92p_head[] = {
    "        movem.l d3-d7/a2-a6,-(sp)       ; AMS's registers",
    NULL
};

static const char *const ti92p_start[] = {
    "        lea     rt_dstack+4096,a6       ; the data stack, in the program",
    "        jsr     rt_ti_init              ; clear the screen, font 6x8",
    NULL
};

static const char *const ti92p_exit[] = {
    "        jsr     rt_ti_done              ; the font back",
    "        movem.l (sp)+,d3-d7/a2-a6",
    NULL
};

static const Platform ti92p = {
    "ti92p", "TI-92 Plus (68000, 32-bit cells), AMS: an ASM program, a .9xz with -o prog.9xz",
    &cpu_m68k, NULL, ti92p_head, 0, 0, 0,
    ti92p_start, ti92p_exit, NULL, 0, 0, NULL, 0, 0, NULL, 0
};

/* ---- a plain LH5801 machine: 64 KB of RAM (ME0) and a console byte at F001h in ME1. It is
 * the machine of pkforth's own emulator, tools/lh5801sim.cpp (MAME's LH5801), which calls the
 * program at 0100h with its return address on a small stack below it. The data stack (U)
 * grows up from C000h, the return stack (S) down from EFFFh. */

static const char *const lh5801_start[] = {
    "        LDI     XH,$EF                  ; the return stack",
    "        LDI     XL,$FF",
    "        STX     S",
    "        LDI     UH,$C0                  ; the data stack",
    "        LDI     UL,0",
    NULL
};

static const char *const lh5801_exit[] = { NULL };

static const Platform lh5801 = {
    "lh5801", "plain LH5801 (16-bit cells): 64 KB RAM, console byte at F001h in ME1 (pkforth's tools/lh5801sim)",
    &cpu_lh5801, NULL, NULL, 0x0100, 0xF000, 0xF100,
    lh5801_start, lh5801_exit, NULL, 0, 0, NULL, 0, 0, NULL, 0
};

/* ---- the Sharp PC-1500 / PC-1500A, called from BASIC (CALL &40C5). From Jeff Birt's
 * disassembly of its ROM: BASIC's program memory starts at 40C5h on a machine without a
 * memory module (its RAM ends at 47FFh), the CPU stack is 7800h-784Fh, and the display is
 * one line of 26 characters (rt/lh5801/targets/pc1500/console.asm). The stacks, PAD and TIB
 * are areas of the program (data.asm); the program returns to BASIC with S as it was. */

static const char *const pc1500_start[] = {
    "        LDI     XH,rt_rstack_top >> 8   ; the return stack, in the program",
    "        LDI     XL,rt_rstack_top & $FF",
    "        STX     S",
    "        LDI     UH,rt_dstack >> 8       ; the data stack, in the program",
    "        LDI     UL,rt_dstack & $FF",
    "        SJP     rt_pc_init              ; clear the display",
    NULL
};

static const char *const pc1500_exit[] = {
    "        SJP     rt_pc_done              ; wait for a key if the display shows something",
    "        REC                             ; C = 1 would set the variable of CALL &40C5,A",
    NULL
};

static const Platform pc1500 = {
    "pc1500", "Sharp PC-1500 / PC-1500A (LH5801, 16-bit cells): machine code CALLed from BASIC",
    &cpu_lh5801, NULL, NULL, 0x40C5, 0, 0,
    pc1500_start, pc1500_exit, NULL, 0, 0, NULL, 0, 0, NULL, BASIC_PC1500
};

/* ---- a plain 6502 machine: 64 KB of RAM and a console byte at FFF0h, nothing else. It is the
 * machine of pkforth's own emulator, tools/m6502sim.c, which calls the program at 0800h with
 * its return address on the stack (page 1). The zero-page registers are at 02h-5Bh, the data
 * stack's low and high bytes in pages 2 and 3 (X indexes them), the frames of recursive words
 * grow down from F000h (rt/6502/targets/6502/data.asm). */

static const char *const m6502_start[] = {
    START_FRAMES,
    "        lda     #$F0                    ; the frames of recursive words, down from F000h",
    "        sta     zfp+1",
    "        lda     #0",
    "        sta     zfp",
    NULL
};

static const char *const m6502_exit[] = { NULL };

static const Platform m6502 = {
    "6502", "plain 6502 (16-bit cells): 64 KB RAM, console byte at FFF0h (pkforth's tools/m6502sim)",
    &cpu_6502, NULL, NULL, 0x0800, 0xF000, 0xF100,
    m6502_start, m6502_exit, NULL, 0x02, 0, NULL, 0, 0, NULL, 0
};

/* ---- the Commodore 64, a program RUN from BASIC. From the Commodore 64 Programmer's Reference
 * Guide: BASIC's program memory starts at 0801h, where the program puts a BASIC line, 10 SYS
 * 2061, that calls its code (the .prg file starts with the load address, 0801h); the KERNAL's
 * CHROUT (FFD2h) prints the character in A, in PETSCII. The program uses BASIC's zero page at
 * 02h-5Bh, which it saves at the start and restores at the end (rt/6502/targets/c64/
 * console.asm), and the 4 KB of free RAM at C000h-CFFFh for its data stack, PAD, the TIB and
 * the frames of recursive words (data.asm); its return stack is the processor's, page 1, as
 * BASIC leaves it. The BREAK test reads the KERNAL's copy of the keyboard row of the STOP key
 * (91h, 7Fh while it is pressed), as the KERNAL's STOP routine does. Untested on a C64. */

static const char *const c64_head[] = {
    "        .word   $080B                   ; BASIC's line 10: the address of the next line,",
    "        .word   10                      ; its number,",
    "        .byte   $9E,\"2061\",0           ; SYS 2061 (forth_start)",
    "        .word   0                       ; the end of BASIC's program",
    NULL
};

static const char *const c64_start[] = {
    "        jsr     rt_c64_init             ; BASIC's zero page saved, the lower-case characters",
    START_FRAMES,
    "        lda     #$D0                    ; the frames of recursive words, down from D000h",
    "        sta     zfp+1",
    "        lda     #0",
    "        sta     zfp",
    NULL
};

static const char *const c64_exit[] = {
    "        jsr     rt_c64_done             ; BASIC's zero page back",
    NULL
};

static const char *const c64_brk[] = {
    "        lda     $91                     ; STOP pressed?",
    "        cmp     #$7F",
    "        bne     *+5",
    "        jmp     rt_break",
    NULL
};

static const Platform c64 = {
    "c64", "Commodore 64 (6502, 16-bit cells): KERNAL output, a .prg with -o prog.prg",
    &cpu_6502, NULL, c64_head, 0x0801, 0xC200, 0xC300,
    c64_start, c64_exit, c64_brk, 0x02, 0, NULL, 0, 0, NULL, 0
};

/* ---- a plain 6809 machine: 64 KB of RAM and a console byte at FF00h, nothing else. It is the
 * machine of pkforth's own emulator, tools/m6809sim.c, which calls the program at 0800h with
 * JSR; the character of a byte written to FF00h is printed. The return stack is the caller's,
 * down from 0800h; the data stack grows down from F000h, where PAD is. */
static const char *const m6809_start[] = {
    "        ldu     #$F000                  ; the data stack",
    NULL
};

static const char *const m6809_exit[] = { NULL };

static const Platform m6809 = {
    "6809", "plain 6809 (16-bit cells): 64 KB RAM, console byte at FF00h (pkforth's tools/m6809sim)",
    &cpu_6809, NULL, NULL, 0x0800, 0xF000, 0xF100,
    m6809_start, m6809_exit, NULL, 0x10, 0, NULL, 0, 0, NULL, 0
};

/* ---- a plain 8086 machine: 1 MB of RAM and a console on I/O port 1, nothing else. It is the
 * machine of pkforth's own emulator, tools/i86sim.c, which loads the program at offset 0100h of
 * a segment and calls it there. The data stack (SI) grows down from F000h, PAD and the TIB are
 * above it, and the return stack (SP) grows down from the end of the segment. */

static const char *const i8086_start[] = {
    "        mov     sp, 0                   ; the return stack, down from the end of the segment",
    "        mov     si, 0F000h              ; the data stack",
    NULL
};

static const char *const i8086_exit[] = { NULL };

static const Platform i8086 = {
    "8086", "plain 8086 (16-bit cells): 1 MB RAM, console on I/O port 1 (pkforth's tools/i86sim)",
    &cpu_8086, NULL, NULL, 0x0100, 0xF000, 0xF100,
    i8086_start, i8086_exit, NULL, 0, MODEL_TINY, NULL, 0, 0, NULL, 0
};

/* ---- a DOS program, a .COM file: DOS loads it at 0100h of a segment that all the segment
 * registers hold, with SP at the segment's end over a word 0, so that RET ends it (the INT 20h at
 * offset 0). The console, the keyboard and the cursor go through DOS and the BIOS
 * (rt/8086/targets/dos/). The return stack is DOS's, 2 KB of it; the data stack is below it. */

static const char *const dos_start[] = {
    "        mov     si,sp                   ; the return stack: DOS's",
    "        sub     si,2048                 ; the data stack, below it",
    NULL
};

static const char *const dos_exit[] = { NULL };

static const Platform dos = {
    "dos", "DOS (8086, 16-bit cells): a .COM program with -o prog.com",
    &cpu_8086, NULL, NULL, 0x0100, 0, 0,
    dos_start, dos_exit, NULL, 0, MODEL_TINY, NULL, 0, 0, NULL, 0
};

/* ---- Casio's Z-1 family: the FX-890P and Z-1 (one ROM) and the Z-1GR, an 80C188EB. The program
 * is machine code in the assembler area, which CLEAR makes at 2000h of segment 0; CALL &H2000
 * runs it with every segment register 0, the ROM's stack and interrupts off, and it returns with
 * IRET. Checked by running the ROMs of the FX-890P and the Z-1GR (tools/z1sim.c); untested on a
 * machine. The runtime is in rt/8086/targets/fx890p/: system.asm says where the stacks, PAD and
 * the TIB are. The two targets make the same program: the machines differ in RAM (64 KB in the
 * FX-890P, 32 KB in the others) and in the TARGET- constants. */

static const char *const z1_start[] = {
    "        call    rt_z1_init              ; SI = the end of the assembler area; the BRK key",
    "        mov     sp,si                   ; the return stack: the last 1024 bytes of the area",
    "        sub     si,1024                 ; the data stack, below it",
    "        sti",
    NULL
};

static const char *const z1_exit[] = {
    "        cli",
    "        call    rt_z1_done              ; the ROM's BRK routine back",
    NULL
};

/* the ROM's interrupt handler sets bit 7 of 178Bh when BRK is pressed */
static const char *const z1_brk[] = {
    "        test    byte [178Bh],80h        ; BRK pressed?",
    "        jz      $+5",
    "        call    rt_break",
    NULL
};

static const Platform fx890p = {
    "fx890p", "Casio FX-890P / Z-1 (80C188EB, 16-bit cells): the ROM's routines, a file for BLOAD with -o prog.z1",
    &cpu_80186, NULL, NULL, 0x2000, 0, 0,
    z1_start, z1_exit, z1_brk, 0, MODEL_TINY, "iret", 1, 1664, NULL, 0
};

static const Platform z1gr = {
    "z1gr", "Casio Z-1GR (80C188EB, 16-bit cells): as fx890p, with 32 KB of RAM",
    &cpu_80186, NULL, NULL, 0x2000, 0, 0,
    z1_start, z1_exit, z1_brk, 0, MODEL_TINY, "iret", 1, 1664, "fx890p", 0
};

/* ---- a plain HD61700 machine: 64 KB of RAM and a console byte at FFF0h, nothing else. It is the
 * machine of pkforth's own emulator, tools/hd61700sim.c, which calls the program at 1000h with
 * UA, SX, SY, SZ, $30 and $31 as Casio's machines have them (rt/hd61700/). The data stack (US)
 * grows down from F000h, PAD and the TIB are above it, and the return stack (SS) grows down
 * from FFF0h. */

static const char *const hd61700_start[] = {
    "        PRE     SS,&HFFF0               ; the return stack",
    "        PRE     US,&HF000               ; the data stack",
    NULL
};

static const char *const hd61700_exit[] = { NULL };

static const Platform hd61700 = {
    "hd61700", "plain HD61700 (16-bit cells): 64 KB RAM, console byte at FFF0h (pkforth's tools/hd61700sim)",
    &cpu_hd61700, NULL, NULL, 0x1000, 0xF000, 0xF100,
    hd61700_start, hd61700_exit, NULL, 0, 0, NULL, 0, 0, NULL, 0
};

/* ---- Casio's FX-870P and VX-4, one ROM: an HD61700 at 921 kHz. MODE110(&H1CD0) of BASIC calls the
 * program at 1CD0h in bank 1, in the area that the .bas of pkforth reserves before BASIC's memory.
 * Checked by running the machines' ROM (tools/vxsim.c); untested on a machine. The runtime is in
 * rt/hd61700/targets/fx870p/: system.asm says where the stacks, PAD and the TIB are. The two
 * targets make the same program: the machines differ in RAM (32 KB in the FX-870P, 8 KB in the
 * VX-4) and in the TARGET- constants. */

static const char *const vx_start[] = {
    "        CAL     rt_vx_init              ; $0 = the end of the area; the interrupts",
    "        PRE     SS,$0                   ; the return stack: down from there",
    "        PRE     US,&H1CD0               ; the data stack: the ROM's user stack",
    NULL
};

static const char *const vx_exit[] = {
    "        PST     IE,$31                  ; no interrupts, as MODE110 calls it",
    NULL
};

static const char *const vx_brk[] = {
    "        CAL     rt_break                ; BRK pressed?",
    NULL
};

static const Platform fx870p = {
    "fx870p", "Casio FX-870P (HD61700, 16-bit cells): the ROM's routines, a BASIC loader with -o prog.bas",
    &cpu_hd61700, NULL, NULL, 0x1CD0, 0x18D3, 0x19D5,
    vx_start, vx_exit, vx_brk, 0, 0, "        PST     UA,&H54                 ; the ROM is in bank 0\n        RTN", 0, 256, NULL, 0
};

static const Platform vx4 = {
    "vx4", "Casio VX-4 (HD61700, 16-bit cells): as fx870p, with 8 KB of RAM, or 40",
    &cpu_hd61700, NULL, NULL, 0x1CD0, 0x18D3, 0x19D5,
    vx_start, vx_exit, vx_brk, 0, 0, "        PST     UA,&H54                 ; the ROM is in bank 0\n        RTN", 0, 256, "fx870p", 0
};

const Platform *const platforms[] = { &g850, &z80, &ez80, &ti84ce, &m68k, &ti92p, &lh5801, &pc1500, &m6502, &c64, &m6809,
                                      &i8086, &dos, &fx890p, &z1gr, &hd61700, &fx870p, &vx4, NULL };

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

/* ---- the machine selected, and --playground */

static const Platform *selected;
static int with_playground;

/* the playground's modules for the machine pl: none if it is not a plain one */
static const EmbeddedDir *playground_of(const Platform *pl)
{
    char dir[64];
    if (strcmp(pl->name, pl->cpu->family)) return embedded_dir("");
    snprintf(dir, sizeof dir, "rt/%s/playground", pl->cpu->family);
    return embedded_dir(dir);
}

int platform_select(const Platform *pl, int playground)
{
    selected = pl;
    with_playground = playground;
    return !playground || playground_of(pl)->n > 0;
}

const EmbeddedDir *platform_playground(void)
{
    return with_playground ? playground_of(selected) : embedded_dir("");
}

/* ---- the embedded files */

const EmbeddedDir *embedded_dir(const char *dir)
{
    static const EmbeddedFile none[] = { { 0, 0 } };
    static const EmbeddedDir empty = { "", none, 0 };
    int i;
    for (i = 0; embedded_dirs[i].dir; i++)
        if (strcmp(embedded_dirs[i].dir, dir) == 0) return &embedded_dirs[i];
    return &empty;
}

const EmbeddedFile *embedded_file(const char *dir, const char *name)
{
    const EmbeddedDir *d = embedded_dir(dir);
    int i;
    for (i = 0; i < d->n; i++)
        if (strcmp(d->files[i].name, name) == 0) return &d->files[i];
    return NULL;
}

const EmbeddedDir *cpu_rt(const Cpu *c)
{
    char dir[64];
    snprintf(dir, sizeof dir, "rt/%s", c->family);
    return embedded_dir(dir);
}

const EmbeddedDir *platform_rt(const Platform *pl)
{
    char dir[96];
    snprintf(dir, sizeof dir, "rt/%s/targets/%s", pl->cpu->family, pl->like ? pl->like : pl->name);
    return embedded_dir(dir);
}

const EmbeddedFile *platform_lib(const Platform *pl)
{
    char dir[64];
    snprintf(dir, sizeof dir, "lib/targets/%s", pl->like ? pl->like : pl->name);
    return embedded_file(dir, "prelude.fs");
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

static int dir_provides(const EmbeddedDir *rt, const char *name)
{
    int j;
    for (j = 0; j < rt->n; j++)
        if (module_provides(&rt->files[j], name)) return 1;
    return 0;
}

int platform_provides(const Platform *pl, const char *name)
{
    return dir_provides(platform_rt(pl), name) || (pl == selected && dir_provides(platform_playground(), name));
}

static int text_defines(const char *t, const char *name);

/* add ", or with --playground" to a list of targets, if that option gives the selected machine
 * the word or the routine name */
static void playground_hint(const char *name, char *buf, size_t size)
{
    const EmbeddedDir *rt;
    const EmbeddedFile *lib = embedded_file("lib/playground", "prelude.fs");
    size_t len = strlen(buf);
    if (!selected || with_playground || !(rt = playground_of(selected))->n) return;
    if (dir_provides(rt, name) || (lib && text_defines(lib->text, name)))
        snprintf(buf + len, size - len, ", or with --playground");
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
    playground_hint(name, buf, size);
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
    int i, n = 0;
    size_t len = 0;
    buf[0] = 0;
    for (i = 0; platforms[i]; i++) {
        const EmbeddedFile *lib = platform_lib(platforms[i]);
        if (!lib || !text_defines(lib->text, name)) continue;
        snprintf(buf + len, size - len, "%s%s", n++ ? " or " : "--target ", platforms[i]->name);
        len = strlen(buf);
    }
    if (n) playground_hint(name, buf, size);
    return n ? buf : NULL;
}
