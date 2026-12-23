/* z80.h - what z80_gen.c and z80_peep.c share. */
#ifndef Z80_H
#define Z80_H

#include "../gen/gen.h"

/* the assembly peephole passes (z80_peep.c), on the lines of one word */
void peephole_asm(Lines *ls);
void redundant_loads(Gen *g, Lines *ls);
void use_djnz(Lines *ls);
void use_jr(Lines *ls);
/* T-states of one instruction line, roughly: to compare two versions of a loop */
int tstates(const char *l);

#endif
