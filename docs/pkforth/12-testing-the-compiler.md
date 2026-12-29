# 12. Testing the compiler

This chapter is about testing pkforth itself, for those who work on the compiler. To test a program of your own, see [chapter 7](07-testing-programs.md).

pkforth tests itself on its own emulators of a plain Z80, eZ80, 68000, LH5801, 6502, 6809, 8086 and HD61700, and in its compile-time evaluator with 24- and 32-bit cells. Its tests need only a C compiler and Python 3, and nothing from the PC-G850VS kit; with z88dk installed, `tests/asm_check.py` also compares pkforth's Z80 and eZ80 bytes with z88dk's. All the commands below run from the repository's root, the same on macOS, Linux and Windows.

## 12.1 The machines

Each processor has a plain machine, which `build.py` builds when a test script needs it (and the `Makefile` with `make test`). Each has a console and the options of every simulator ([8.4](08-platforms.md#84-simulators)), and counts time in its processor's units:

| Emulator | Processor | Targets it runs | Its core | Details |
|---|---|---|---|---|
| `tools/z80sim` | Z80 | `z80` | pkforth's own (`tools/z80sim.c`); T-states for every documented instruction, and the undocumented ones on IXH/IXL/IYH/IYL | [8.b](08b-z80.md#8b7-testing) |
| `tools/ez80sim` | eZ80, ADL mode | `ez80`, and `ti84ce` with stand-ins for TI-OS | pkforth's own (`tools/ez80sim.c`), checked against CEmu ([12.8](#128-documentation-portability-and-the-tools)) | [8.c](08c-ez80.md#8c7-testing), [8.d](08d-ti84ce.md#8d7-testing) |
| `tools/m68ksim` | 68000 | `m68k`, and `ti92p`, loaded and relocated as AMS does | Musashi (`tools/ext/musashi/`) | [8.e](08e-m68k.md#8e7-testing), [8.f](08f-ti92p.md#8f7-testing) |
| `tools/lh5801sim` | LH5801 | `lh5801`, and `pc1500`, called as BASIC's `CALL` does | MAME's LH5801 core (`tools/ext/mame-lh5801/`) | [8.g](08g-lh5801.md#8g7-testing), [8.h](08h-pc1500.md#8h7-testing) |
| `tools/m6502sim` | 6502 (NMOS) | `6502`, and `c64`, a `.prg` run as BASIC's `RUN` does, with stand-ins for the KERNAL | pkforth's own (`tools/m6502sim.c`), which passes Klaus Dormann's 6502 functional test | [8.i](08i-6502.md#8i7-testing), [8.j](08j-c64.md#8j7-testing) |
| `tools/m6809sim` | 6809 | `6809` | pkforth's own (`tools/m6809core.h`), which runs random instructions as MAME's 6809 does | [8.p](08p-6809.md#8p7-testing) |
| `tools/i86sim` | 8086, 80186 | `8086` at both levels and in both memory models (`8086`, `8086-small`, `80186`, `80186-small`), and `dos`, with stand-ins for DOS and the BIOS | pkforth's own (`tools/i86core.h`), checked against tests recorded on real chips ([12.8](#128-documentation-portability-and-the-tools)) | [8.k](08k-8086.md#8k7-testing), [8.l](08l-dos.md#8l7-testing) |
| `tools/z1sim` | 80C188EB | `fx890p`, `z1gr`, under the machine's ROM: skipped without its image | the same | [8.m](08m-fx890p.md#8m8-testing) |
| `tools/hd61700sim` | HD61700 | `hd61700` | pkforth's own (`tools/hd61700core.h`), from the published descriptions of the processor; it runs Casio's ROM | [8.n](08n-hd61700.md#8n7-testing) |
| `tools/vxsim` | HD61700 | `fx870p`, `vx4`, under the machines' ROM: skipped without its images | the same | [8.o](08o-fx870p.md#8o8-testing) |

- The programs are loaded at the platform's address and called; the machine stops when they return. `--dump ADDR LEN` prints memory after the run, in hex (`pkforth/tools/z80sim --dump FB00h 16 prog.bin`: `PAD` with `--target z80`). Write hexadecimal addresses with `h` or `0x`: a bare `FB00` is not read as hexadecimal.
- The scripts reach them through `tests/machine.py`, which assembles and runs a program and returns the output lines, the memory dumps, the time and the size. Another emulator can be plugged in the same way: [`Sharp-PC-G850VS/forth/`](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/forth/README.md) does this for rt850, the PC-G850VS emulator, and runs all of these scripts with `--target g850` ([8.a](08a-g850.md#8a10-testing)). It also checks z80sim against that emulator, instruction by instruction and on whole programs.
- A test file larger than the machine's memory, which its emulator refuses as `too-large`, is skipped (the PC-1500 has little RAM).

## 12.2 The test files

**`tests/run_tests.py`** compiles each `tests/*.fs`, assembles it, runs it on a machine, and checks the expectations written in the source.

```sh
python3 pkforth/tests/run_tests.py                  # every test, on z80sim (--target z80)
python3 pkforth/tests/run_tests.py arith -v         # the tests whose name contains "arith"; -v shows the output
python3 pkforth/tests/run_tests.py --target m68k    # on another machine: ez80, ti84ce, m68k, ti92p, lh5801, pc1500, 6502, c64, 6809,
                                                    # 8086, 8086-small, 80186, 80186-small, dos, fx890p, z1gr, hd61700, fx870p, vx4, vx4-40k
```

It prints `ok` or `FAIL` and the reasons for each file, then `N/M passed on z80sim (--target z80)`. The expectations are the directives of [chapter 7](07-testing-programs.md#72-directives), the same that `pocket test` and the kit's runners read, including those for output that depends on the cell width, the byte order or the processor. The tests use only what every target has: they print with `EMIT`, `TYPE` and `.`, or store results in memory. The tests of one machine's words are in a folder of its name: `tests/dos/`, run with `--target dos`, and `tests/z1/`, which **`tests/z1.py`** runs on the display of the FX-890P and of the Z-1GR; it then loads and runs a program as a user does, with `CLEAR`, `BLOAD` and `CALL`. `tests/vx/` and **`tests/vx.py`** are the same for the FX-870P and the VX-4, with `LOAD`, `RUN`, `MODE110` and the loader `vxload.bas`. `tests/pc1500rom/` and **`tests/pc1500.py`** are for the PC-1500's three ROMs, with BASIC's numbers and variables ([8.h.7](08h-pc1500.md#8h7-testing)); `--target pc1500-a01`, `pc1500-a03` and `pc1500-a04` run any test file under one of them.

- **Float formats.** `--float f32-stack` runs the test files with the floats on a float stack ([5.12](05-words.md#512-floating-point)), and `--float f64` or `f64-stack` in double precision. A test's own `\ pkforth --float …` line wins over it (`float_size.fs` and `float_err.fs` test the data-stack format, `--float f32`), and a `\ floats f32 f32-stack` line runs a test only with those formats (`float.fs`'s digits are single precision's; `float64.fs` and `float64_err.fs` are for double precision). `float_words.fs` and `float_words2.fs` use the float words only, with numbers whose results are the same in each format: the kit runs them on rt850 with `--float bcd` too, and `check.py` on the PC-1500's ROM.
- **Other options.** `run_tests.py`, `fuzz.py`, `suite.py` and `bench.py` add the options in the `PKFORTH_OPTS` environment variable to every compilation, for example `PKFORTH_OPTS=--size python3 pkforth/tests/fuzz.py 250 1`.
- **Hash tests.** The values of `bc_loops.fs`, `compare_const.fs`, `flag_branch.fs` and `mul_const.fs` at each cell width were checked against a Python model of each test.

## 12.3 Other cell widths

pkforth's processors have cells of 16, 24 or 32 bits ([4.2](04-runtime-model.md#42-cells-and-addresses)). The evaluator can run at another width than the target's: `pkforth --run --cpu eval24` runs a program with 24-bit cells (low byte first, as an eZ80), `--cpu eval32` with 32-bit cells (high byte first, aligned on 2, as a 68000). So a new processor's cell width can be tested before its back end exists ([11.16](11-inside-the-compiler.md#1116-extending-pkforth)).

```sh
python3 pkforth/tests/run_tests.py --cpu eval32   # the test files in the evaluator, 32-bit cells
python3 pkforth/tests/suite.py --cpu eval24       # the Forth 2012 suite in the evaluator, 24-bit cells
```

- `run_tests.py --cpu NAME` checks only the `expect text` lines. Compile-error tests, the expectations on compiled code (`mem`, `size-max`…) and the tests marked `\ machine only: REASON` (an uncaught `THROW`, memory past the data space) are skipped.
- `suite.py --cpu NAME` compiles the suite for the machine as usual (which decides the tests that run at compile time), then runs both the compile-time and the run-time tests in the evaluator with that CPU's cells.

## 12.4 The fuzzer

**`tests/fuzz.py N SEED [--target T]`** is a differential fuzzer.
- It generates random words from literals, variables, stack shuffles, arithmetic, comparisons, `IF`/`ELSE`, loops, `>R`, calls, `EXECUTE`, `CATCH` and a recursive word, and loops over a table whose `I` is only an address in it (`TABLES`: cells and bytes, `DO` and `?DO`, constant and variable counts), which the back ends may run on the address.
- It runs each program twice: once with `pkforth --run`, in the evaluator, and once as compiled code on the target's machine (z80sim by default).
- The results are stored at `PAD`, and the two memory images must be identical. So it needs a fixed `PAD`, and does not run on `ti92p` or `pc1500`.
- With cells wider than 16 bits, it leaves out the loops that can wrap around (65,534 turns with 16-bit cells, 2^24 − 2 with 24, 2^32 − 2 with 32).
- This catches miscompilations in the virtual stack and the optimiser that hand-written tests miss. With no arguments, `fuzz.py` runs 50 programs from seed 1.

## 12.5 Floating point

- **`tests/ffuzz.py N SEED [--target T]`** does the same for floating point (by default 20 programs from seed 1, on z80sim).
  - Each program has about 20 random float operations: the four operations, rounding, conversions, comparisons, `>FLOAT` on good and bad strings, and `REPRESENT`.
  - Each operation is compiled twice. With literal operands (`1.5E 2E F+`), the optimiser computes it at compile time. With operands in variables, the program computes it. `CATCH` records the exception codes too.
  - The evaluator, the compile-time results and the compiled code must agree to the bit: the compiler computes with `src/fmath.c`, the machine with its float runtime, and both are IEEE 754, infinities, NaN, -0 and subnormal numbers included.
  - [`Sharp-PC-G850VS/forth/ffuzz.py`](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/forth/README.md) runs the same programs on rt850, an independent emulator.
- **`tests/fmath/fmath_check.py [N] [SEED]`** checks `src/fmath.c` against the host's own IEEE arithmetic: N random operands of every kind (300,000 by default) for every operation, in single precision and in double precision (`f64_add()`…, the 68000's `--float f64`), and as many literals against the host's `strtof()`. A host without single-precision arithmetic or subnormal numbers skips that part. Then it checks `f32_scale10()` (`F.SCALE`, the core of `REPRESENT`) on N / 10 operands against Python's exact fractions.
- **`tests/fops.py [N] [SEED] [--target T] [--stack]`** checks a machine's float runtime operation by operation (with `--stack`, through the float stack of `--float f32-stack`, `F.SCALE` left out): N operands of each of `F+` `F-` `F*` `F/` `FTRUNC` `FLOOR` `FROUND` `F>D` `D>F`, the comparisons, `FMAX` `FMIN` and `F.SCALE` (100 by default), many of them zeros, subnormal numbers, infinities, NaNs with any payload, and the edges of the ranges, in a table of cells. A program for each operation prints the results in hex, which must be the bits of IEEE 754 as Python computes them (in binary64, then rounded to binary32, which is exact for these operations), and for `F.SCALE` the integer of Python's exact fractions.
- **`tests/fconv.py [N] [SEED] [--target T]`** checks the prelude's `REPRESENT` and `>FLOAT` (N of each, 300 by default) against Python's exact decimal conversions, and the comparisons `F=` `F<` `F0=` `F0<` `FMAX` `FMIN` on infinities, NaNs, zeros and random floats against Python's, in the evaluator, or with `--target` on that target's machine (not the PC-1500: the program is too large).
- **`tests/f64ops.py [N] [SEED] [--target T | --cpu eval24|eval32] [--stack]`** checks double precision (`--float f64`, `lib/float/f64*.fs` or the 68000's routines; with `--stack`, `--float f64-stack`) word by word: N operands (50 by default) of each of `F+` `F-` `F*` `F/` `FTRUNC` `FLOOR` `FROUND` `F>D` `D>F` `F<` `F=`, many of them special, whose results must be the bits of Python's binary64; `REPRESENT` against Python's exact formatting; `>FLOAT` and the compiler's literals (`fmath_atod()`) against Python's exact fractions; and the long division `(B.DIV)` on limbs chosen to reach its rare corrections. It runs on a machine (z80sim by default) or in the evaluator with 24- or 32-bit cells. The test file `f64limb.fs` checks the primitives under it (`(N+)` `(N*-)` `(NSHR)`…, `rt/CPU/f64limb.asm`) alone, on numbers of 1 to 7 limbs and their edge cases (and `(N/S)` by divisors below 256, its byte-at-a-time path), against hashes computed by a Python model.

## 12.6 The Forth 2012 test suite

**`tests/suite.py`** runs the Forth 2012 test suite: Gerry Jackson's [forth2012-test-suite](https://github.com/gerryjackson/forth2012-test-suite), built on John Hayes' tests. The six files it runs are in the repository, in `tests/ext/forth2012-test-suite/` (with their notices and the upstream commit):

```sh
python3 pkforth/tests/suite.py                  # all files, on z80sim; add -v for every failure and skipped line
python3 pkforth/tests/suite.py core             # one file: core coreplus coreext double exception string
python3 pkforth/tests/suite.py --no-opt         # compiled without the IR optimiser
python3 pkforth/tests/suite.py --target lh5801  # on another machine
```

The suite runs its tests at the top level (`T{ 1 2 + -> 3 }T`), which in pkforth would only test the evaluator. So the script converts each file first:
- A test whose words can all run on the machine becomes a word of its own, `: TST_17 #17 TESTNO ! T{ … }T ;`. These words run in chunks that fit in memory, both on the machine and in the evaluator.
- A test that needs the interpreter stays at the top level and runs at compile time. This applies to tests that define words, call `IMMEDIATE` or defining words, use `HERE`, `,` or `BASE`, or read a `VALUE` or `DEFER` that the file changes with `TO` or `IS`.
- Lines pkforth cannot compile at all are commented out and listed with the compiler's message. Most of these use `EVALUATE`, `>IN`, `SOURCE`, `WORD`, `FIND`, `STATE`, `PARSE` or `:NONAME`.

The harness is `tests/suite/tester.fs`: Hayes' `tester.fr`, which records the failing test numbers instead of printing source lines. The results are the same with and without `--no-opt`, on every target (`z80`, `ez80`, `m68k`, `ti92p`, `lh5801`, `pc1500`, and the PC-G850VS on rt850) and with `--cpu eval24` and `eval32`:

| File | Tests | Run on the machine | At compile time | Failed |
|---|---|---|---|---|
| `core.fr` | 638 | 554 | 45 | 0 |
| `coreplustest.fth` | 101 | 67 | 26 | 0 |
| `coreexttest.fth` | 383 | 241 | 58 | 0 |
| `doubletest.fth` | 247 | 221 | 26 | 0 |
| `exceptiontest.fth` | 9 | 8 | 0 | 0 |
| `stringtest.fth` | 135 | 46 | 12 | 0 |

In all, 1137 tests run as machine code and 167 at compile time. The tests in neither column were skipped. In `stringtest.fth`, most of them use `$"`, which needs `PARSE`, or the Forth 2012 words `REPLACES`, `SUBSTITUTE` and `UNESCAPE`, which Forth850 does not have. `prelimtest.fth` cannot be converted: it is built on `>IN` and `SOURCE`. The other word sets (block, file, locals, memory, search order, facility, tools) are not in Forth850.

How the same files fare in the real Forth850 is in [`Sharp-PC-G850VS/forth/README.md`](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/forth/README.md).

## 12.7 Benchmarks

**`tests/bench.py [--target T]`** times the programs in `tests/bench/` on one of pkforth's machines, z80sim by default. Each defines `BENCH ( -- n )` and an `\ expect n` line, and the program must print that n. Wider cells may give another n, on a line with the test files' qualifier: `\ expect cells=32 n`. The time of one `BENCH` is the difference between a run that calls it and one that does not, so start-up and output are not counted. Each emulator counts in its own processor's units (Z80 T-states, eZ80 bus cycles, 68000, LH5801, 6502, 8086 and HD61700 clock cycles), so only the times of one target compare. With `--target z80`:

| Benchmark | What it does | T-states | s at 8 MHz | Bytes |
|---|---|---|---|---|
| `nqueens` | all 8-queens solutions with backtracking (`examples/NQUEENS.FTH` from Forth850) | 1187717 | 0.148 | 239 |
| `sieve` | primes below 16384, byte flags | 3237980 | 0.405 | 8333 |
| `fib` | recursive `20 FIB` | 2178183 | 0.272 | 67 |
| `bubble` | bubble sort of 300 cells | 12969421 | 1.621 | 959 |

`python3 pkforth/tests/bench.py nqueens fib` runs some of them. The z80 target has no BREAK test in its loops, and its `EMIT` is one `out`, so it is a little faster than `--target g850`. The comparison with Forth850 on the PC-G850VS is in [8.a-2](08a-2-g850-performance.md) and in [`Sharp-PC-G850VS/forth/README.md`](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/forth/README.md#benchmarks): pkforth is 5.0 to 7.6 times faster.

## 12.8 Documentation, portability and the tools

- **`tests/doc_examples.py`** checks the documentation (`-v` lists each example). Every ```` ```forth ```` block in `docs/pkforth/` that is followed by a line saying what it prints ("Prints `…`.", or "Prints:" and a ```` ```text ```` block) is compiled with `--target z80` and run on z80sim. Its output, without trailing spaces and blank lines, must be exactly that; so the outputs shown are those of 16-bit cells. Those under a heading marked (8086) are compiled with `--target 8086` and run on i86sim. Blocks without such a line are not compiled. The examples of the PC-G850VS pages ([chapter 8.a-1](08a-1-g850-words.md) and [8.a](08a-g850.md)), and those under a heading marked (G), are left to the kit, which compiles all of them and runs those that say what they print on rt850 ([8.a](08a-g850.md#8a10-testing)). For example, this block in a chapter:

  ````
  ```forth
  : MAIN  7 2 /MOD . . ;
  ```
  Prints `3 1`.
  ````

  It also checks the links: every link to an anchor, in its page or in another one, and every link to a file, must lead somewhere, and every word entry in [chapters 5](05-words.md) and [8.a-1](08a-1-g850-words.md) must be linked from a summary table.
- **`tests/asm_check.py`** checks pkforth's assembler ([13.5](13-the-assembler.md#135-testing)): every Z80 and eZ80 instruction form, and the test programs for `z80`, `g850`, `ez80` and `ti84ce`, against z88dk's bytes (skipped without z88dk); the 68000's and the LH5801's instructions against known encodings; the 6502's 151 opcodes against Ghidra's description of the 6502; the 6809's instructions, each in all its modes, against Ghidra's description of the 6809, and every indexed form; every instruction form of the 8086 and the 80186 against clang's assembler (skipped without clang); every instruction form of the HD61700 against HD61's table; and errors that must stay errors. On every target, a `.bin` written directly must be the `.bin` of the `.asm`, for each test file.
- **`tests/playground_keys.py`** checks `--playground`: the input words on the eight plain machines with keys typed (`--keys`), a program that waits when none is left, and the errors without the option or on another platform.
- **`tests/io_reads.py`** checks that every `C@` and `C!` of a numeric address stays in the program, on the plain Z80, eZ80, 68000, LH5801, 6502, 6809 and 8086, the C64 and the PC-1500: the address may be a register of the machine, such as the C64's raster line, and each read of it counts.
- **`tests/comments.py`** checks the source comments ([3.4.1](03-how-a-program-is-compiled.md#341-source-comments)): the instructions are the same with `--comments none`, `lines` and `code`, for each test file on nine targets, and the blocks of the inlined words nest and are closed.
- **`tests/linking.py`** checks that the runtime library is linked routine by routine: a routine is in the output when the program uses it, or when a routine that is there calls it or runs into it, and not otherwise.
- **`tests/long_text.py`** checks that pkforth cuts no long text short: a source line of about 600 characters comes out whole in `--comments lines` and `--comments code`, and two names of 281 characters that differ only in the last are two words.
- **`tests/portable.py [N]`** checks that the compiler's output does not depend on the C compiler it was built with. It builds pkforth twice more, with plain `char` signed and unsigned (`-fsigned-char`/`-funsigned-char`, MSVC `/J`), and compiles the test files, the benchmarks and N fuzz programs (100 by default) with all three builds, for the targets `z80`, `g850`, `ez80`, `m68k`, `ti92p`, `lh5801`, `pc1500`, `6502`, `c64`, `6809`, `8086`, `dos`, `fx890p`, `hd61700` and `fx870p`, with and without the optimiser; the fuzz programs also run in the compile-time evaluator. Everything they write must be identical. `char` is unsigned on ARM Linux and signed on macOS, x86 and Windows, so this finds such a bug on any machine. The sizes of `short`, `int` and `long` cannot differ in the same way: the compiler computes with the target's cells through the fixed-size types of `src/cell.h` ([11.3](11-inside-the-compiler.md#113-foundations)).
- **`tests/sanitize.py [N]`** runs the tests on a build of pkforth with AddressSanitizer and UndefinedBehaviorSanitizer (`-fsanitize=address,undefined`), which stop the compiler at the first access out of bounds, use after free, signed overflow or shift too far, with a report. It first checks that the sanitizers stop a small program with an overflow, then runs `check.py --quick`'s steps, the Forth 2012 suite on the Z80, the LH5801, the 6502 and the 6809 and N fuzz programs (100 by default) for each processor, with that build (the scripts take it from `PKFORTH_EXE`). Any report fails it; reports are kept in `build/sanitize/`. Leaks are not checked: pkforth frees little before it exits, on purpose. It is skipped with MSVC, and with a compiler that cannot build with the sanitizers (gcc on Linux needs libasan and libubsan). `tests/long_names.fs` gives it names of 200 and 281 characters.
- **`tests/ez80check/ez80check.py [N] [--seed S]`** checks ez80sim, on which every eZ80 test runs, against an eZ80 that pkforth did not write: the core of [CEmu](https://github.com/CE-Programming/CEmu), the TI-84 Plus CE emulator. `ez80xcheck.c` gives both the same random registers and memory, runs one random instruction in ADL mode on each (a block instruction such as `ldir` to its end), and compares the registers, the documented flags (S, Z, H, P/V, N, C) and the memory written; N instructions (200,000 by default), about 60% of them compared. It runs the `.sil` suffix on `add`, `adc` and `sbc hl,rr`, which the eZ80's float runtime uses, and leaves out what ez80sim does not model (interrupts, I/O but port 1, the other suffixes, the ED opcodes pkforth does not use) and the opcodes the eZ80 does not have, which CEmu traps. The cycles are counted, not compared: ez80sim's count one per byte moved, a rough measure. CEmu is under the GPL, so its files are not in this repository: the script downloads them from GitHub at a fixed commit, checks their SHA-256 sums, keeps them in `build/ext/`, and builds `core/cpu.c` alone with `cemu_shim.c`, which stands in for the rest of CEmu (memory with no wait states, no interrupts). Without the network the first time, it is skipped.
- **`tests/i86check/i86check.py`** checks the 8086 and the 80186 of i86sim and z1sim against real processors, with the [SingleStepTests](https://github.com/SingleStepTests): single instructions with the registers and the memory before and after, recorded on a chip. It runs those of an Intel 80C86 for every documented opcode, and for the instructions that the 80186 adds, those of an NEC V20, which has them too. The files (about 20 MB, MIT licence) are downloaded at a fixed commit and kept in `build/ext/`; without the network the first time, it is skipped.
- **`tests/m6809check/m6809check.py`** compares the 6809 of m6809sim with MAME's: random instructions, with random registers and memory, run by both, which must leave the same registers, memory and cycles. MAME's core (BSD-3-Clause) is downloaded at a fixed commit, checked against its SHA-256 and kept in `build/ext/`; without the network the first time, or without a C++ compiler, it is skipped.
- **`tests/same_output.py [REF]`** is for a change that must not change the output, such as a refactoring. It compiles every test file, benchmark and Forth program of the repository (pkforth's tests and the PC-G850VS kit's examples and Forth files) for every target, with the default options, `--no-opt`, `--comments code` and `--comments none`, with the current pkforth and with REF, and prints how many cases differ for each target, then the first 40 of them (where what they write differs: the asm, the messages, the exit status). A change meant for one back end should leave the other targets the same. REF is another pkforth or a git revision, built into `build/same_output/` (by default `HEAD`, the last commit). It is not part of `check.py`, since a change of output is often what a change is for.

## 12.9 Everything at once

`python3 pkforth/check.py` (or `make -C pkforth check`) builds pkforth and its emulators with whatever C compiler there is (`pkforth/build.py`; lh5801sim is C++, with no use of the C++ library), runs these steps, then prints `pkforth: all passed` or the steps that failed. `--quick` (or `make -C pkforth test`) runs the first group only. `python3 check.py` at the repository root does this and then runs the PC-G850VS kit's tests too, which run the same scripts on rt850 with `--target g850` ([8.a](08a-g850.md#8a10-testing)).

| Step | Where it runs | |
|---|---|---|
| `run_tests.py` | `z80`, `ez80`, `ti84ce`, `m68k`, `ti92p`, `lh5801`, `pc1500`, `6502`, `c64`, `6809`, `8086`, `8086-small`, `80186`, `80186-small`, `dos`, `fx890p`, `z1gr`, `hd61700`, `fx870p`, `vx4`, `vx4-40k` (a VX-4 with 40 KB of RAM), `--cpu eval24`, `--cpu eval32` | quick |
| `z1.py` | the Casios' own words and the way a program is loaded, on both ROMs | quick |
| `vx.py` | the same for the FX-870P and the VX-4, with 8 KB and with 40 KB | quick |
| `pc1500.py` | BASIC's numbers and variables on the PC-1500's ROMs A01, A03 and A04, and random expressions against its BASIC | quick |
| `run_tests.py --float f32-stack` | `z80`, `m68k`, `80186`, `hd61700` | quick |
| | `ez80`, `lh5801`, `6502`, `6809`, `8086-small`, `--cpu eval32` | full |
| `run_tests.py --float f64` | `z80`, `6502`, `6809`, `8086-small`, `hd61700`; the float tests with `--cpu eval24` | quick |
| | `ez80`, `m68k`, `lh5801`, `c64`, `80186`, `--cpu eval32` | full |
| `run_tests.py --float f64-stack` | `lh5801` | quick |
| | `z80`, `ez80`, `m68k`, `6502`, `6809`, `8086`, `fx890p`, `hd61700`, `fx870p` | full |
| `playground_keys.py` | the plain machines | quick |
| `io_reads.py`, `comments.py`, `linking.py`, `asm_check.py`, `long_text.py`, `doc_examples.py`, `fmath_check.py`, `fconv.py` (evaluator) | the host | quick |
| `fops.py` | each processor (`z80`, `m68k`, `ez80`, `lh5801`, `6502`, `6809`, `8086`, `hd61700`); `--stack` on `z80` and `lh5801` | quick |
| | each processor again with more operands; `fx890p`, `fx870p`; `--stack` on `ez80`, `m68k`, `6502`, `6809`, `8086-small` and `hd61700` | full |
| `f64ops.py` | `z80`, `m68k`, `6502`, `6809`, `80186-small`, `--cpu eval24` | quick |
| | each processor with more operands, `--cpu eval32`, `ti92p` (its screen wraps lines at 40 characters: the test prints shorter ones); `--stack` on `z80`, `m68k`, `6502`, `6809` and `80186` | full |
| `fuzz.py` | 300 programs on each processor (600 on `hd61700`), 100 on `c64` and `fx870p` | full |
| `ffuzz.py` | 100 programs on each processor, 30 on `ti84ce` | full |
| `fconv.py` | each processor, `fx890p`; on `6502`, two programs of 150 cases, since 300 pass its 64 KB | full |
| `suite.py` | `z80` with and without `--no-opt`, `ez80`, `m68k`, `ti92p`, `lh5801`, `pc1500`, `6502`, `c64`, `6809` with and without `--no-opt`, `8086` at both levels and in both models, `dos`, `fx890p`, `z1gr`, `hd61700`, `fx870p`, `--cpu eval24`, `--cpu eval32` | full |
| `bench.py` | `z80`, `6502`, `6809`, `8086`, `hd61700` | full |
| `portable.py`, `sanitize.py`, `ez80check.py`, `i86check.py`, `m6809check.py` | | full |
