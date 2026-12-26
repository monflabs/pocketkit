---
name: g850-pkforth
description: Write, compile, test, emulate and deploy Forth programs for the Sharp PC-G850V/PC-G850VS with pkforth, the repository's Forth-to-Z80 compiler (Forth850-compatible), including its machine words (graphics, keys, sound, files, BASIC's decimal numbers). Use when asked to write Forth for the PC-G850, to use pkforth, or to run a .fs program on the machine or its emulators.
---

# Forth for the PC-G850V(S) with pkforth

**What pkforth is.** pkforth (`../pkforth/`) compiles a whole Forth program ahead of time into native Z80 code, which runs on the machine without any Forth system. It is compatible with Forth850, the machine's resident Forth, and adds the PC-G850VS machine words. The kit (`Sharp-PC-G850VS/`) compiles, tests and runs pkforth programs on the real ROM.

**Run every command from the `Sharp-PC-G850VS/` folder.** All paths below are relative to it. pkforth is built automatically by the tools below; you never need to call it by its path.

## 1. One-time setup

- **Once:** `python3 roms/fetch.py` (the ROM image; it asks whether the user owns the machine: ask the user, never answer it for them), then `python3 tools/rt850/rtbuild.py` (the emulator and snapshots).
- **Also needed:** Python 3 and a C compiler. pkforth compiles and assembles the program itself; z88dk is only for assembly sources.
- **Check:** `python3 forth/examples.py loan` must print `1/1 passed`.

## 2. The workflow

1. **Write** `prog.fs`: the skeleton is in section 3. Read section 4 first: a compiled Forth is not an interactive one.
2. **Put the test in the source** as `\ …` comment lines (section 6): the keys typed and what the screen, memory or LCD must show at the end.
3. **Test on the real ROM:**
   ```sh
   python3 tools/g850test.py path/prog.fs -v      # -v: final screen, status, T-states, size
   python3 tools/g850test.py path/prog.fs -a      # also the 144x48 LCD as # and . (check graphics)
   ```
   - **What it does:** compiles with pkforth `--target g850`, runs the program on rt850 in a machine with `MON USER3FFF` done, and checks the expect lines.
   - **Iterate** until `ok`. Compile errors come as `file:line:col: error: …`.
