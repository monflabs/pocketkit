/* cpu.c - the processors a program can be compiled for (see cpu.h). */
#include "cpu.h"
#include "cell.h"

/* Z80: 16-bit cells stored low byte first; a DEFER is "jp action" (C3h, then the address). */
const Cpu cpu_z80 = {
    "z80", 16, 0, 1, 0x8000, { 0xC3 }, 1, &target_z80
};

const Cpu *cpu = &cpu_z80;

int cell_bits = 16;
int cell_big_endian = 0;

void cpu_select(const Cpu *c)
{
    cpu = c;
    cell_bits = c->cell_bits;
    cell_big_endian = c->big_endian;
}
