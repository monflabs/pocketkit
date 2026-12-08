# 1. Quick start

Build the compiler once:

```sh
make -C pkforth                 # or, on any system: python3 pkforth/build.py
```

Write a program. Code outside the colon definitions runs while compiling; the program on the machine starts at `MAIN`:

```forth
\ squares.fs
VARIABLE TOTAL
: SQUARE ( n -- n*n ) DUP * ;
: MAIN  0 TOTAL !
        10 1 DO  I SQUARE DUP .  TOTAL +!  LOOP
        CR ." SUM " TOTAL @ . ;
```

Compile and assemble. Only z88dk's `z88dk-z80asm` is needed for this. Then try it on pkforth's own Z80 emulator:

```sh
pkforth/pkforth --target z80 squares.fs -o pkforth/build/squares.asm
z88dk-z80asm -b pkforth/build/squares.asm                   # pkforth/build/squares.bin
python3 pkforth/build.py                                    # also builds tools/z80sim
pkforth/tools/z80sim pkforth/build/squares.bin              # 1 4 9 16 25 36 49 64 81
                                                            # SUM 285
```

For the PC-G850V(S), compile with the default target, `g850`. The kit in `Sharp-PC-G850VS/` makes the files to load:

```sh
pkforth/pkforth squares.fs -o pkforth/build/squares.asm
python3 Sharp-PC-G850VS/tools/g850build.py pkforth/build/squares.asm   # Sharp-PC-G850VS/build/squares.bin, .hex, .txt
```

- **On the machine:**
  1. In the monitor (`MON`), reserve the user area with `USER` and an end address. It must hold the program and its stacks: add at least 384 bytes to the end address `g850build.py` prints for the code ([11.1](platforms/g850.md#running-a-program)).
  2. Load the `.hex` or type in the `.txt`.
  3. Start the program with `G100`.

  You can also start it from BASIC with `CALL &H100`.
- **On g800 or rt850:** the same files work. See [Getting started](../../Sharp-PC-G850VS/docs/01-getting-started.md).

The program returns to the monitor, to BASIC or (on z80sim) to the end of the run when the entry word ends, when it runs `BYE`, or after an uncaught error. An uncaught error prints `ERROR n` first.
