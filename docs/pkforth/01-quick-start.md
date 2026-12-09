# 1. Quick start

You need Python 3, a C compiler and z88dk's assembler `z88dk-z80asm` on the PATH (the [root README](https://github.com/monflabs/pocketkit/blob/main/README.md#testing) says where to get it). The commands below run from the repository root.

Build the compiler and its Z80 emulator once:

```sh
python3 pkforth/build.py        # pkforth/pkforth and pkforth/tools/z80sim, on any system
```

(`make -C pkforth` builds the compiler alone; `make -C pkforth tools/z80sim` builds the emulator.)

Write a program in `squares.fs`. Code outside the colon definitions runs while compiling; the program on the machine starts at `MAIN`:

```forth
\ squares.fs
VARIABLE TOTAL
: SQUARE ( n -- n*n ) DUP * ;
: MAIN  0 TOTAL !
        10 1 DO  I SQUARE DUP .  TOTAL +!  LOOP
        CR ." SUM " TOTAL @ . ;
```

Compile it for a plain Z80, assemble it, and run it on pkforth's own Z80 emulator:

```sh
pkforth/pkforth --target z80 squares.fs      # writes squares.asm
z88dk-z80asm -b squares.asm                  # writes squares.bin (and squares.o)
pkforth/tools/z80sim squares.bin
```

`z80sim` prints what the program prints, then, on stderr, how long it ran:

```text
1 4 9 16 25 36 49 64 81
SUM 285 z80sim: returned states=72099
```

For the PC-G850V(S), compile with the default target, `g850`. The kit in `Sharp-PC-G850VS/` makes the files to load:

```sh
python3 Sharp-PC-G850VS/tools/g850build.py squares.fs   # Sharp-PC-G850VS/build/squares.bin, .hex, .txt
```

It compiles the file with pkforth (`--target g850`; more pkforth options can follow the file name) and assembles it. It prints the size and the `USER` command the program needs:

```text
squares: 848 bytes, 0100h-044Fh
wrote Sharp-PC-G850VS/build/squares.bin, Sharp-PC-G850VS/build/squares.hex, Sharp-PC-G850VS/build/squares.txt
on the machine: MON, then USER06FF (or larger), then load, then G100
(this includes 514 bytes for pkforth's stacks; a program that uses files, CIRCLE or PAINT also needs BASIC's free memory above the USER area)
```

The assembly is in `Sharp-PC-G850VS/build/squares.asm`. This version is larger than the 437 bytes of the z80 one: `EMIT` is Forth850's terminal output, and the loop has a BREAK check, which brings in `THROW` and the error message.

- **On the machine:**
  1. In the monitor (`MON`), reserve the user area with `USER` and an end address. It must hold the program and its stacks: `g850build.py` prints an end address that includes them, with their default sizes ([11.1](platforms/g850.md#running-a-program)).
  2. Load the `.hex` or type in the `.txt`.
  3. Start the program with `G100`.

  You can also start it from BASIC with `CALL &H100`.
- **On g800 or rt850:** the same files work. See [the kit's tools](../g850/tools.md), or `pocket test` and `pocket run` ([My first project](../cli/first-project.md)).

The program returns to the monitor, to BASIC or (on z80sim) to the end of the run when the entry word ends, when it runs `BYE`, or after an uncaught error. An uncaught error prints `ERROR n` first, except -1 (`ABORT`), -2 (`ABORT"`) and -56, which leave quietly ([4.5](04-runtime-model.md#45-execution-tokens-defer-catch)).

For complete programs, see the [example applications](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/examples/forth/README.md) of the kit: each does a real job and shows a part of pkforth.
