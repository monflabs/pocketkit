# pkforth (Pocket Forth) - Forth850-compatible compiler to Z80 assembly.
# Plain C99 + standard library. Without make:
#   cc -std=c99 -O2 -o tools/embed tools/embed.c
#   tools/embed src/embedded.c rt/*/*.asm rt/*/targets/*/*.asm lib/*.fs lib/targets/*.fs
#   cc -std=c99 -O2 -Isrc -o pkforth src/*.c src/*/*.c

CC      ?= cc
CFLAGS  ?= -std=c99 -O2 -Wall -Wextra -pedantic
SRCS    := $(wildcard src/*.c src/front/*.c src/ir/*.c src/analyze/*.c src/gen/*.c src/z80/*.c src/ez80/*.c)
SRCS    := $(filter-out src/embedded.c,$(SRCS)) src/embedded.c
HDRS    := $(wildcard src/*.h src/*/*.h)
# every processor's and machine's runtime modules and preludes; embed groups them by folder
EMBEDS  := $(sort $(wildcard rt/*/*.asm rt/*/targets/*/*.asm lib/*.fs lib/targets/*.fs))

pkforth: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) -Isrc -o $@ $(SRCS)

src/embedded.c: tools/embed $(EMBEDS)
	tools/embed $@ $(EMBEDS)

tools/embed: tools/embed.c
	$(CC) $(CFLAGS) -o $@ $<

# the plain Z80 machine the tests run on (--target z80)
tools/z80sim: tools/z80sim.c src/z80/z80cpu.h
	$(CC) $(CFLAGS) -o $@ $<

# the plain eZ80 machine in ADL mode (--target ez80)
tools/ez80sim: tools/ez80sim.c
	$(CC) $(CFLAGS) -o $@ $<

# the tests (they need Python 3 and z88dk); check.py also runs them without make
PY ?= python3

test: pkforth tools/z80sim tools/ez80sim
	$(PY) check.py --quick

check: pkforth tools/z80sim tools/ez80sim
	$(PY) check.py

clean:
	rm -f pkforth tools/embed tools/z80sim tools/ez80sim src/embedded.c src/embedded.c.files

.PHONY: check test clean
