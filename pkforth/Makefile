# pkforth (Pocket Forth) - a Forth compiler for the Z80, the eZ80, the 68000, the LH5801, the 6502, the 6809,
# the 8086 and the HD61700.
# Plain C99 + standard library. Without make:
#   cc -std=c99 -O2 -o tools/embed tools/embed.c
#   tools/embed src/embedded.c rt/*/*.asm rt/*/targets/*/*.asm rt/*/playground/*.asm lib/*.fs lib/float/*.fs lib/targets/*/*.fs lib/playground/*.fs
#   cc -std=c99 -O2 -Isrc -o pkforth src/*.c src/*/*.c

CC      ?= cc
CFLAGS  ?= -std=c99 -O2 -Wall -Wextra -pedantic
SRCS    := $(wildcard src/*.c src/front/*.c src/ir/*.c src/analyze/*.c src/gen/*.c src/z80/*.c src/ez80/*.c src/m68k/*.c src/lh5801/*.c src/m6502/*.c src/m6809/*.c src/i86/*.c src/hd61700/*.c src/asm/*.c)
SRCS    := $(filter-out src/embedded.c,$(SRCS)) src/embedded.c
HDRS    := $(wildcard src/*.h src/*/*.h)
# every processor's and machine's runtime modules and preludes; embed groups them by folder
EMBEDS  := $(sort $(wildcard rt/*/*.asm rt/*/targets/*/*.asm rt/*/playground/*.asm lib/*.fs lib/float/*.fs lib/targets/*/*.fs lib/playground/*.fs))

pkforth: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) -Isrc -o $@ $(SRCS)

src/embedded.c: tools/embed $(EMBEDS)
	tools/embed $@ $(EMBEDS)

tools/embed: tools/embed.c
	$(CC) $(CFLAGS) -o $@ $<

# the plain Z80 machine the tests run on (--target z80)
tools/z80sim: tools/z80sim.c tools/simapi.h
	$(CC) $(CFLAGS) -o $@ $<

# the plain eZ80 machine in ADL mode (--target ez80)
tools/ez80sim: tools/ez80sim.c tools/simapi.h
	$(CC) $(CFLAGS) -o $@ $<

# the plain 68000 (--target m68k): Musashi's core, with the opcode tables m68kmake writes
MUSASHI = tools/ext/musashi
build/musashi/m68kops.c: $(MUSASHI)/m68kmake.c $(MUSASHI)/m68k_in.c
	mkdir -p build/musashi
	$(CC) -O2 -o build/musashi/m68kmake $(MUSASHI)/m68kmake.c
	build/musashi/m68kmake build/musashi $(MUSASHI)/m68k_in.c

tools/m68ksim: tools/m68ksim.c tools/simapi.h tools/m68ksim_conf.h build/musashi/m68kops.c $(wildcard $(MUSASHI)/*.[ch])
	$(CC) -std=c99 -O2 -w '-DMUSASHI_CNF="m68ksim_conf.h"' -Itools -I$(MUSASHI) -Ibuild/musashi -o $@ \
	    tools/m68ksim.c $(MUSASHI)/m68kcpu.c build/musashi/m68kops.c $(MUSASHI)/softfloat/softfloat.c -lm

# the plain LH5801 (--target lh5801): MAME's core, compiled as C++
tools/lh5801sim: tools/lh5801sim.cpp tools/simapi.h tools/ext/mame-lh5801/5801tbl.hxx
	$(CC) -x c++ -std=c++11 -fno-exceptions -fno-rtti -O2 -w -Itools/ext/mame-lh5801 -o $@ tools/lh5801sim.cpp

# the plain 6502 (--target 6502) and the Commodore 64's stand-ins (--target c64)
tools/m6502sim: tools/m6502sim.c tools/simapi.h
	$(CC) $(CFLAGS) -o $@ $<

tools/m6809sim: tools/m6809sim.c tools/m6809core.h tools/simapi.h
	$(CC) $(CFLAGS) -o $@ $<

# the plain 8086 (--target 8086)
tools/i86sim: tools/i86sim.c tools/i86core.h tools/simapi.h
	$(CC) $(CFLAGS) -o $@ $<

# the plain HD61700 (--target hd61700)
tools/hd61700sim: tools/hd61700sim.c tools/hd61700core.h tools/simapi.h
	$(CC) $(CFLAGS) -o $@ $<

# Casio's FX-870P and VX-4, with the machines' ROM (--target fx870p and vx4)
tools/vxsim: tools/vxsim.c tools/hd61700core.h
	$(CC) $(CFLAGS) -o $@ tools/vxsim.c

# Casio's Z-1 family, with the machine's ROM (--target fx890p and z1gr)
tools/z1sim: tools/z1sim.c tools/i86core.h
	$(CC) $(CFLAGS) -o $@ $<

# the tests (they need Python 3; z88dk, if installed, is the reference of tests/asm_check.py); check.py also runs them without make
PY ?= python3

test: pkforth tools/z80sim tools/ez80sim tools/m68ksim tools/lh5801sim tools/m6502sim tools/m6809sim tools/i86sim tools/z1sim tools/hd61700sim tools/vxsim
	$(PY) check.py --quick

check: pkforth tools/z80sim tools/ez80sim tools/m68ksim tools/lh5801sim tools/m6502sim tools/m6809sim tools/i86sim tools/z1sim tools/hd61700sim tools/vxsim
	$(PY) check.py

clean:
	rm -f pkforth tools/embed tools/z80sim tools/ez80sim tools/m68ksim tools/lh5801sim tools/m6502sim tools/m6809sim tools/i86sim tools/z1sim tools/hd61700sim tools/vxsim src/embedded.c src/embedded.c.files

.PHONY: check test clean
