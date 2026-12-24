/* cemu_shim.h - CEmu's eZ80 core (core/cpu.c, downloaded by ez80check.py), run alone, one
 * instruction at a time, on a plain machine: 16 MB of memory with no wait states (one cycle
 * an access), no
 * interrupts, I/O port 1 reading 0 and the others FFh, as ez80sim. */
#ifndef CEMU_SHIM_H
#define CEMU_SHIM_H
#include <stdint.h>

typedef struct {
    uint8_t a, f, i;
    uint32_t bc, de, hl, ix, iy, sp, pc;
    uint32_t af2, bc2, de2, hl2;
} XRegs;

#define CEMU_MAXWRITES 4096
extern uint8_t *cemu_mem;                       /* 16 MB */
extern uint32_t cemu_writes[CEMU_MAXWRITES];    /* the addresses the last instruction wrote */
extern int cemu_nwrites;

void cemu_init(void);
/* One instruction in ADL mode, a block instruction (LDIR...) to its end: the registers in
 * and out, the cycles it took; returns 1 if CEmu trapped it (an opcode the eZ80 does not
 * have: a restart at 000000h). */
int cemu_step(XRegs *r, uint64_t *cycles);

#endif
