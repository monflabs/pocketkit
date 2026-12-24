/* emu.h - in place of CEmu's own (core/emu.h), for its eZ80 core alone (cemu_shim.c): what
 * core/cpu.c uses of it. */
#ifndef EZ80CHECK_EMU_H
#define EZ80CHECK_EMU_H
#include <stdbool.h>
#include <stdint.h>
void gui_console_printf(const char *fmt, ...);
void gui_console_err_printf(const char *fmt, ...);
typedef struct { bool im2; } shim_asic_t;   /* CEmu's asic_state: cpu.c reads im2 only */
extern shim_asic_t asic;
#endif
