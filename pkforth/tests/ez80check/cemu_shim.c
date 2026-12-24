/* cemu_shim.c - what CEmu's eZ80 core (core/cpu.c) needs of the rest of CEmu, for a plain
 * machine, and a call that runs one instruction (cemu_shim.h). This file is pkforth's (MIT);
 * CEmu's files are downloaded by ez80check.py, never part of the repository. */
#include "cpu.h"
#include "control.h"
#include "interrupt.h"
#include "schedule.h"
#include "port.h"
#include "bus.h"
#include "emu.h"
#include "mem.h"
#include "cemu_shim.h"
#include <stdlib.h>
#include <string.h>

uint8_t *cemu_mem;
uint32_t cemu_writes[CEMU_MAXWRITES];
int cemu_nwrites;
shim_asic_t asic;
control_state_t control;
interrupt_state_t intrpt[2];
static uint32_t stop;                           /* the cycle at which cpu_execute() stops */

/* Memory with no wait states: each access takes one cycle, as on the eZ80's bus (CEmu's
   mem.c adds the TI-84 Plus CE's own: flash wait states, DMA...) */
uint8_t mem_read_cpu(uint32_t address, bool fetch) { (void)fetch; cpu.cycles++; return cemu_mem[address & 0xFFFFFF]; }

void mem_write_cpu(uint32_t address, uint8_t value)
{
    cpu.cycles++;
    address &= 0xFFFFFF;
    cemu_mem[address] = value;
    if (cemu_nwrites < CEMU_MAXWRITES) cemu_writes[cemu_nwrites++] = address;
}

uint8_t port_read_byte(uint16_t addr) { return (addr & 255) == 1 ? 0 : 0xFF; }
void port_write_byte(uint16_t addr, uint8_t value) { (void)addr; (void)value; }
bool unprivileged_code(void) { return false; }
uint32_t sched_event_next_cycle(void) { return stop; }
uint8_t bus_rand(void) { return 0; }
void gui_console_printf(const char *fmt, ...) { (void)fmt; }
void gui_console_err_printf(const char *fmt, ...) { (void)fmt; }

int parity(uint8_t x)                           /* 1: an odd number of bits set */
{
    x ^= x >> 4; x ^= x >> 2; x ^= x >> 1;
    return x & 1;
}

void cemu_init(void)
{
    cemu_mem = calloc(1, 0x1000000);
    if (!cemu_mem) abort();
    cpu_init();
}

int cemu_step(XRegs *x, uint64_t *cycles)
{
    eZ80registers_t *r = &cpu.registers;
    uint32_t start;
    int n = 0;
    r->A = x->a; r->F = x->f; r->I = x->i;
    r->BC = x->bc; r->DE = x->de; r->HL = x->hl; r->IX = x->ix; r->IY = x->iy; r->SPL = x->sp;
    r->_AF = (uint16_t)x->af2; r->_BC = x->bc2; r->_DE = x->de2; r->_HL = x->hl2;
    cpu.ADL = cpu.L = cpu.IL = true;
    cpu.MADL = false;
    cpu.NMI = cpu.IEF1 = cpu.IEF2 = cpu.IEF_wait = cpu.halted = cpu.inBlock = false;
    cpu.PREFIX = 0; cpu.SUFFIX = false;
    cpu.IM = 1;
    cpu_clear_signals();                        /* cpu_init() leaves the ON key's signals pending */
    cpu_flush(x->pc, true);                     /* PC, and the prefetch of its first byte */
    cemu_nwrites = 0;
    start = cpu.cycles;
    do {
        stop = cpu.cycles + 1;
        cpu_execute();
    } while (cpu.inBlock && ++n < 100000);
    *cycles = cpu.cycles - start;
    x->a = r->A; x->f = r->F; x->i = (uint8_t)r->I;
    x->bc = r->BC; x->de = r->DE; x->hl = r->HL; x->ix = r->IX; x->iy = r->IY; x->sp = r->SPL;
    x->pc = r->PC;
    x->af2 = r->_AF; x->bc2 = r->_BC; x->de2 = r->_DE; x->hl2 = r->_HL;
    return r->PC == 0;
}
