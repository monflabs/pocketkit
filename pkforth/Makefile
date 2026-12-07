# pkforth (Pocket Forth) - Forth850-compatible compiler to Z80 assembly.
# Plain C99 + standard library. Without make:
#   cc -std=c99 -O2 -o tools/embed tools/embed.c
#   tools/embed src/embedded.c -a z80_rt_modules rt/z80/*.asm -a g850_rt_modules rt/g850/*.asm \
#               -a forth_lib_files lib/prelude.fs
#   cc -std=c99 -O2 -Isrc -o pkforth src/*.c src/*/*.c

CC      ?= cc
CFLAGS  ?= -std=c99 -O2 -Wall -Wextra -pedantic
SRCS    := $(wildcard src/*.c src/front/*.c src/ir/*.c src/analyze/*.c src/z80/*.c)
SRCS    := $(filter-out src/embedded.c,$(SRCS)) src/embedded.c
HDRS    := $(wildcard src/*.h src/*/*.h)
RT      := $(sort $(wildcard rt/z80/*.asm))
RT_G850 := $(sort $(wildcard rt/g850/*.asm))
LIB     := lib/prelude.fs

pkforth: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) -Isrc -o $@ $(SRCS)

src/embedded.c: tools/embed $(RT) $(RT_G850) $(LIB)
	tools/embed $@ -a z80_rt_modules $(RT) -a g850_rt_modules $(RT_G850) -a forth_lib_files $(LIB)

tools/embed: tools/embed.c
	$(CC) $(CFLAGS) -o $@ $<

test: pkforth
	python3 tests/run_tests.py

clean:
	rm -f pkforth tools/embed src/embedded.c

.PHONY: test clean
