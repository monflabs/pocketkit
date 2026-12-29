/* cpu.c - the processors a program can be compiled for (see cpu.h). */
#include "cpu.h"
#include "cell.h"
#include <ctype.h>
#include <stddef.h>

/* Z80: 16-bit cells stored low byte first; a DEFER is "jp action" (C3h, then the address). */
const Cpu cpu_z80 = {
    "z80", "z80", 0, 16, 0, 1, 0x8000, { 0xC3 }, 1, &target_z80, 0, 0, 1
};

/* eZ80 in ADL mode: 24-bit cells, low byte first; a DEFER is "jp action" (C3h, then the
 * 3-byte address). */
const Cpu cpu_ez80 = {
    "ez80", "ez80", 0, 24, 0, 1, 0x8000, { 0xC3 }, 1, &target_ez80, 0, 0, 0
};

/* 68000: 32-bit cells, high byte first, words and longs at even addresses; a DEFER is
 * "jmp action" (4EF9h, then the 4-byte address). */
const Cpu cpu_m68k = {
    "m68k", "m68k", 0, 32, 1, 2, 0x10000, { 0x4E, 0xF9 }, 2, &target_m68k, 0, 1, 0
};

/* Sharp's LH5801 (PC-1500): 16-bit cells, high byte first as in its instructions and on its
 * stack; a DEFER is "JMP action" (BAh, then the address, high byte first). */
const Cpu cpu_lh5801 = {
    "lh5801", "lh5801", 0, 16, 1, 1, 0x8000, { 0xBA }, 1, &target_lh5801, 0, 0, 1
};

/* MOS Technology's 6502 (NMOS): 16-bit cells, low byte first as in its instructions; a DEFER
 * is "JMP action" (4Ch, then the address, low byte first). */
const Cpu cpu_6502 = {
    "6502", "6502", 0, 16, 0, 1, 0x8000, { 0x4C }, 1, &target_6502, 0, 0, 0
};

/* Motorola's 6809: 16-bit cells, high byte first as in its instructions; a DEFER is "JMP action"
 * (7Eh, then the address, high byte first). */
const Cpu cpu_6809 = {
    "6809", "6809", 0, 16, 1, 1, 0x8000, { 0x7E }, 1, &target_6809, 0, 0, 0
};

/* Intel's 8086 and 8088: 16-bit cells, low byte first; an address is an offset in a segment. A
 * DEFER is a cell of the data space. */
const Cpu cpu_8086 = {
    "8086", "8086", 0, 16, 0, 1, 0x8000, { 0 }, 0, &target_8086, 1, 0, 0
};

/* the 80186 and 80188, and those that run their instructions: the 80C188EB, NEC's V20 and V30,
 * the 80286 and later in real mode */
const Cpu cpu_80186 = {
    "80186", "8086", 1, 16, 0, 1, 0x8000, { 0 }, 0, &target_8086, 1, 0, 0
};

/* Hitachi's HD61700 (Casio's PB-1000, FX-870P, VX-4): 16-bit cells, low byte first as in its
 * instructions; a DEFER is "JP action" (37h, then the address, low byte first). */
const Cpu cpu_hd61700 = {
    "hd61700", "hd61700", 0, 16, 0, 1, 0x8000, { 0x37 }, 1, &target_hd61700, 0, 0, 0
};

/* test CPUs: the evaluator only (cpu.h) */
static const Cpu cpu_eval24 = {
    "eval24", "eval24", 0, 24, 0, 1, 0x8000, { 0xC3 }, 1, NULL, 0, 0, 0
};
static const Cpu cpu_eval32 = {
    "eval32", "eval32", 0, 32, 1, 2, 0x8000, { 0x4E, 0xF9 }, 2, NULL, 0, 0, 0     /* 68000: jmp abs.l */
};

const Cpu *const cpus[] = { &cpu_z80, &cpu_ez80, &cpu_m68k, &cpu_lh5801, &cpu_6502, &cpu_6809, &cpu_8086, &cpu_80186, &cpu_hd61700, &cpu_eval24, &cpu_eval32, NULL };

const Cpu *cpu_find(const char *name)
{
    int i;
    for (i = 0; cpus[i]; i++) {
        const char *a = cpus[i]->name, *b = name;
        while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) a++, b++;
        if (!*a && !*b) return cpus[i];
    }
    return NULL;
}

const Cpu *cpu = &cpu_z80;

int cell_bits = 16;
int cell_big_endian = 0;

void cpu_select(const Cpu *c)
{
    cpu = c;
    cell_bits = c->cell_bits;
    cell_big_endian = c->big_endian;
}
