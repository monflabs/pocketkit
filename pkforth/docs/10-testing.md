# 10. Testing

pkforth tests itself on a plain Z80. Its tests need only a C compiler, Python 3 and z88dk, and nothing from the PC-G850VS kit.

- **The machine.** `tools/z80sim` is a small Z80 emulator, built by the Makefile from `tools/z80sim.c`.
  - It has 64 KB of RAM. `OUT (1),A` writes a character to standard output, and `IN A,(1)` reads from the `--in` text.
  - It counts T-states for every documented instruction, plus the undocumented ones that use IXH/IXL/IYH/IYL.
  - The programs are compiled with `--target z80` ([4.8](04-runtime-model.md#48-platforms)). The program is loaded at 0100h, called with a return to a HALT at 0000h, and stopped when it returns there.
  - `pkforth/tools/z80sim --dump 7B00 16 prog.bin` also prints memory after the run, in hex.
  - The scripts reach it through `tests/machine.py`, which assembles and runs a program and returns the output lines, the memory dumps, the T-states and the size. Another emulator can be plugged in the same way: [`Sharp-PC-G850VS/forth/`](../../Sharp-PC-G850VS/forth/README.md) does this for rt850, the PC-G850VS emulator, and runs all of these scripts with `--target g850`. It also checks z80sim against that emulator, instruction by instruction and on whole programs.

- **`tests/run_tests.py`** compiles each `tests/*.fs`, assembles it, runs it on z80sim, and checks the expectations written in the source:

  ```forth
  \ expect text 0 "HELLO"          output line 0 is HELLO (on a machine with a screen: row 0)
  \ expect mem FB00 0300           memory at FB00h holds these bytes after the run
  \ pkforth --no-break             extra compiler options
  \ error                          the file must NOT compile
  \ setup brk 1                    a machine setup command (the PC-G850VS tests use it for BREAK)
  ```

  The tests here use only what every target has: they print with `EMIT`, `TYPE` and `.`, or store results in memory.

- **`tests/fuzz.py N SEED`** is a differential fuzzer.
  - It generates random words from literals, variables, stack shuffles, arithmetic, comparisons, `IF`/`ELSE`, loops, `>R`, calls, `EXECUTE`, `CATCH` and a recursive word.
  - It runs each program twice: once with `pkforth --run`, which uses the evaluator and no Z80 code, and once as compiled code on z80sim.
  - The results are stored at PAD, and the two memory images must be identical.
  - This catches miscompilations in the virtual stack and the optimiser that hand-written tests miss. The current back end agrees on several thousand random programs.

- **`tests/ffuzz.py N SEED`** does the same for floating point.
  - Each program has about 20 random float operations: the four operations, rounding, conversions, comparisons, `>FLOAT` on good and bad strings, and `REPRESENT`.
  - Each operation is compiled twice. With literal operands (`1.5E 2E F+`), the optimiser computes it at compile time. With operands in variables, the program computes it. `CATCH` records the exception codes too.
  - The evaluator, the compile-time results and the compiled code must agree to the bit. All three use Forth850's library, but the compiler runs it on its own Z80 emulator. [`Sharp-PC-G850VS/forth/ffuzz.py`](../../Sharp-PC-G850VS/forth/README.md) runs the same programs in the real Forth850 and on rt850, an independent emulator.
  - `tools/fmath.py --check` checks that the floating-point runtime is what the script makes from `mathr.asm`.

- **`tests/suite.py`** runs the Forth 2012 test suite: Gerry Jackson's [forth2012-test-suite](https://github.com/gerryjackson/forth2012-test-suite), built on John Hayes' tests. The six files it runs are in the repository, in `tests/ext/forth2012-test-suite/` (with their notices and the upstream commit):

  ```sh
  python3 pkforth/tests/suite.py            # all files, on z80sim; add -v for every failure and skipped line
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
  | `coreexttest.fth` | 383 | 241 | 62 | 0 |
  | `doubletest.fth` | 247 | 221 | 26 | 0 |
  | `exceptiontest.fth` | 9 | 8 | 0 | 0 |
  | `stringtest.fth` | 135 | 46 | 12 | 0 |

  The tests in neither column were skipped. In `stringtest.fth`, most of them use `$"`, which needs `PARSE`, or the Forth 2012 words `REPLACES`, `SUBSTITUTE` and `UNESCAPE`, which Forth850 does not have. `prelimtest.fth` cannot be converted: it is built on `>IN` and `SOURCE`. The other word sets (block, file, locals, memory, search order, facility, tools) are not in Forth850.

  How the same files fare in the real Forth850 is in [`Sharp-PC-G850VS/forth/README.md`](../../Sharp-PC-G850VS/forth/README.md).

- **`tests/bench.py`** times the programs in `tests/bench/` on z80sim. Each defines `BENCH ( -- n )` and an `\ expect n` line, and the program must print that n. The time of one `BENCH` is the difference between a run that calls it and one that does not, so start-up and output are not counted. With `--target z80`:

  | Benchmark | What it does | T-states | s at 8 MHz | Bytes |
  |---|---|---|---|---|
  | `nqueens` | all 8-queens solutions with backtracking (`examples/NQUEENS.FTH` from Forth850) | 1269510 | 0.159 | 300 |
  | `sieve` | primes below 16384, byte flags | 3368950 | 0.421 | 8381 |
  | `fib` | recursive `20 FIB` | 2265743 | 0.283 | 75 |
  | `bubble` | bubble sort of 300 cells | 14938485 | 1.867 | 964 |

  The z80 target has no BREAK test in its loops, so it is a little faster than `--target g850`. The comparison with Forth850 on the PC-G850VS is in [`Sharp-PC-G850VS/forth/README.md`](../../Sharp-PC-G850VS/forth/README.md#benchmarks): pkforth is 4.4 to 7.3 times faster.

- **`tests/doc_examples.py`** checks the documentation. Every ```` ```forth ```` block in `docs/` and `docs/platforms/` that is followed by a line saying what it prints ("Prints `…`.", or "Prints:" and a ```` ```text ```` block) is compiled with `--target z80` and run on z80sim, and its output must be exactly that. The examples of the PC-G850VS pages ([chapter 5.1](05.1-g850-words.md) and [11.1](platforms/g850.md)) are left to the kit, which runs them on rt850 ([11.1](platforms/g850.md#testing)). It also checks the links: every link to an anchor, in its page or in another one, and every link to a file, must lead somewhere, and every word entry in [chapters 5](05-words.md) and [5.1](05.1-g850-words.md) must be linked from a summary table.

- **`tests/portable.py`** checks that the compiler's output does not depend on the C compiler it was built with. It builds pkforth twice more, with plain `char` signed and unsigned (`-fsigned-char`/`-funsigned-char`, MSVC `/J`), and compiles the test files, the benchmarks and 100 fuzz programs with all three builds, for both targets, with and without the optimiser; the fuzz programs also run in the compile-time evaluator. Everything they write must be identical. `char` is unsigned on ARM Linux and signed on macOS, x86 and Windows, so this finds such a bug on any machine. The sizes of `short`, `int` and `long` cannot differ in the same way: the compiler computes with the target's cells through the fixed-size types of `src/cell.h` (from `<stdint.h>`), and that header stops the build on a host that breaks its remaining assumptions (8-bit bytes, a 32-bit `int`, two's complement, arithmetic right shift).

- **Other options:** the first four scripts add the options in the `PKFORTH_OPTS` environment variable to every compilation, for example `PKFORTH_OPTS=--size python3 pkforth/tests/fuzz.py 250 1`. `suite.py` also takes `--no-opt`.

- **Everything at once:** `python3 pkforth/check.py` (or `make -C pkforth check`) runs the test files, the fuzzer (300 programs), the suite with and without the optimiser, the benchmarks, `doc_examples.py` and `portable.py`. `python3 check.py` at the repository root does this and then runs the PC-G850VS kit's tests too. The scripts run the same on macOS, Linux and Windows; `pkforth/build.py` builds the compiler and z80sim with whatever C compiler there is.

- **`--run` as a reference:** to check a program of your own without an emulator, run `pkforth --run prog.fs` and compare its output with what the machine shows.
