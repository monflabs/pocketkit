# 1. Quick start

Build the compiler once:

```sh
make -C forth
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

Compile, assemble and run:

```sh
pkforth/pkforth squares.fs -o build/squares.asm
python3 tools/g850build.py build/squares.asm   # build/squares.bin, .hex, .txt
```

- **On the machine:**
  1. In the monitor (`MON`), reserve the user area with `USER` and an end address. `g850build.py` prints the minimum to use.
  2. Load the `.hex` or type in the `.txt`.
  3. Start the program with `G100`.

  You can also start it from BASIC with `CALL &H100`.
- **On g800 or rt850:** the same files work. See [Getting started](../../docs/01-getting-started.md).

The program returns to the monitor or BASIC when the entry word ends, when it runs `BYE`, or after an uncaught error. An uncaught error prints `ERROR n` first.
