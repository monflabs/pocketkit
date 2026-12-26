# 14. Testing the compiler

This chapter is about testing pkforth itself, for those who work on the compiler. To test a program of your own, see [chapter 9](09-testing-programs.md).

pkforth tests itself on a plain Z80. Its tests need only a C compiler and Python 3, and nothing from the PC-G850VS kit; with z88dk installed, `tests/asm_check.py` also compares pkforth's Z80 and eZ80 bytes with z88dk's.

- **The machine.** `tools/z80sim` is a small Z80 emulator, built from `tools/z80sim.c` by `build.py` when a test script needs it, and by the Makefile.
  - It has 64 KB of RAM. `OUT (1),A` writes a character to standard output, and `IN A,(1)` reads from the `--in` text.
  - It counts T-states for every documented instruction, plus the undocumented ones that use IXH/IXL/IYH/IYL.
  - The programs are compiled with `--target z80` ([4.8](04-runtime-model.md#48-platforms)). The program is loaded at 0100h, called with a return to a HALT at 0000h, and stopped when it returns there.
  - `pkforth/tools/z80sim --dump FB00h 16 prog.bin` also prints 16 bytes of memory from FB00h (`PAD` on this target) after the run, in hex. Write hexadecimal addresses with `h` or `0x`: a bare `FB00` is not read as hexadecimal. Its options are those of every simulator ([10](10-platforms.md#simulators)), and what is z80sim's own is in [10.4](platforms/z80.md#z80sim).
  - The scripts reach it through `tests/machine.py`, which assembles and runs a program and returns the output lines, the memory dumps, the T-states and the size. Another emulator can be plugged in the same way: [`Sharp-PC-G850VS/forth/`](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/forth/README.md) does this for rt850, the PC-G850VS emulator, and runs all of these scripts with `--target g850`. It also checks z80sim against that emulator, instruction by instruction and on whole programs.

- **`tests/run_tests.py`** compiles each `tests/*.fs`, assembles it, runs it on z80sim, and checks the expectations written in the source.

  ```sh
  python3 pkforth/tests/run_tests.py            # every test
  python3 pkforth/tests/run_tests.py arith -v   # the tests whose name contains "arith"; -v shows the output
  ```

  It prints `ok` or `FAIL` and the reasons for each file, then `N/M passed on z80sim (--target z80)`. The expectations are the directives of [chapter 9](09-testing-programs.md#92-directives), the same that `pocket test` and the kit's runners read. The tests here use only what every target has: they print with `EMIT`, `TYPE` and `.`, or store results in memory.

<a id="other-machines"></a>**pkforth's other machines.** `--target ez80` runs the tests on ez80sim, the plain eZ80 in ADL mode with 24-bit cells ([10.5](platforms/ez80.md)), and `--target ti84ce` on ez80sim with the stand-ins for TI-OS ([10.6](platforms/ti84ce.md#testing-without-a-calculator)); `--target m68k` runs them on m68ksim, the plain 68000 with 32-bit cells ([10.7](platforms/m68k.md)), and `--target ti92p` on m68ksim as TI-92 Plus programs, loaded and relocated as AMS does ([10.8](platforms/ti92p.md#testing-without-a-calculator)); `--target lh5801` runs them on lh5801sim, the plain LH5801 with 16-bit cells stored high byte first ([10.9](platforms/lh5801.md)), and `--target pc1500` on lh5801sim as PC-1500 programs, called as BASIC's `CALL` does ([10.10](platforms/pc1500.md#testing-without-a-pc-1500)). The fuzzer needs a fixed `PAD`, so it does not run on `ti92p` or `pc1500`. A test file larger than the machine's memory, which its emulator refuses as `too-large`, is skipped (the PC-1500 has little RAM); the suite splits itself into programs that fit. `run_tests.py`, `fuzz.py` and `suite.py` take it:

  ```sh
  python3 pkforth/tests/run_tests.py --target ez80
  python3 pkforth/tests/fuzz.py 300 1 --target ez80
  python3 pkforth/tests/suite.py --target ez80
  ```

  A test that needs floating point says so with `\ floats`, and is skipped on a back end without it (none now). The fuzzer leaves out the loops that can wrap around (65,534 turns with 16-bit cells, 2^24 − 2 with 24, 2^32 − 2 with 32) when the cells are wider than 16 bits.

<a id="other-cell-widths"></a>**Other cell widths.** pkforth's processors may have cells of 16, 24 or 32 bits ([13.3](13-inside-the-compiler.md#133-foundations)). Before a processor has a back end, its cell width can be tested in the evaluator: `pkforth --run --cpu eval24` runs a program with 24-bit cells (low byte first, as an eZ80), `--cpu eval32` with 32-bit cells (high byte first, aligned on 2, as a 68000).

  ```sh
  python3 pkforth/tests/run_tests.py --cpu eval32   # the test files in the evaluator, 32-bit cells
  python3 pkforth/tests/suite.py --cpu eval24       # the Forth 2012 suite in the evaluator, 24-bit cells
  ```

  - `run_tests.py --cpu NAME` checks only the `expect text` lines there. Compile-error tests, the expectations on compiled code (`mem`, `size-max`…) and the tests marked `\ machine only: REASON` (an uncaught `THROW`, memory past the data space) are skipped.
  - Output that depends on the cell width has an expectation for each width where it differs. `\ expect cells=24,32 text 2 "…"` applies only to those widths, `endian=big` or `endian=little` only to that byte order, `cpu=z80,lh5801` only to those processors (for a size, which depends on the code: `\ expect cpu=z80 size-max 900`), and a qualified text line replaces the plain `expect text` line of the same row, which is written for 16-bit cells. `\ cells 16` limits a whole test to those widths.
  - The values of the hash tests at other widths (`bc_loops.fs`, `compare_const.fs`, `flag_branch.fs`, `mul_const.fs`) were checked against a Python model of each test, which also gives their 16-bit values.
  - `suite.py --cpu NAME` compiles the suite for the machine as usual (which decides the tests that run at compile time), then runs both the compile-time and the run-time tests in the evaluator with that CPU's cells, and not on z80sim.

- **`tests/fuzz.py N SEED`** is a differential fuzzer.
  - It generates random words from literals, variables, stack shuffles, arithmetic, comparisons, `IF`/`ELSE`, loops, `>R`, calls, `EXECUTE`, `CATCH` and a recursive word.
  - It runs each program twice: once with `pkforth --run`, which uses the evaluator and no Z80 code, and once as compiled code on z80sim.
  - The results are stored at PAD, and the two memory images must be identical.
  - This catches miscompilations in the virtual stack and the optimiser that hand-written tests miss. `check.py` runs 300 programs; with no arguments, `fuzz.py` runs 50 from seed 1.

- **`tests/ffuzz.py N SEED [--target T]`** does the same for floating point (by default 20 programs from seed 1, on z80sim; `check.py` runs 100 on z80sim, m68ksim, ez80sim and lh5801sim, and 30 with `--target ti84ce`).
  - Each program has about 20 random float operations: the four operations, rounding, conversions, comparisons, `>FLOAT` on good and bad strings, and `REPRESENT`.
  - Each operation is compiled twice. With literal operands (`1.5E 2E F+`), the optimiser computes it at compile time. With operands in variables, the program computes it. `CATCH` records the exception codes too.
  - The evaluator, the compile-time results and the compiled code must agree to the bit: the compiler computes with `src/fmath.c`, the machine with its float runtime, and both are IEEE 754, infinities, NaN, -0 and subnormal numbers included.
  - [`Sharp-PC-G850VS/forth/ffuzz.py`](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/forth/README.md) runs the same programs on rt850, an independent emulator.
- **`tests/fmath/fmath_check.py [N] [SEED]`** checks `src/fmath.c` against the host's own IEEE arithmetic: N random operands of every kind (300,000 by default) for every operation, and as many literals against the host's `strtof()`. A host without single-precision arithmetic or subnormal numbers skips that part. Then it checks `f32_scale10()` (`F.SCALE`, the core of `REPRESENT`) on N / 10 operands against Python's exact fractions.
- **`tests/fops.py [N] [SEED] [--target T] [--stack]`** checks a machine's float runtime operation by operation (with `--stack`, through the float stack of `--float f32-stack`, `F.SCALE` left out): N operands of each of `F+` `F-` `F*` `F/` `FTRUNC` `FLOOR` `FROUND` `F>D` `D>F`, the comparisons, `FMAX` `FMIN` and `F.SCALE` (100 by default), many of them zeros, subnormal numbers, infinities, NaNs with any payload, and the edges of the ranges, in a table of cells; a program for each operation prints the results in hex, which must be the bits of IEEE 754 as Python computes them (in binary64, then rounded to binary32, which is exact for these operations), and for `F.SCALE` the integer of Python's exact fractions.
- **`tests/fconv.py [N] [SEED] [--target T]`** checks the prelude's `REPRESENT` and `>FLOAT` (N of each, 300 by default) against Python's exact decimal conversions, and the comparisons `F=` `F<` `F0=` `F0<` `FMAX` `FMIN` on infinities, NaNs, zeros and random floats against Python's, in the evaluator, or with `--target` on that target's emulator (not the PC-1500: the program is too large).
- **`tests/f64ops.py [N] [SEED] [--target T | --cpu eval24|eval32] [--stack]`** checks double precision (with `--stack`, `--float f64-stack`) (`--float f64`, `lib/float/f64.fs`) word by word: N operands (50 by default) of each of `F+` `F-` `F*` `F/` `FTRUNC` `FLOOR` `FROUND` `F>D` `D>F` `F<` `F=`, many of them special, whose results must be the bits of Python's binary64; `REPRESENT` against Python's exact formatting; `>FLOAT` and the compiler's literals (`fmath_atod()`) against Python's exact fractions; and the long division `(B.DIV)` on limbs chosen to reach its rare corrections. It runs on a machine (z80sim by default) or in the evaluator with 24- or 32-bit cells. The test file `f64limb.fs` checks the primitives under it (`(N+)` `(N*-)` `(NSHR)`…, `rt/CPU/f64limb.asm`) alone, on numbers of 1 to 7 limbs and their edge cases (and `(N/S)` by divisors below 256, its byte-at-a-time path), against hashes computed by a Python model.

- **`tests/suite.py`** runs the Forth 2012 test suite: Gerry Jackson's [forth2012-test-suite](https://github.com/gerryjackson/forth2012-test-suite), built on John Hayes' tests. The six files it runs are in the repository, in `tests/ext/forth2012-test-suite/` (with their notices and the upstream commit):

  ```sh
  python3 pkforth/tests/suite.py            # all files, on z80sim; add -v for every failure and skipped line
  python3 pkforth/tests/suite.py core       # one file: core coreplus coreext double exception string
  python3 pkforth/tests/suite.py --no-opt   # compiled without the IR optimiser
  ```

  The suite runs its tests at the top level (`T{ 1 2 + -> 3 }T`), which in pkforth would only test the evaluator. So the script converts each file first:
  - A test whose words can all run on the machine becomes a word of its own, `: TST_17 #17 TESTNO ! T{ … }T ;`. These words run in chunks that fit in memory, both on the machine and in the evaluator.
  - A test that needs the interpreter stays at the top level and runs at compile time. This applies to tests that define words, call `IMMEDIATE` or defining words, use `HERE`, `,` or `BASE`, or read a `VALUE` or `DEFER` that the file changes with `TO` or `IS`.
  - Lines pkforth cannot compile at all are commented out and listed with the compiler's message. Most of these use `EVALUATE`, `>IN`, `SOURCE`, `WORD`, `FIND`, `STATE`, `PARSE` or `:NONAME`.

  The harness is `tests/suite/tester.fs`: Hayes' `tester.fr`, which records the failing test numbers instead of printing source lines. Current results, the same with and without `--no-opt`, and the same on z80sim and on the PC-G850VS (rt850):

  | File | Tests | Run on the Z80 | At compile time | Failed |
  |---|---|---|---|---|
  | `core.fr` | 638 | 554 | 45 | 0 |
  | `coreplustest.fth` | 101 | 67 | 26 | 0 |
  | `coreexttest.fth` | 383 | 241 | 58 | 0 |
  | `doubletest.fth` | 247 | 221 | 26 | 0 |
  | `exceptiontest.fth` | 9 | 8 | 0 | 0 |
  | `stringtest.fth` | 135 | 46 | 12 | 0 |

  In all, 1137 tests run as Z80 code and 167 at compile time. The tests in neither column were skipped. In `stringtest.fth`, most of them use `$"`, which needs `PARSE`, or the Forth 2012 words `REPLACES`, `SUBSTITUTE` and `UNESCAPE`, which Forth850 does not have. `prelimtest.fth` cannot be converted: it is built on `>IN` and `SOURCE`. The other word sets (block, file, locals, memory, search order, facility, tools) are not in Forth850.

  How the same files fare in the real Forth850 is in [`Sharp-PC-G850VS/forth/README.md`](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/forth/README.md).

- **`tests/bench.py [--target T]`** times the programs in `tests/bench/` on one of pkforth's machines, z80sim by default. Each defines `BENCH ( -- n )` and an `\ expect n` line, and the program must print that n. Wider cells may give another n, on a line with the test files' qualifier: `\ expect cells=32 n`. The time of one `BENCH` is the difference between a run that calls it and one that does not, so start-up and output are not counted. Each emulator counts in its own processor's units (Z80 T-states, eZ80 bus cycles, 68000 and LH5801 clock cycles), so only the times of one target compare. With `--target z80`:

  | Benchmark | What it does | T-states | s at 8 MHz | Bytes |
  |---|---|---|---|---|
  | `nqueens` | all 8-queens solutions with backtracking (`examples/NQUEENS.FTH` from Forth850) | 1194427 | 0.149 | 245 |
  | `sieve` | primes below 16384, byte flags | 3368950 | 0.421 | 8339 |
  | `fib` | recursive `20 FIB` | 2265743 | 0.283 | 75 |
  | `bubble` | bubble sort of 300 cells | 12978391 | 1.622 | 968 |

  `python3 pkforth/tests/bench.py nqueens fib` runs some of them. The z80 target has no BREAK test in its loops, and its `EMIT` is one `out`, so it is a little faster than `--target g850`. The comparison with Forth850 on the PC-G850VS is in [10.3](platforms/g850-performance.md) and in [`Sharp-PC-G850VS/forth/README.md`](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/forth/README.md#benchmarks): pkforth is 5.0 to 7.3 times faster.

- **`tests/doc_examples.py`** checks the documentation (`-v` lists each example). Every ```` ```forth ```` block in `docs/pkforth/` and `docs/pkforth/platforms/` that is followed by a line saying what it prints ("Prints `…`.", or "Prints:" and a ```` ```text ```` block) is compiled with `--target z80` and run on z80sim. Its output, without trailing spaces and blank lines, must be exactly that. Blocks without such a line are not compiled. The examples of the PC-G850VS pages ([chapter 10.2](platforms/g850-words.md) and [10.1](platforms/g850.md)), and those under a heading marked (G), are left to the kit, which compiles all of them and runs those that say what they print on rt850 ([10.1](platforms/g850.md#testing)). For example, this block in a chapter:

  ````
  ```forth
  : MAIN  7 2 /MOD . . ;
  ```
  Prints `3 1`.
  ```` It also checks the links: every link to an anchor, in its page or in another one, and every link to a file, must lead somewhere, and every word entry in [chapters 5](05-words.md) and [10.2](platforms/g850-words.md) must be linked from a summary table.

- **`tests/portable.py [N]`** checks that the compiler's output does not depend on the C compiler it was built with. It builds pkforth twice more, with plain `char` signed and unsigned (`-fsigned-char`/`-funsigned-char`, MSVC `/J`), and compiles the test files, the benchmarks and N fuzz programs (100 by default) with all three builds, for both targets, with and without the optimiser; the fuzz programs also run in the compile-time evaluator. Everything they write must be identical. `char` is unsigned on ARM Linux and signed on macOS, x86 and Windows, so this finds such a bug on any machine. The sizes of `short`, `int` and `long` cannot differ in the same way: the compiler computes with the target's cells through the fixed-size types of `src/cell.h` (from `<stdint.h>`), and that header stops the build on a host that breaks its remaining assumptions (8-bit bytes, a 32-bit `int`, two's complement, arithmetic right shift).

- **`tests/sanitize.py [N]`** runs the tests on a build of pkforth with AddressSanitizer and UndefinedBehaviorSanitizer (`-fsanitize=address,undefined`), which stop the compiler at the first access out of bounds, use after free, signed overflow or shift too far, with a report. It first checks that the sanitizers stop a small program with an overflow, then runs `check.py --quick`'s steps, the Forth 2012 suite on the Z80 and the LH5801 and N fuzz programs (100 by default) for each processor, with that build (the scripts take it from `PKFORTH_EXE`). Any report fails it; reports are kept in `build/sanitize/`. Leaks are not checked: pkforth frees little before it exits, on purpose. It is skipped with MSVC, and with a compiler that cannot build with the sanitizers (gcc on Linux needs libasan and libubsan). `tests/long_names.fs` gives it names of 200 and 281 characters, which once overflowed the Z80 back end's buffers and, past 255 characters, became one word.
- **`tests/ez80check/ez80check.py [N] [--seed S]`** checks ez80sim, on which every eZ80 test runs, against an eZ80 that pkforth did not write: the core of [CEmu](https://github.com/CE-Programming/CEmu), the TI-84 Plus CE emulator. `ez80xcheck.c` gives both the same random registers and memory, runs one random instruction in ADL mode on each (a block instruction such as `ldir` to its end), and compares the registers, the documented flags (S, Z, H, P/V, N, C) and the memory written; N instructions (200,000 by default), about 60% of them compared. It runs the `.sil` suffix on `add`, `adc` and `sbc hl,rr`, which the eZ80's float runtime uses, and leaves out what ez80sim does not model (interrupts, I/O but port 1, the other suffixes, the ED opcodes pkforth does not use) and the opcodes the eZ80 does not have, which CEmu traps. The cycles are counted, not compared: ez80sim's count one per byte moved, a rough measure. CEmu is under the GPL, so its files are not in this repository: the script downloads them from GitHub at a fixed commit, checks their SHA-256 sums, keeps them in `build/ext/`, and builds `core/cpu.c` alone with `cemu_shim.c`, which stands in for the rest of CEmu (memory with no wait states, no interrupts). Without the network the first time, it is skipped.

- **`tests/long_text.py`** checks that pkforth cuts no long text short: a source line of about 600 characters comes out whole in `--comments lines` and `--comments code`, and two names of 281 characters that differ only in the last are two words.
- **`tests/same_output.py [REF]`** is for a change that must not change the output, such as a refactoring. It compiles every test file, benchmark and Forth program of the repository (pkforth's tests and the PC-G850VS kit's examples and Forth files) for every target, with the default options, `--no-opt`, `--comments code` and `--comments none`, with the current pkforth and with REF, and prints how many cases differ for each target, then the first 40 of them (where what they write differs: the asm, the messages, the exit status). A change meant for one back end should leave the other targets the same. REF is another pkforth or a git revision, built into `build/same_output/` (by default `HEAD`, the last commit). It is not part of `check.py`, since a change of output is often what a change is for.
- **Other options:** `run_tests.py`, `fuzz.py`, `suite.py` and `bench.py` add the options in the `PKFORTH_OPTS` environment variable to every compilation, for example `PKFORTH_OPTS=--size python3 pkforth/tests/fuzz.py 250 1`. `suite.py` also takes `--no-opt`.
- **Float formats:** `run_tests.py --float f32-stack` runs the test files with the floats on a float stack ([5.12](05-words.md#512-floating-point)), and `--float f64` or `f64-stack` in double precision; a test's own `\ pkforth --float …` line wins over it (`float_size.fs` and `float_err.fs` test the data-stack format, `--float f32`), and a `\ floats f32 f32-stack` line runs a test only with those formats (`float.fs`'s digits are single precision's; `float64.fs` and `float64_err.fs` are for double precision). `float_words.fs` and `float_words2.fs` use the float words only, with numbers whose results are the same in each format: the kit runs them on rt850 with `--float bcd` too, and the float tests with `--float f64`.

- **Everything at once:** `python3 pkforth/check.py` (or `make -C pkforth check`) runs the test files (on z80sim, on ez80sim with `--target ez80` and `ti84ce`, on m68ksim with `--target m68k` and `ti92p`, on lh5801sim with `--target lh5801` and `pc1500`, then in the evaluator with `--cpu eval24` and `--cpu eval32`; with `--float f32-stack` on z80sim and m68ksim, and without `--quick` also on ez80sim, lh5801sim and `--cpu eval32`; with `--float f64` on z80sim and the float tests with `--cpu eval24`, `f64-stack` on lh5801sim, and without `--quick` on the other machines and `--cpu eval32` too), `linking.py`, `asm_check.py` ([15.5](15-the-assembler.md#155-testing)), `long_text.py`, `doc_examples.py`, `fmath_check.py`, `fconv.py`, `fops.py` on each processor, `f64ops.py` on z80sim, m68ksim and with `--cpu eval24`, the fuzzer (300 programs on z80sim, 300 on ez80sim, 300 on m68ksim, 300 on lh5801sim), the float fuzzer (100 on each processor), `fops.py` again with more operands and `fconv.py` on each processor, `f64ops.py` with more operands on each processor and with `--cpu eval32`, the suite with and without the optimiser, on ez80sim, on m68ksim (`m68k` and `ti92p`), on lh5801sim (`lh5801` and `pc1500`) and with `--cpu eval24` and `eval32`, the benchmarks, `portable.py`, `sanitize.py` and `ez80check.py`, then prints `pkforth: all passed` or the steps that failed. `--quick` (or `make -C pkforth test`) runs everything up to `f64ops.py`. `python3 check.py` at the repository root does this and then runs the PC-G850VS kit's tests too. The scripts run the same on macOS, Linux and Windows; `pkforth/build.py` builds the compiler, z80sim, ez80sim, m68ksim and lh5801sim (C++, with no use of the C++ library) with whatever C compiler there is.

- **On the PC-G850VS.** The kit runs the same scripts on rt850, its emulator of the real machine, with `--target g850` ([10.1](platforms/g850.md#testing)).
