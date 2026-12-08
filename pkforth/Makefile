# pkforth (Pocket Forth) - Forth850-compatible compiler to Z80 assembly.
# Plain C99 + standard library. Without make:
#   cc -std=c99 -O2 -o tools/embed tools/embed.c
#   tools/embed src/embedded.c -a z80_rt_modules rt/z80/*.asm -a target_g850_modules rt/z80/targets/g850/*.asm \
#               -a target_z80_modules rt/z80/targets/z80/*.asm -a forth_lib_files lib/prelude.fs \
#               -a target_g850_lib lib/targets/g850.fs
#   cc -std=c99 -O2 -Isrc -o pkforth src/*.c src/*/*.c

CC      ?= cc
CFLAGS  ?= -std=c99 -O2 -Wall -Wextra -pedantic
SRCS    := $(wildcard src/*.c src/front/*.c src/ir/*.c src/analyze/*.c src/z80/*.c)
SRCS    := $(filter-out src/embedded.c,$(SRCS)) src/embedded.c
HDRS    := $(wildcard src/*.h src/*/*.h)
RT      := $(sort $(wildcard rt/z80/*.asm))
RT_G850 := $(sort $(wildcard rt/z80/targets/g850/*.asm))
RT_Z80  := $(sort $(wildcard rt/z80/targets/z80/*.asm))
LIB     := lib/prelude.fs
LIB_G850 := $(sort $(wildcard lib/targets/g850.fs))

pkforth: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) -Isrc -o $@ $(SRCS)

src/embedded.c: tools/embed $(RT) $(RT_G850) $(RT_Z80) $(LIB) $(LIB_G850)
	tools/embed $@ -a z80_rt_modules $(RT) -a target_g850_modules $(RT_G850) -a target_z80_modules $(RT_Z80) -a forth_lib_files $(LIB) -a target_g850_lib $(LIB_G850)

tools/embed: tools/embed.c
	$(CC) $(CFLAGS) -o $@ $<

# the plain Z80 machine the tests run on (--target z80)
tools/z80sim: tools/z80sim.c src/z80/z80cpu.h
	$(CC) $(CFLAGS) -o $@ $<

# the tests (they need Python 3 and z88dk); check.py also runs them without make
PY ?= python3

test: pkforth tools/z80sim
	$(PY) check.py --quick

check: pkforth tools/z80sim
	$(PY) check.py

clean:
	rm -f pkforth tools/embed tools/z80sim src/embedded.c

.PHONY: check test clean
