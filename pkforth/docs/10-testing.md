# 10. Testing

- **`tests/run_tests.py`** compiles each `tests/*.fs`, assembles it, runs it on the rt850 emulator from the snapshot `build/user.ram`, and checks the expectations written in the source:

  ```forth
  \ expect text 0 "HELLO"          screen row 0 starts with HELLO
  \ setup brk 1                    hold BREAK
  \ pkforth --no-break              extra compiler options
  \ error                          the file must NOT compile
  ```

  The directives are those of `tools/runex.py`.

- **`tests/fuzz.py N SEED`** is a differential fuzzer.
  - It generates random words from literals, variables, stack shuffles, arithmetic, comparisons, `IF`/`ELSE`, loops, `>R`, calls, `EXECUTE`, `CATCH` and a recursive word.
  - It runs each program twice: once with `pkforth --run`, which uses the evaluator and no Z80 code, and once as compiled code on rt850.
  - The results are stored at PAD, and the two memory images must be identical.
  - This catches miscompilations in the virtual stack and the optimiser that hand-written tests miss. The current back end agrees on several thousand random programs.

- **`tests/suite.py`** runs the Forth 2012 test suite: Gerry Jackson's [forth2012-test-suite](https://github.com/gerryjackson/forth2012-test-suite), built on John Hayes' tests. Get it once with:

  ```sh
  git clone --depth 1 https://github.com/gerryjackson/forth2012-test-suite build/pkforth/ext/forth2012-test-suite
  python3 pkforth/tests/suite.py            # all files; add -v for every failure and skipped line
  ```

  The suite runs its tests at the top level (`T{ 1 2 + -> 3 }T`), which in pkforth would only test the evaluator. So the script converts each file first:
  - A test whose words can all run on the machine becomes a word of its own, `: TST_17 #17 TESTNO ! T{ … }T ;`. These words run in chunks that fit in memory, both on rt850 and in the evaluator.
  - A test that needs the interpreter stays at the top level and runs at compile time. This applies to tests that define words, call `IMMEDIATE` or defining words, use `HERE`, `,` or `BASE`, or read a `VALUE` or `DEFER` that the file changes with `TO` or `IS`.
  - Lines pkforth cannot compile at all are commented out and listed with the compiler's message. Most of these use `EVALUATE`, `>IN`, `SOURCE`, `WORD`, `FIND`, `STATE`, `PARSE` or `:NONAME`.

  The harness is `tests/suite/tester.fs`: Hayes' `tester.fr`, which records the failing test numbers instead of printing source lines. Current results, the same with and without `--no-opt`:

  | File | Tests | Run on the Z80 | At compile time | Failed |
  |---|---|---|---|---|
  | `core.fr` | 638 | 554 | 45 | 0 |
  | `coreplustest.fth` | 101 | 67 | 26 | 0 |
  | `coreexttest.fth` | 383 | 241 | 62 | 0 |
  | `doubletest.fth` | 247 | 221 | 26 | 0 |
  | `exceptiontest.fth` | 9 | 8 | 0 | 0 |
  | `stringtest.fth` | 135 | 46 | 12 | 0 |

  The tests in neither column were skipped. In `stringtest.fth`, most of them use `$"`, which needs `PARSE`, or the Forth 2012 words `REPLACES`, `SUBSTITUTE` and `UNESCAPE`, which Forth850 does not have. `prelimtest.fth` cannot be converted: it is built on `>IN` and `SOURCE`. The other word sets (block, file, locals, memory, search order, facility, tools) do not exist on the PC-G850.

