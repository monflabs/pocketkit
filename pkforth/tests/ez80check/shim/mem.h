/* mem.h - in place of CEmu's own (core/mem.h): the memory that CEmu's eZ80 core reads and
 * writes, defined in cemu_shim.c. */
#ifndef EZ80CHECK_MEM_H
#define EZ80CHECK_MEM_H
#include <stdbool.h>
#include <stdint.h>
uint8_t mem_read_cpu(uint32_t address, bool fetch);
void mem_write_cpu(uint32_t address, uint8_t value);
#endif