4. **Build the transfer files:**
   ```sh
   python3 tools/g850build.py path/prog.fs [--size]      # pkforth options after the file
   ```
   Useful pkforth options (all in `../docs/pkforth/02-command-line.md`): `--size` (smaller, slightly slower code), `--entry WORD` (start at WORD instead of `MAIN`), `--no-break` (no BREAK checks), `--dstack N` / `--rstack N` (bytes, defaults 256 / 128), `--float bcd` (BASIC's 10-digit numbers as the floats; `--float f64`: IEEE double precision), `--fstack N` (floats on the float stack, default 16). The `USER` address printed assumes the default stack sizes. Put the same options in the source as a `\ pkforth …` line so that `g850test.py` uses them too.
   It writes `build/prog.bin`, `.hex` and `.txt`, in the kit's `build/` folder, which git ignores (so building never changes tracked files), and prints the `USER` end address, including the stacks (386 bytes with the default sizes, 514 with `--float bcd`; it counts the `--dstack`, `--rstack` and `--fstack` you give).
5. **Run it by hand in g800**, if it is installed: `python3 tools/play.py path/prog.fs` (always with `USER3FFF`, so the program and its stacks must fit in 0100h–3FFFh; it compiles with pkforth's default options; `--no-run` only prepares `build/play/`).
   - **Tell the user:** press **N** if it asks `MEMORY CLEAR O.K.?`, then type `MON` RETURN and `G100` RETURN.
   - **You can't see g800's window:** only rt850 results count as tested.
6. **Deploy to a real machine** (../docs/g850/01-running-programs.md 1.2):
   - `MON`, then `USER` plus the end address printed (`USER3FFF` fits any program up to about 15 KB and leaves BASIC its memory);
   - load the `.hex` with `R` and `tools/sendhex.py`, or type in the `.txt` with `S0100`;
   - start with `G100`, or `CALL &H100` from BASIC.

   Deploying needs the user's hardware. Give the steps; don't claim it was done.

## 3. Program skeleton

```forth
\ One line: what the program does, how to use it.
\ setup keys 2C 2D 28
\ expect text 0 "N? 12"
\ expect text 1 "144"
CREATE BUF 8 ALLOT                       \ data: built at compile time
: SQUARE ( n -- n*n )  DUP * ;
: READ-NUMBER ( -- n )  BUF 6 ACCEPT  BUF SWAP  0. 2SWAP >NUMBER 2DROP D>S ;
: MAIN  PAGE ." N? " READ-NUMBER CR SQUARE . ;   \ the program starts at MAIN
```

This exact program passes `g850test.py`: it types `12` and RETURN, and checks that `144` is printed.

`>NUMBER` reads a 16-bit integer only. To read a decimal number such as `17.5`, or a large one, read it as a float: `BUF 16 ACCEPT BUF SWAP >FLOAT` (`( c-addr u -- r true | false )`), or with `--float bcd` BASIC's `VAL` (`BUF SWAP VAL`, as `loan.fs` does). For output, `F.` prints a float; with `--float bcd`, `STR$ ( F: r -- ) ( -- c-addr u )` gives the text of BASIC's PRINT, with no leading space.

## 4. How pkforth differs from an interactive Forth

- **Two phases.**
  - Code **outside** definitions runs **at compile time**, on the PC: constants, tables with `CREATE` `,` `C,` `ALLOT`, `DOES>` words, your `IMMEDIATE` words.
  - Only what `MAIN` reaches is compiled for the machine (`--entry WORD` changes the root).
  - Unreachable words are not compiled, so they are not checked either.
- **Compile-time only:** `HERE` `ALLOT` `,` `C,` and defining words used at run time are compile errors (use `[ HERE ] LITERAL`).
- **No interpreter at run time:** `EVALUATE`, `WORD`, `PARSE`, `FIND` and `STATE` don't exist on the machine.
- **Return stack:** `>R` must balance within a word.
- **Errors:** `CATCH`/`THROW` work, and an uncaught THROW prints `ERROR n`.
- **BREAK:** checked on backward branches. It throws -28 and stops the program. `--no-break` removes the checks.
- **Numbers.**
  - Cells are 16 bits; doubles are written `1.5` or `12.` (a dot makes a **double**, not a float).
  - **Floats** need an exponent: `1.5E`. The words: `F+ F- F* F/ F. F< F= FABS FLOOR FROUND S>F F>S >FLOAT FDUP FSWAP FOVER FDROP F@ F! FCONSTANT FVARIABLE`… `F.` prints `0.5` as `.5`. The format is chosen with `--float` (put `\ pkforth --float …` in the source); write the program with the float words only (`FDUP`, not `2DUP`) and it works with each:
    - `f32` (the default): IEEE single precision (about 7 digits), two cells on the data stack. An overflow or a division by zero gives an infinity (`F.` prints `inf`), not an exception. There is **no FSQRT or trig**.
    - `f32-stack`: the same on a float stack of its own.
    - `f64` and `f64-stack`: IEEE **double precision** (about 16 digits; `F.` prints 16), four cells on the data stack or on a float stack. Complete like `f32`, but mostly in Forth: about 15 times slower (`F+` about 14,000 T-states, `F*` 36,000) and about 3 KB more code.
    - `bcd`: **BASIC's decimal numbers** (10 digits, the ROM's math), on a float stack: `2E FSQRT F.` prints `1.414213562`; BASIC's functions are `FSQRT FSIN FCOS FATAN FLN FEXP F** FSGN …`, plus `VAL STR$ HEX$ DMS$`. An overflow throws -43.
  - **BASIC's variables:** `B! A` and `B@ A` (A–Z need no memory); arrays with `9 DIM C()` or `2 3 DIM M(,)`, run inside a word (it is BASIC's `DIM`: the array is in BASIC's memory, above the USER area), then `5E 1 2 B! M(,)` and `1 2 B@ M(,)` (a number variable needs `--float bcd`; string variables work with every format).
  - **Set the angle unit with `DEGREE`, `RADIAN` or `GRAD` before any trig:** it is the machine's setting, not yours.
  - **Speed:** `F*` takes about 2,000 T-states with `f32`, 10,000–24,000 with `bcd` and 36,000 with `f64`. Use cells, or fixed point with `M*`/`*/`, in inner loops.
- **What the program sees:** pkforth's docs (`../docs/pkforth/`) give the full word list:
  - 05-words.md covers every word, with examples;
  - platforms/g850-words.md covers the machine words;
  - 07-differences-from-forth850.md lists the differences from Forth850.

  Check a word there before using it.

## 5. Machine words and facts (`--target g850`)

- **Screen.**
  - 24 × 6 characters. `PAGE` clears; `AT-XY ( x y )`.
  - `EMIT` wraps lazily, so a full 24-character line then `CR` does not leave a blank line. A new line at the bottom scrolls.
  - The cursor is not reset when the program starts again, so start with `PAGE` or `AT-XY`.
- **Keys.**
  - `KEY` (shows the cursor) and `GETKEY` wait for a key. `INKEY` and `KEY?` don't wait. `ACCEPT ( addr n -- n' )` reads a line, with Forth850's editor.
  - In tests, polling code (`INKEY` loops) needs `\ setup keybusy 100000`.
- **Graphics.** 144 × 48 dots, x 0–143, y 0–47; BASIC's names in Forth order:
  - `x y PSET`, `PRESET`, `POINT`;
  - `x1 y1 x2 y2 LINE`, `BOX`, `BOXF`;
  - `x y r CIRCLE`, `x y n PAINT` (patterns 1–6);
  - `GMODE` (0 reset, 1 set, 2 xor) and `GPATTERN` (dashes, default solid);
  - `DRAW`/`VIEW` copy raw 8-dot columns at the cursor.

  `CIRCLE` and `PAINT` need 1440 bytes free after the BASIC program, in BASIC's memory above the USER area (they throw -1096 otherwise), and use TIB. Draw the edges before `PAINT`, or the fill leaks.
- **Sound and time.** `BEEP`; `n tone length SOUND` (BASIC's BEEP); `u WAITSEC`.
- **Files** (the RAM disk; Forth 2012 names):
  - `S" LOG.DAT" R/O OPEN-FILE ( fid ior )`, `CREATE-FILE` (its size comes from the value `FILE-SIZE-NEW`), `READ-LINE`, `WRITE-LINE`, `CLOSE-FILE`, `DELETE-FILE`.
  - An ior of 0 means success. At most two files are open, and they need memory above the USER area.
- **Serial port and printer:** `SIO-…`, `PRT-…`. rt850 can't emulate them, so only their error paths can be tested.
- **Memory.**
  - Program and stacks share the USER area: the data stack (256 bytes) and, when needed, the return stack (128) and the float stack of `--float bcd` (16 numbers × 8) sit at its end.
  - `PAD` (7B00h) and `TIB` (7C00h) are used by the serial port, `CIRCLE` and `PAINT`.
- **z80 target:** words marked (G) don't exist with `--target z80`. `../pkforth/pkforth --run prog.fs` runs the entry word in the compiler's own evaluator on the PC and prints its output, for quick logic checks; a machine word stops it with `… is a machine word: it runs only in compiled code`. (`pkforth` exists once any tool has built it, or after `python3 ../pkforth/build.py`.)

## 6. Test directives (comment lines in the .fs)

| Line | Meaning |
|---|---|
| `\ expect text ROW "TEXT"` | screen row 0–5 reads TEXT (trailing spaces ignored) |
| `\ expect text ROW COL "TEXT"` | the same from column COL (text beside graphics) |
| `\ expect mem ADDR BYTES` | memory (hex) after the run |
| `\ expect pixel X Y V` | LCD dot is 0/1 |
| `\ expect beeps` / `\ expect out PORT` | the buzzer sounded / the port was written |
| `\ expect halt` | ends in HALT (`POWER-OFF`) instead of returning |
| `\ expect size-max N` | the program is at most N bytes |
| `\ error MESSAGE` | must **not** compile, and the error contains MESSAGE |
| `\ setup keys 2C 28` | keys typed when the program waits (+80h = SHIFT, 100 = BREAK) |
| `\ setup CMD` | any rt850 command before the run: `keybusy 100000`, `timer 1`, `w ADDR BYTES` |
| `\ pkforth --size` | extra compiler options |

- **Syntax:** in a `.fs` file the directives are `\ expect …`, `\ setup …`, `\ pkforth …`, without `@`. The assembly form (`; @expect`, `; @keys`) does not apply here: keys are `\ setup keys …`.
- **How screen text is read.** The LCD is read back cell by cell (6 dots wide, 8 high) and matched against the ROM font. Only the first 5 dot columns of a cell are compared; the 6th, the gap between characters, is ignored, so a dot there doesn't show in the text. A cell that matches no character reads `?`, and one that matches a graphic symbol of the font reads `¤`; a frame round the screen gives `?` on the left edge, `¤` along the top and bottom, and a space on the right edge. So, for text next to graphics, check from the column where the text starts (`text R C "…"`) and check the graphics with `pixel`. Run once with `-v` to see what the reader gives.
- **Key codes are not ASCII.** Generate them with `python3 research/tools/keys.py "TEXT"` (A = `09`, 1 = `2C`, 2 = `2D`), and add `28` for RETURN. A wrong code types a different key, and the failure looks like a logic bug.
- **Only the final screen is checked.** End the test on a screen that shows the results; use `expect mem` for values computed earlier.
- **Budget:** the run stops after 268 million T-states, 33.5 s on the machine. A long computation needs a smaller test case.
- **Larger programs:** `--user 75FF` gives a USER area up to 75FFh, but then almost no memory is left for files or `CIRCLE`/`PAINT`.

## 7. Models to copy

- **`examples/forth/`** has 14 tested applications; README.md says what each shows:
  - doubles and calendar maths (`dates.fs`);
  - BASIC's decimal numbers (`loan.fs`);
  - floats (`stats.fs`, `resistor.fs`);
  - BASIC trig and graphics (`sun.fs`);
  - `CIRCLE`/`PAINT`/arrays (`pie.fs`);
  - fixed point and speed (`mandel.fs`);
  - `DRAW` and bit tricks (`life.fs`);
  - `SOUND` (`morse.fs`);
  - files and `CATCH` (`fuel.fs`);
  - HEX and memory (`monitor.fs`);
  - a byte table and nested loops, line for line the same as `examples/basic/sieve.bas`, to compare speeds (`sieve.fs`), and the same with floats (`sieve-f.fs`) and with BASIC's numbers, variables and array (`sieve-b.fs`).

  Each passes `python3 forth/examples.py NAME`.
- **`forth/tests/*.fs`** cover every machine word, in small cases.

## 8. What rt850 cannot prove

- **Not emulated:** the serial port (`SIO-…`) and the printer (`PRT-…`), the cassette, LCD contrast and power-on wake-up. Words using them can only be tested on their error paths.
- **Not seen:** what g800 or real hardware shows. Report these as untested.
- **What "tested" means:** state it only for what `g850test.py` actually passed, with the T-states if speed matters.

## 9. Before you report

- [ ] `python3 tools/g850test.py prog.fs` prints `ok`, and the expect lines check the program's purpose (the computed result, the drawn dots), not just that it ran.
- [ ] For maths, check the expected values independently (Python), and say so.
- [ ] `python3 tools/g850build.py prog.fs` gave the size and `USER` command.
- [ ] Untested parts (g800's window, hardware, serial, printer) are named as such (section 8).
- [ ] If you changed pkforth itself: `python3 ../pkforth/check.py` and `python3 check.py` (the kit's) pass.
- [ ] If you added a program to `examples/forth/`: `python3 forth/examples.py` passes, and its README table lists it.