- **`tests/f850.py`** runs Forth source in the real Forth850 on rt850, as a second reference that does not share any code with pkforth.
  - Get the binary once (BSD licence, Robert van Engelen):

    ```sh
    mkdir -p build/pkforth/ext/forth850 && cd build/pkforth/ext/forth850
    curl -LO https://raw.githubusercontent.com/Robert-van-Engelen/Forth850/main/forth850-full.bin
    curl -LO https://raw.githubusercontent.com/Robert-van-Engelen/Forth850/main/LICENSE.txt
    ```

  - The first run builds the snapshot `build/forth850.ram`: the booted machine with `USER75FF`, Forth850 at 0100h and a small loader word `RUNSRC` typed in with keys.
  - For each run, the source is written into RAM at 6000h, and `RUNSRC` passes each line to `EVALUATE` under `CATCH`. So Forth850's own interpreter compiles the source line by line, as if it were typed, and records the lines that raise an exception. Longer sources are loaded in chunks.
  - `python3 pkforth/tests/f850.py prog.fs -v` runs a file and shows the exceptions and the screen.
  - `python3 pkforth/tests/f850.py --suite` runs the Forth 2012 files unmodified, with the harness `tests/suite/tester850.fs`. `--compat` adds `tests/f850compat.fs`, which defines the few words pkforth has and Forth850 lacks.
  - `python3 pkforth/tests/fuzz.py N SEED --f850` also runs every fuzz program in Forth850: then three results must agree. 1000 programs agree.
  - `python3 pkforth/tests/f850bisect.py build/pkforth/fuzz/fN.fs W3` finds the first token of a word where the engines differ.

  The suite in Forth850, with `--compat`. Every remaining failure is one of the differences in [section 6](06-differences-from-forth850.md):

  | File | Tests | Failed in Forth850 | Cause |
  |---|---|---|---|
  | `core.fr` | 638 | 9 | `FM/MOD` |
  | `coreplustest.fth` | 101 | 2 | `FIND` returns c-addr+1 for a word it does not find |
  | `coreexttest.fth` | 383 | 0 | (`PARSE-NAME` throws -16 on an empty name; `S\"` is missing) |
  | `doubletest.fth` | 247 | 5 | `M+` with a negative n, `DU<` |
  | `exceptiontest.fth` | 9 | 0 | |
  | `stringtest.fth` | 135 | 10 | `REPLACES`, `SUBSTITUTE` and `UNESCAPE` are missing |

  Setting this up found a bug in the emulator: g800's Z80 core got the flags of `cpi`/`cpd` wrong, so Forth850 could not parse a word longer than one character. rt850 now builds with a corrected copy; see `tools/rt850/README.md`.

- **`tests/bench.py`** times the programs in `tests/bench/` on rt850, in pkforth and in Forth850. Each defines `BENCH ( -- n )` and an `\ expect n` line, and both systems must print that n. The time of one `BENCH` is the difference between a run that calls it and one that does not, so loading and start-up are not counted. `--no-f850` times pkforth only.

  | Benchmark | What it does | Forth850 (T-states) | pkforth (T-states) | pkforth (s at 8 MHz) | Speed-up | pkforth bytes |
  |---|---|---|---|---|---|---|
  | `nqueens` | all 8-queens solutions with backtracking (`examples/NQUEENS.FTH` from Forth850) | 6923319 | 1357897 | 0.170 | 5.1× | 745 |
  | `sieve` | primes below 16384, byte flags | 23308193 | 3948612 | 0.494 | 5.9× | 8808 |
  | `fib` | recursive `20 FIB` | 16461008 | 2265743 | 0.283 | 7.3× | 89 |
  | `bubble` | bubble sort of 300 cells | 70855275 | 16082222 | 2.010 | 4.4× | 1403 |

  Forth850's n-queens time on rt850, 6923319 T-states or 0.865 s, is the time its README gives for the real machine, so rt850's timing can be trusted.

- **Other options:** all three scripts add the options in the `PKFORTH_OPTS` environment variable to every compilation, for example `PKFORTH_OPTS=--size python3 pkforth/tests/fuzz.py 250 1`. `suite.py` also takes `--no-opt`.

- **`--run` as a reference:** to check a program of your own without the emulator, run `pkforth --run prog.fs` and compare its output with what the machine shows.
