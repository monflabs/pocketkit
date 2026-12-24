# 9.8 TI-92 Plus (`--target ti92p`)

The TI-92 Plus has a 68000 and AMS, the operating system of TI's 68000 calculators, which runs assembly programs. pkforth compiles for it with the 68000 back end ([9.7](m68k.md)): 32-bit cells, no floating point yet.

**Untested on a calculator.** The code pkforth writes for this target runs in pkforth's tests on m68ksim, which loads the program file as AMS would and stands in for the four ROM calls it makes ([below](#testing-without-a-calculator)). AMS itself has not run it.

```sh
pkforth/pkforth --target ti92p prog.fs                                 # writes prog.asm
python3 pkforth/tools/asm68k.py prog.asm -o prog.bin --reloc prog.rel  # at 0, with its relocations
python3 pkforth/tools/to9xz.py prog.bin prog.rel                       # writes prog.9xz, program prog
```

Send `prog.9xz` with TI Connect or TiLP, then run it from the home screen as `prog()`.

## The program

The facts below come from GCC4TI, the continuation of TIGCC, the C compiler for TI's 68000 calculators: its linker writes the program format (`ld-tigcc/export/exp_tios.c`), and its headers give the ROM calls' numbers (`include/C/graph.h`).

| | |
|---|---|
| Format | an ASM program (tag F3h): the code, a 0000h, then a relocation table, which AMS reads backwards from the tag. AMS loads the program anywhere in RAM and adds its address to each 32-bit field the table lists |
| Size | relocations are 2-byte offsets: a program stays under 32 KB |
| `.9xz` | `tools/to9xz.py prog.bin prog.rel [--name NAME] [--folder main]`: GCC4TI's layout, a variable of type 21h in folder `main` |
| ROM calls | through the jump table whose address is at 0000C8h: entry n holds the address of ROM call n. Arguments go on the stack, the last one first, a `short` as a word; a call may change D0–D2 and A0–A1 |

Since the program moves, its addresses are labels that the relocations fix, and `asm68k.py --reloc` lists the fields. An address the program computes at compile time stays a label plus an offset (`B 1+ CONSTANT X` is `v_b+1`), and pkforth refuses the arithmetic that would turn it into a plain number (`an address cannot be used as a number at compile time`).

## Start and end

The program's first bytes:
1. save D3–D7 and A2–A6 on AMS's stack, as TIGCC's programs do;
2. save SP; the return stack is AMS's own;
3. set A6 to the end of the data stack, an area of the program;
4. set the 6×8 font (`FontSetSys`, 18Fh), keeping AMS's, and clear the screen (`ClrScr`, 19Eh);
5. call the entry word.

At the end they put SP back, set AMS's font again, take back D3–D7 and A2–A6 and return to AMS. The screen keeps what the program wrote until AMS draws over it.

## Memory

The data stack (1024 cells), `PAD` (256 bytes) and `TIB` (256 bytes) are areas at the end of the program, so the program file holds them: 4.5 KB of zeros. `PAD` and `TIB` are labels (`rt_pad`, `rt_tib`) and not fixed addresses: at compile time, the evaluator sees them as 0.

## Console

`rt/m68k/targets/ti92p/console.asm`. `rt_emit` keeps every register and writes in the 6×8 font, on 40 columns, over the screen but its status line (`ScrRect`, 2Fh):
- a character is drawn by `DrawChar` (1A4h) with `A_REPLACE`; when the line is full, the next character goes to the next line;
- LF (0Ah, `CR`) moves to the next line; at the bottom, `ScrRectScroll` (18Bh) moves the text up a line and clears the last one (`A_REVERSE`);
- a form feed (0Ch, `PAGE`) clears the screen (`ClrScr`) and moves to the top.

There are no input words, no cursor words and no BREAK test yet.

## Testing without a calculator

`m68ksim --ti92p prog.9xz` checks the file (its header, sizes, checksum and tag), loads the program at 040002h, applies the relocation table as AMS does, and calls it. The jump table leads each ROM call to a stand-in:
- `DrawChar` must be called with `A_REPLACE`, at a character position, in the 6×8 font (the font starts as another one, so that a program that does not set it fails);
- `ScrRectScroll` must scroll `ScrRect` by 8 rows, clearing;
- the stand-ins keep a 40 × 15 text screen: a line that scrolls off the top, and at the end the lines on the screen, go to stdout;
- each stand-in changes D0–D2 and A0–A1, as AMS may, and any other ROM call stops the machine;
- at the end, D3–D7, A2–A6 and SP must be as they were.

The tests run on it like on the plain 68000:

```sh
python3 pkforth/tests/run_tests.py --target ti92p
python3 pkforth/tests/suite.py --target ti92p
```

This checks the code pkforth writes around AMS: the relocations, the packer, the start and the end, the registers, and how the console calls the ROM. It cannot check AMS itself, the screen or the font. `fuzz.py` does not run there: it reads its results at a fixed `PAD`.
