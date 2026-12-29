# pkforth (Pocket Forth): a Forth compiler for the PC-G850VS and the Z80

`pkforth` (Pocket Forth) is an optimising ahead-of-time (AOT) compiler. Its goal is to generate code as close as possible to what a programmer would write by hand in Z80 assembly, from a Forth program: no interpreter, no Forth system in memory, values kept in registers. On the PC-G850VS, its programs run 5 to 7 times faster than the same source on Forth850 ([8.a-2](../docs/pkforth/08a-2-g850-performance.md)).

It runs on a Mac, Linux or Windows PC. It compiles a Forth program, using the words and behaviour of [Forth850](https://github.com/Robert-van-Engelen/Forth850), into a single readable Z80 assembly file, which it assembles itself (`-o prog.bin`; z88dk assembles the file too). The result runs as native code with no Forth system in memory: on the PC-G850V(S) (`--target g850`, the default) or on a plain Z80 (`--target z80`).

```forth
\ hello.fs
: MAIN ." HELLO, WORLD" CR 6 7 * . ;
```

The easiest way to use it is the `pocket` command, which needs only Node.js and brings pkforth prebuilt, with nothing to compile:

```sh
npx @pocketkit/cli new hello && cd hello    # then put the program in src/main.fs
npx @pocketkit/cli build                    # -> build/main.bin / .hex / .txt
```

See pkforth's [quick start](../docs/pkforth/01-quick-start.md). The rest of this README is for working on pkforth in this repository, or calling it from another toolchain ([appendix A](../docs/pkforth/A-pkforth-on-its-own.md)). Here, the kit's tool does the same:

```sh
python3 Sharp-PC-G850VS/tools/g850build.py hello.fs   # -> Sharp-PC-G850VS/build/hello.bin / .hex / .txt
```

`g850build.py` builds pkforth if needed, compiles the file with it and assembles the result. To see the assembly, or to compile for another target, call pkforth itself: `pkforth/pkforth hello.fs -o hello.asm`.

Load the program at 0100h and start it with `G100` in the monitor, or with `CALL &H100` from BASIC. `g850build.py` is part of the PC-G850VS kit in [`Sharp-PC-G850VS/`](../Sharp-PC-G850VS/README.md); pkforth itself needs nothing from it. With `--target z80`, `z88dk-z80asm -b hello.asm` makes the binary, and pkforth's emulator runs it: `pkforth/tools/z80sim hello.bin`.

## Main points

- **Native code.**
  - Subroutine-threaded code, with small words inlined.
  - The top of the data stack is kept in HL, the rest of the stack is on SP, and cells are 16 bits.
  - A virtual-stack code generator keeps intermediate values in registers or as constants.
  - The goal is the code you would write by hand: a recursive word like `FIB` is a plain `call` and `ret`, and `DUP 2 < IF EXIT THEN` is a compare of HL and one `ret m`.
  - The generated code is meant to read like hand-written assembler. Each line of Forth source appears as a comment above its code. With `--comments code`, the exact Forth words also appear above each piece of code they generate.
- **Only what is used.**
  - The compiler starts from the entry word and emits only the words, data and runtime routines that can be reached from it.
  - `: MAIN ." HELLO" ;` assembles to 214 bytes for the PC-G850VS (Forth850's terminal output included) and 56 bytes with `--target z80`, start-up code included.
- **Forth850 behaviour.**
  - Same number syntax, 16-bit arithmetic, `/` rounding toward zero, and the same error codes for CATCH/THROW.
  - EMIT behaves like Forth850's terminal: the cursor, wrapping, scrolling and control codes are the same.
  - BREAK raises THROW -28.
  - Floating point is IEEE 754 single precision, complete, on every processor, on the data stack as in Forth850 (`--float f32`) or on a float stack (`--float f32-stack`); or double precision, complete too, with `--float f64` and `f64-stack`; on the PC-G850VS, `--float bcd` makes BASIC's numbers the floats.
- **Code outside definitions runs at compile time.**
  - It runs in a Forth evaluator built into the compiler.
  - `CONSTANT`s, tables built with `CREATE ,` and `ALLOT`, `DOES>` and your own `IMMEDIATE` words all work.
  - The program itself starts at an entry word: `MAIN` by default.
- **Portable.**
  - Plain C99 with only the standard library, no dependencies.
  - The code is split into a front end, a target-independent analyser and optimiser, and a Z80 back end, so other processors can be added later.
  - Each machine is one entry in a platform table plus a folder of runtime modules, and has its own page in the guide ([chapter 8](../docs/pkforth/08-platforms.md)).

The full guide is in the repository's [`docs/pkforth/`](../docs/pkforth/00-introduction.md) (published at <https://monflabs.github.io/pocketkit/>), one file per chapter; start with [the introduction and contents](../docs/pkforth/00-introduction.md). It has three parts: using pkforth (the command line, the runtime model, the word list, the differences from Forth850, testing your programs), the platforms (one page per machine, with the PC-G850VS's own words and its benchmarks), and the inside of the compiler (every optimisation, the source, and its tests); [appendix A](../docs/pkforth/A-pkforth-on-its-own.md) is for building and calling pkforth without `pocket`.

For whole programs, see the [example applications](../Sharp-PC-G850VS/examples/forth/README.md) for the PC-G850VS: statistics, a loan table, a fuel logbook kept in a file, sunrise and sunset with a graph, a Mandelbrot explorer, the Game of Life and more, each tested on the emulator. `python3 tools/play.py`, run from the `Sharp-PC-G850VS/` folder, compiles one and opens it in the g800 emulator ([how](../docs/g850/tools.md#running-any-example-in-g800-playpy)).

## Building

```sh
make -C pkforth             # builds pkforth/pkforth (macOS, Linux)
python3 pkforth/build.py    # the same on any system, without make, and also tools/z80sim (Windows: py pkforth\build.py)
```

Any C99 compiler works. `build.py` uses `$CC`, else `cc`, `gcc`, `clang` or `cl`; on Windows it also finds Visual Studio's compiler by itself. pkforth has been built and tested with clang on macOS, gcc on Linux and MSVC on Windows.
- The Makefile first builds `tools/embed`, which turns the runtime modules and preludes (`rt/*/*.asm`, `rt/*/targets/*/*.asm`, `lib/*.fs`, `lib/float/*.fs`, `lib/targets/*/*.fs`) into `src/embedded.c`, grouped by folder. That way `pkforth` is a single file with nothing to install.
- Without make, run these three commands in `pkforth/`:
  ```sh
  cc -std=c99 -O2 -o tools/embed tools/embed.c
  tools/embed src/embedded.c rt/*/*.asm rt/*/targets/*/*.asm lib/*.fs lib/float/*.fs lib/targets/*/*.fs
  cc -std=c99 -O2 -Isrc -o pkforth src/*.c src/*/*.c
  ```

pkforth assembles its output itself (`-o prog.bin`, [chapter 13](../docs/pkforth/13-the-assembler.md)), and the output includes no file, so other assemblers take it too: z88dk's `z88dk-z80asm` for the Z80.

**Calling `pkforth` from any folder.** `pkforth` is a single file that holds its runtime and prelude, so it runs from anywhere. To type `pkforth` instead of its path, put its folder on the PATH, or link it into a folder that is already there:
```sh
export PATH="$PWD/pkforth:$PATH"          # in ~/.zshrc or ~/.bashrc, with the full path of pkforth/
ln -s "$PWD/pkforth/pkforth" ~/bin/pkforth   # or a link, if ~/bin is on the PATH
```
On Windows, add the `pkforth` folder to the user's Path (Settings → System → About → Advanced system settings → Environment Variables). The PC-G850VS kit's scripts do not need this: they find pkforth in the repository.

## Status

| Part | State |
|---|---|
| Core language: stack, arithmetic, double cells, logic, memory, control structures, defining words, strings, CATCH/THROW, DEFER, CREATE/DOES>, compile-time evaluator | Done, tested on z80sim, and on the PC-G850VS emulator by `Sharp-PC-G850VS/forth/` |
| Optimiser: inlining, constant folding, compile-time execution of pure words, virtual stack, registers kept across branches and loops, compare-and-branch, byte tests after `C@`, loop index or count in BC, `>R` in BC, word classes, tail calls, asm peephole | Done, checked with a differential fuzzer |
| PC-G850VS machine words: Forth850's keyboard and screen words (`KEY` `GETKEY` `INKEY` `BEEP` `DRAW` `REVERSE` `EDIT` `ACCEPT`…), and new ones for the graphics (`PSET` `LINE` `CIRCLE` `PAINT`…), sound, time, files (`OPEN-FILE` `READ-LINE`…), the serial port and the printer | Done, tested on the PC-G850VS emulator; Forth850's words are compared with Forth850. The serial port and the printer are tested only without a device (the emulator has none) |
| `TMP` `UMD*` `MD*` | Not yet. Their names are reserved and rejected in compiled code |
| String and extra words: `COMPARE` `SEARCH` `/STRING` `-TRAILING` `>NUMBER` `ROLL` `2ROT` `M*/` `DMAX` … | Done, checked with the Forth 2012 test suite |
| BASIC's numbers on the PC-G850VS and the PC-1500: with `--float bcd`, the floats are BASIC's 10-digit decimal numbers, computed through the ROM, on a float stack, with BASIC's functions (`F+` `FSQRT` `STR$`…), BASIC's variables and arrays (`B@ AB`, `DIM`), and its string functions (`MID$` `S+`…) | Done, compared with BASIC itself by a fuzzer, on the PC-G850VS emulator and under the PC-1500's three ROMs. The string functions other than `STR$` and `VAL` are the PC-G850VS's only |
| Floating point: Forth850's words and the standard's float-stack words (`FDUP` `FCONSTANT` `F@`…), in five formats (`--float f32`, `f32-stack`, `f64`, `f64-stack`, `bcd`); IEEE 754 single and double precision complete (infinities, NaN, -0, subnormal numbers, rounding to the nearest), with exact decimal conversions; single precision computed at compile time by `src/fmath.c`, double precision in Forth (`lib/float/f64.fs`) on each processor's routines for its 16-bit pieces (`rt/CPU/f64limb.asm`); with `f32-stack`, the arithmetic in place on the float stack (`rt/CPU/fstack.asm`) | Done on every processor: `src/fmath.c` checked against the host's IEEE arithmetic, `>FLOAT` and `REPRESENT` against Python's exact conversions, each runtime (Z80, eZ80, 68000, LH5801, 6502, 6809, 8086, HD61700) against IEEE 754 operation by operation, on the data stack and on the float stack (`tests/fops.py`) and against `src/fmath.c` by a fuzzer; double precision against Python's binary64 word by word on each processor (`tests/f64ops.py`) |
| Comparison with Forth850 itself, running on the PC-G850VS emulator | Done, in [`Sharp-PC-G850VS/forth/`](../Sharp-PC-G850VS/forth/README.md) |
| eZ80 in ADL mode, 24-bit cells: a plain machine (`--target ez80`) and the TI-84 Plus CE (`--target ti84ce`, packed as a `.8xp` by pkforth) | Done, tested on pkforth's eZ80 emulator (`tools/ez80sim`) with the test files, the fuzzer and the Forth 2012 suite. The TI-84 Plus CE runs with stand-ins for TI-OS there: untested on a calculator |
| 68000, 32-bit cells: a plain machine (`--target m68k`) and the TI-92 Plus (`--target ti92p`, relocated by AMS, packed as a `.9xz` by pkforth), in Motorola's syntax | Done, tested on pkforth's 68000 emulator (`tools/m68ksim`, around Musashi) with the test files, the fuzzer and the Forth 2012 suite. The TI-92 Plus runs with a loader and stand-ins for AMS there: untested on a calculator |
| Sharp's LH5801, 16-bit cells stored high byte first: a plain machine (`--target lh5801`) and the PC-1500 / PC-1500A (`--target pc1500`, called from BASIC), in TASM's syntax with Jeff Birt's LH5801 table | Done, tested on pkforth's LH5801 emulator (`tools/lh5801sim`, around MAME's LH5801 core) with the test files, the fuzzer and the Forth 2012 suite. The PC-1500 runs with stand-ins for its ROM there, and under the ROM itself (A01, A03, A04) where there is an image: untested on a PC-1500 |
| MOS Technology's 6502 (NMOS), 16-bit cells stored low byte first: a plain machine (`--target 6502`) and the Commodore 64 (`--target c64`, a `.prg` run from BASIC, RUN/STOP tested), in TASM's syntax with its 6502 table; the stack's items in six zero-page registers, three loop indexes in the zero page | Done, tested on pkforth's 6502 emulator (`tools/m6502sim`, which passes Klaus Dormann's functional test) with the test files, the fuzzer, the float checks and the Forth 2012 suite. The C64 runs with stand-ins for the KERNAL there: untested on a C64 |
| Motorola's 6809, 16-bit cells stored high byte first: a plain machine (`--target 6809`), in Motorola's syntax; the TOS in D, operands in memory, a loop index or address in Y, each word compiled in several ways and the cheapest kept | Done, tested on pkforth's 6809 emulator (`tools/m6809sim`, compared with MAME's 6809 on random instructions) with the test files, the fuzzer, the float checks and the Forth 2012 suite |
| Intel's 8086 and 80186, 16-bit cells stored low byte first: a plain machine (`--target 8086`, with `--cpu 80186` for the later instructions), DOS (`--target dos`, a `.com`), and Casio's FX-890P, Z-1 and Z-1GR (`--target fx890p`, `z1gr`: a file for `BLOAD`, with the screen, keyboard and graphics words through the ROM, BRK tested), in NASM's syntax; one segment, or the code and the data in two (`--model small`); long addresses to the whole megabyte (`@L` `!L` `MOVEL`…) | Done, tested on pkforth's 8086 emulator (`tools/i86sim`, checked against tests recorded on real chips) with the test files, the fuzzer, the float checks and the Forth 2012 suite, at both levels and in both memory models. DOS runs with stand-ins there: untested under DOS. The Casios' programs run under the machines' own ROMs in an emulator (`tools/z1sim`; the ROM images are not in the repository): untested on a machine |
| Hitachi's HD61700, 16-bit cells stored low byte first: a plain machine (`--target hd61700`), and Casio's FX-870P and VX-4 (`--target fx870p`, `vx4`: a BASIC program that installs the code, `-o prog.bas`, or a file for a loader, `-o prog.pbf`; the screen, keyboard and graphics words, BRK tested), in the syntax of HD61; `>R` cells and loops in registers that calls keep | Done, tested on pkforth's HD61700 emulator (`tools/hd61700sim`, written from the published descriptions of the processor) with the test files, the fuzzer, the float checks and the Forth 2012 suite. The Casios' programs run under the machines' own ROM in an emulator (`tools/vxsim`; the ROM images are not in the repository): untested on a machine |

## Layout

The compiler guide is in [`../docs/pkforth/`](../docs/pkforth/00-introduction.md), with `platforms/` holding one page per target; `release.py` puts it in pkforth's release packages.

```
pkforth/
  README.md           this file
  CHANGES.md          what changed in each version
  RELEASING.md        how to make a release (release.py builds the packages)
  build.py, check.py  build pkforth, z80sim, ez80sim, m68ksim, lh5801sim, m6502sim, m6809sim, i86sim and z1sim with any C compiler; run the tests (any system)
  Makefile
  src/
    main.c            command line
    version.h         the version (--version)
    cpu.c/.h          the processors: cell width, byte order, alignment, back end
    cell.h            the target's cell types (as wide as the processor's, from stdint.h), the same on every host
    util.c/.h         buffers, vectors, diagnostics
    ir/               IR definition, the primitive table (prims.h)
    front/            lexer, compiler (dictionary, control flow, defining words), compile-time evaluator
    analyze/          call graph, reachability, recursion; target-independent optimiser
    gen/              what every back end shares: output, labels, comments, data, runtime linking,
                      loop analyses, the virtual stack and the optimising generator's engine (vgen.c)
    z80/              Z80 back end: word assembly (z80_gen.c), primitives (z80_prim.c, z80_arith.c,
                      z80_mem.c), its operations for the engine (z80_vstack.c), IR ops (z80_ir.c),
                      asm peephole (z80_peep.c)
    ez80/             eZ80 back end, ADL mode, on the engine: word assembly and loops (ez80_gen.c),
                      primitives (ez80_prim.c generic, ez80_opt.c specialised), peephole (ez80_peep.c)
    m68k/             68000 back end, on the engine: word assembly and loops (m68k_gen.c), primitives
                      (m68k_prim.c generic, m68k_opt.c specialised)
    lh5801/           LH5801 back end, on the engine: word assembly and loops (lh5801_gen.c),
                      primitives (lh5801_prim.c generic, lh5801_opt.c specialised), peephole
                      (lh5801_peep.c)
    m6502/            6502 back end, on the engine: word assembly, loops and peephole (m6502_gen.c),
                      primitives (m6502_prim.c generic, m6502_opt.c specialised)
    m6809/            6809 back end, on the engine: word assembly, loops and the choice of the best code
                      (m6809_gen.c), primitives (m6809_prim.c generic, m6809_opt.c specialised), peephole
                      and cost (m6809_peep.c)
    i86/              8086 and 80186 back end, on the engine: word assembly and loops (i86_gen.c), primitives
                      (i86_prim.c generic, i86_opt.c specialised), peephole (i86_peep.c)
    hd61700/          HD61700 back end, on the engine: word assembly and loops (hd61700_gen.c), primitives
                      (hd61700_prim.c), peephole (hd61700_peep.c)
    asm/              the assembler of all the processors, each in its own syntax (asm.c the engine;
                      z80asm.c, m68kasm.c, lh5801asm.c, m6502asm.c, m6809asm.c, i86asm.c,
                      hd61700asm.c), and the .8xp, .9xz, .bas and .pbf packers (pack.c)
    target.h          the interface between the analyser and a back end
    platform.c/.h     the machines (--target): processor, start and exit code, BREAK test, buffers, runtime folder
    fmath.c/.h        floats at compile time: IEEE 754 single precision with integers only
  rt/z80/*.asm        generic Z80 runtime modules; only the routines a program uses are included
  rt/z80/fmath_*.asm  the floating-point runtime, IEEE 754 single precision (rt/ez80/fmath_*.asm: the
                      same in ADL mode; rt/m68k/f*.asm, rt/lh5801/f*.asm, rt/6502/f*.asm, rt/6809/f*.asm,
                      rt/8086/f*.asm and rt/hd61700/f*.asm: the other processors')
  rt/z80/targets/     each machine's own modules: g850/ (EMIT through the ROM, the BREAK handler),
                      z80/ (EMIT to I/O port 1)
  rt/ez80/            the eZ80's runtime modules; targets/ez80/ (EMIT to port 1), targets/ti84ce/ (TI-OS)
  rt/m68k/            the 68000's runtime modules; targets/m68k/ (EMIT to FFFF01h), targets/ti92p/ (AMS)
  rt/lh5801/          the LH5801's runtime modules; targets/lh5801/ (EMIT to F001h in ME1),
                      targets/pc1500/ (the display and BASIC's numbers through the ROM)
  rt/6502/            the 6502's runtime modules; targets/6502/ (EMIT to FFF0h, the data stack in
                      pages 2 and 3), targets/c64/ (the KERNAL, RUN/STOP, BASIC's zero page saved)
  rt/6809/            the 6809's runtime modules; targets/6809/ (EMIT to FF00h)
  rt/8086/            the 8086 family's runtime modules; targets/8086/ (EMIT to port 1), targets/dos/ (DOS and
                      the BIOS), targets/fx890p/ (the ROM of Casio's FX-890P, Z-1 and Z-1GR)
  rt/hd61700/         the HD61700's runtime modules; targets/hd61700/ (EMIT to FFF0h), targets/fx870p/ (the
                      ROM of Casio's FX-870P and VX-4)
  lib/prelude.fs      Forth850 words that are written in Forth (. U. .R <# # #S #> SPACES ...)
  lib/targets/g850/    the PC-G850VS's own Forth: prelude.fs, its machine words written in Forth
                      (KEY LINE OPEN-FILE MID$ ...), and bcd.fs, its part of --float bcd
  lib/targets/dos/, fx890p/, fx870p/  the same for DOS (KEY ACCEPT) and the Casios (KEY ACCEPT LINE CIRCLE MS ...)
  lib/targets/pc1500/ bcd.fs and bcdfn.fs, the PC-1500's part of --float bcd
  lib/float/          the float words of the other --float formats: f64.fs, f64-ops.fs and f64-words.fs
                      (double precision), bcd.fs (BASIC's numbers),
                      float-stack.fs (f32-stack, f64-stack) and its arithmetic float-stack-f32.fs,
                      float-stack-f64.fs
  tools/embed.c       build-time tool that embeds rt/ and lib/ in the binary
  tools/z80sim.c      the Z80 emulator the tests run on (plain Z80, console on port 1, T-states)
  tools/ez80sim.c     the eZ80 emulator (ADL mode, console on port 1; --ti84ce: TI-OS stand-ins)
  tools/m68ksim.c     the 68000 emulator (console at FFFF01h; --ti92p: AMS's loader and stand-ins),
                      around Musashi (tools/ext/musashi/, MIT licence, unchanged; m68ksim_conf.h)
  tools/lh5801sim.cpp the LH5801 emulator (console at F001h in ME1; --pc1500: CALL and ROM stand-ins,
                      or the ROM itself with --rom),
                      around MAME's LH5801 core (tools/ext/mame-lh5801/, BSD-3-Clause, unchanged)
  tools/m6502sim.c    the NMOS 6502 emulator (console at FFF0h; --c64: a .prg run from BASIC, KERNAL
                      stand-ins)
  tools/m6809sim.c    the 6809 emulator (console at FF00h); the processor is tools/m6809core.h
  tools/i86sim.c      the 8086 emulator (console on port 1; --cpu 80186; --dos: DOS and BIOS stand-ins)
  tools/z1sim.c       Casio's FX-890P, Z-1 and Z-1GR, which run their own ROM image; the processor of both
                      is tools/i86core.h
  tools/hd61700sim.c  the HD61700 emulator (console at FFF0h)
  tools/vxsim.c       Casio's FX-870P and VX-4, which run their own ROM image; the processor of both
                      is tools/hd61700core.h
  tools/vxload.bas    the loader of .pbf files on these two, made by mkvxload.py from vxload.asm
  tests/              *.fs tests, run_tests.py, fuzz.py, ffuzz.py, fops.py and f64ops.py (floats), suite.py (Forth 2012 test suite),
                      bench.py and bench/ (benchmarks), portable.py (the same output with char
                      signed and unsigned), doc_examples.py (the examples in ../docs/pkforth/),
                      asm_check.py (the assembler, against z88dk for the Z80 and the eZ80, and Ghidra's
                      6502 and 6809 opcodes, clang for the 8086, and HD61's table for the HD61700),
                      z1.py and z1/, vx.py and vx/ (the Casios' words, on their display), dos/ (DOS's words),
                      i86check/ (the 8086 emulator against tests recorded on real chips, downloaded),
                      m6809check/ (the 6809 emulator against MAME's core, downloaded at a fixed commit),
                      ez80check/ (ez80sim against CEmu's eZ80 core, downloaded at a fixed commit),
                      machine.py (how the scripts run a program)
```

## Tests

```sh
python3 pkforth/tests/run_tests.py        # compile every tests/*.fs, run it on z80sim, check the output
python3 pkforth/tests/linking.py          # only the runtime routines a program uses are linked
python3 pkforth/tests/fuzz.py 300 1       # 300 random programs: compiler evaluator vs. Z80 code on z80sim
python3 pkforth/tests/ffuzz.py 100 1      # 100 programs of float operations: the same comparison
python3 pkforth/tests/fops.py --target m68k  # a float runtime, operation by operation, against IEEE 754
python3 pkforth/tests/suite.py            # Forth 2012 test suite (core, core ext, double, exception, string)
python3 pkforth/tests/bench.py            # benchmarks (n-queens, sieve, fib, bubble sort), in T-states
python3 pkforth/tests/bench.py --target m68k   # the same on another processor, in its own cycles
python3 pkforth/tests/portable.py         # the compiler's output does not depend on the signedness of char
python3 pkforth/tests/doc_examples.py     # every example in docs/pkforth/ prints what the documentation says
python3 pkforth/tests/fmath/fmath_check.py  # src/fmath.c against the host's IEEE arithmetic and strtof
python3 pkforth/tests/fconv.py            # REPRESENT, >FLOAT and the float comparisons against Python's
python3 pkforth/tests/f64ops.py 100 1      # --float f64 word by word against Python's binary64 (--target T, --cpu eval32)
python3 pkforth/tests/fconv.py --target lh5801  # the same on a machine
python3 pkforth/tests/run_tests.py --target c64  # the test files on another machine (z80 ez80 ti84ce m68k ti92p lh5801 pc1500 6502 c64 6809
                                                  #   8086 8086-small 80186 80186-small dos fx890p z1gr hd61700 fx870p vx4)
```

Or all of them: `python3 pkforth/check.py` (`--quick` for the test files, the documentation's examples and the float checks only), or `make -C pkforth check` (`make -C pkforth test` for `--quick`). They need Python 3 and z88dk; the Makefile builds `tools/z80sim`. The Forth 2012 suite files are in the repository ([`tests/ext/forth2012-test-suite/`](tests/ext/forth2012-test-suite/README.md)), so nothing is downloaded.
On the files it runs, all 1137 tests converted to Z80 code pass, plus 167 run at compile time ([12](../docs/pkforth/12-testing-the-compiler.md)).

The same scripts run with `--target g850` on the PC-G850VS emulator, and against the real Forth850, from [`Sharp-PC-G850VS/forth/`](../Sharp-PC-G850VS/forth/README.md).

## Licence and attribution

pkforth is under the MIT licence ([LICENSE.txt](LICENSE.txt)), except the parts below, which keep Forth850's BSD licence. `LICENSE.txt` holds both, and goes into every release package.

`F.` `FMAX` `FMIN` in `lib/prelude.fs` follow Forth850's definitions.

Some files are ported from Forth850 v1.4 by Robert van Engelen:
- `rt/z80/targets/g850/emit.asm`: EMIT and its cursor, wrap and scroll logic.
- `rt/z80/umdiv.asm`: UM/MOD.
- `rt/z80/umstar.asm`: UM*.
- `lib/prelude.fs`: the Forth definitions of the pictured-number words and `.`, `U.`, `.R`, `D.R`.

Each of these files names the author and the licence in its header. The compiler also copies Forth850's documented behaviour throughout. The licence is:

```
BSD 3-Clause License

Copyright (c) 2022, Robert van Engelen
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

3. Neither the name of the copyright holder nor the names of its
   contributors may be used to endorse or promote products derived from
   this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```
