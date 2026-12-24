# pkforth on the PC-G850VS

[pkforth](../../pkforth/README.md) (Pocket Forth) is a standalone Forth compiler. Its own tests run on a plain Z80 (`--target z80` on its emulator `pkforth/tools/z80sim`), and nothing in `pkforth/` depends on this kit. This folder tests pkforth's PC-G850VS target, `--target g850`, on the kit's emulator rt850, which runs the real ROM. It also compares pkforth with the real Forth850, running on that same emulator.

The dependency goes one way: these scripts use the pkforth compiler and its test scripts (`pkforth/tests/`), and pkforth never uses this folder.

## Requirements

- pkforth's own requirements: a C99 compiler and Python 3 (see [pkforth/README.md](../../pkforth/README.md)); `bfuzz.py` also needs z88dk, for the BASIC side of its comparison.
- rt850 and the ROM image: `check.py` builds the first and downloads the second.

`python3 Sharp-PC-G850VS/check.py` (or `make check` at the repository root) sets these up (downloads the ROM image if needed, builds rt850 and its snapshots) and runs every script below except `f850.py` and `f850bisect.py` (tools for investigating), `perf.py` (it prints pkforth's tables) and `rt850machine.py` (a module). The fuzzers run with fixed arguments: `fuzz.py 200 1`, `fuzz.py 100 2 --f850`, `ffuzz.py 100 1` and `bfuzz.py 40 1 4`. `--quick` runs only the quick ones (the kit's assembly examples, `run_tests.py` and `examples.py`).

The rest is in the repository: the Forth 2012 suite files are pkforth's ([`pkforth/tests/ext/forth2012-test-suite/`](../../pkforth/tests/ext/forth2012-test-suite/README.md)), and Forth850 v1.4 is in [`ext/forth850/`](ext/forth850/README.md) (`forth850-full.bin`, BSD licence, Robert van Engelen).

The command lines below are written from the repository root; the scripts find their files from their own location, so they also run from `Sharp-PC-G850VS/` (e.g. `python3 forth/examples.py`). Output goes to `Sharp-PC-G850VS/build/forth/`.

## Scripts

| Script | What it does |
|---|---|
| `run_tests.py [NAME...] [-v]` | Checks that the ROM addresses in pkforth's g850 runtime (`pkforth/rt/z80/targets/g850/`) match `inc/g850.inc`. Then it runs pkforth's tests (`pkforth/tests/*.fs`) and the PC-G850-only tests in `tests/` on rt850: BREAK, and the machine words (keyboard, screen, sound, graphics, files, serial port, printer). The screen is read back from LCD memory. Besides pkforth's directives, a test can check `\ expect pixel X Y V`, `\ expect out PORT` (a port was written), `\ expect beeps` and `\ expect halt`. `\ setup CMD` runs an rt850 command before the program: `keys …` (rt850's key codes), `keybusy`, `timer`, `brk` or `w ADDR BYTES`. NAME runs only the tests whose file name contains one of them, e.g. `run_tests.py break -v`; `-v` shows the screen. |
| `examples.py [NAME...] [-v]` | The Forth applications of [`examples/forth/`](../examples/forth/README.md): each is compiled with `--target g850` and run on rt850, in a machine prepared with `MON USER3FFF`, with the keys and the expected screen, dots and sound given in its header. NAME picks the examples whose name contains it (`examples.py loan -v`); `-v` shows the screen. |
| `machinecheck.py [NAME...] [-v]` | The machine words that pkforth and Forth850 both have (`KEY` `GETKEY` `INKEY` `KEY?` `KEY-CLEAR` `DRAW` `VIEW` `REVERSE` `ACCEPT` `EDIT`): the same programs, with the same keys, in pkforth and in Forth850. The six rows of the LCD must be identical. NAME picks programs by name (`machinecheck.py inkey`). |
| `doc_examples.py [-v]` | The examples of pkforth's PC-G850VS pages (`docs/pkforth/platforms/g850-words.md` and `platforms/g850.md`) and any other entry marked (G): each is compiled with `--target g850`, and those that say what they print are run on rt850. |
| `fuzz.py [N] [SEED] [--f850]` | pkforth's differential fuzzer (N programs, default 50; SEED default 1): the evaluator (`pkforth --run`) against the compiled code on rt850. `--f850` also runs every program in Forth850, leaves out the templates that are not Forth 2012, and requires all three results to agree. |
| `suite.py [FILE...] [-v] [--no-opt]` | The Forth 2012 test suite through pkforth, with the runtime tests on rt850 in chunks that fit the USER area (0100h–1FFFh). The options are those of `pkforth/tests/suite.py`: a file name (`core`, `coreplus`, `coreext`, `double`, `exception`, `string`; all by default), `-v` to list every failing test, `--no-opt` to turn off pkforth's optimiser. |
| `bench.py [NAME...] [--no-f850]` | pkforth's benchmarks (`pkforth/tests/bench/`), compiled with `--target g850` (BREAK checks included) and timed on rt850 against Forth850 running the same source. `--no-f850` times pkforth only. |
| `perf.py [NAME...]` | The same benchmarks, time and memory, with pkforth's default options, `--size` and `--no-opt`, against Forth850: prints the tables of pkforth's [9.3](../../docs/pkforth/platforms/g850-performance.md). |
| `f850.py FILE [-v]`, `--suite [FILE...] [--compat]`, `--rebuild` | Runs Forth source in the real Forth850 on rt850 (see below). `--rebuild` rebuilds its snapshot. |
| `ffuzz.py [N] [SEED]` | pkforth's floating-point fuzzer (`pkforth/tests/ffuzz.py`; N programs, default 20; SEED default 1): float operations on literals (computed at compile time) and on variables (computed by the program), run in the evaluator, compiled on rt850, and in Forth850, whose floating-point library pkforth uses. The three must agree to the bit. |
| `bfuzz.py [N] [SEED] [DEPTH]` | BASIC's numbers and strings (defaults 10, 1, 3): N rounds of 26 random number expressions (operators, functions, comparisons) and 26 string expressions (`LEFT$` `RIGHT$` `MID$` `CHR$` `STR$` `HEX$` `DMS$` `S+`, with `LEN` and `ASC`), computed by pkforth on rt850 and by BASIC's own `EVAL`. The numbers stored by `B!` and by BASIC must be the same 8 bytes, the strings the same characters, and an expression that fails in BASIC must `THROW` pkforth's code for that error. |
| `f850bisect.py FILE WORD` | For a fuzz program where Forth850 and pkforth disagree, finds the first token of a word where they differ. The fuzz programs are written to `Sharp-PC-G850VS/build/forth/fuzz/` by `fuzz.py`: `python3 Sharp-PC-G850VS/forth/f850bisect.py Sharp-PC-G850VS/build/forth/fuzz/f53.fs W5`. |
| `simcheck.py [N]` | Checks pkforth's Z80 emulator against rt850's (N random instructions, default 300000), so that pkforth's own tests on z80sim can be trusted (see below). |
| `rt850machine.py` | The module behind the others: rt850 as a "machine" for pkforth's test scripts (`pkforth/tests/machine.py`). |

## Forth850 on rt850 (`f850.py`)

Forth850 is a second reference that shares no code with pkforth.

- The first run builds the snapshot `Sharp-PC-G850VS/build/forth850.ram`: the booted machine with `USER75FF`, Forth850 at 0100h, and a small loader word `RUNSRC` typed in with keys.
- For each run, the source is written into RAM at 6000h, and `RUNSRC` passes each line to `EVALUATE` under `CATCH`. Forth850's own interpreter compiles the source line by line, as if it were typed, and records the lines that raise an exception. Longer sources are loaded in chunks.
- `python3 Sharp-PC-G850VS/forth/f850.py prog.fs -v` runs a file and shows the exceptions and the screen.
- `python3 Sharp-PC-G850VS/forth/f850.py --suite` runs the Forth 2012 files unmodified, with the harness `tester850.fs`. `--compat` first loads `f850compat.fs`, which defines the few words pkforth has and Forth850 lacks.

The suite in Forth850, with `--compat`. Every remaining failure is one of the differences in [pkforth's chapter 6](../../docs/pkforth/06-differences-from-forth850.md):

| File | Tests | Failed in Forth850 | Cause |
|---|---|---|---|
| `core.fr` | 638 | 9 | `FM/MOD` |
| `coreplustest.fth` | 101 | 2 | `FIND` returns c-addr+1 for a word it does not find |
| `coreexttest.fth` | 383 | 0 | (`PARSE-NAME` throws -16 on an empty name; `S\"` is missing) |
| `doubletest.fth` | 247 | 5 | `M+` with a negative n, `DU<` |
| `exceptiontest.fth` | 9 | 0 | |
| `stringtest.fth` | 135 | 10 | `REPLACES`, `SUBSTITUTE` and `UNESCAPE` are missing |

Setting this up found a bug in the emulator: g800's Z80 core got the flags of `cpi`/`cpd` wrong, so Forth850 could not parse a word longer than one character. rt850 now builds with a corrected copy; see [tools/rt850/README.md](../tools/rt850/README.md).

## Benchmarks

`python3 Sharp-PC-G850VS/forth/bench.py`, pkforth with `--target g850` (measured 2026-12-10; "pkforth bytes" is the size of the program file):

| Benchmark | What it does | Forth850 (T-states) | pkforth (T-states) | pkforth (s at 8 MHz) | Speed-up | pkforth bytes |
|---|---|---|---|---|---|---|
| `nqueens` | all 8-queens solutions with backtracking (`examples/NQUEENS.FTH` from Forth850) | 6923319 | 1282814 | 0.160 | 5.4× | 690 |
| `sieve` | primes below 16384, byte flags | 23308193 | 3948612 | 0.494 | 5.9× | 8766 |
| `fib` | recursive `20 FIB` | 16461008 | 2265743 | 0.283 | 7.3× | 89 |
| `bubble` | bubble sort of 300 cells | 70855275 | 14122128 | 1.765 | 5.0× | 1413 |

`python3 Sharp-PC-G850VS/forth/perf.py` also measures `--size` and `--no-opt`, and the memory each program takes in both systems: the results are in pkforth's [9.3 PC-G850VS performance](../../docs/pkforth/platforms/g850-performance.md).

Forth850's n-queens time on rt850, 6923319 T-states or 0.865 s, is the time its README gives for the real machine, so rt850's timing can be trusted.

## z80sim against rt850 (`simcheck.py`)

pkforth tests itself on its own small emulator, so that emulator has to be right. `simcheck.py` checks it in two ways:

1. **Instructions.** `z80xcheck.c` runs random single instructions (300000 by default) with random registers and memory, both on z80sim and on the g800 Z80 core inside rt850. It compares the registers, the documented flags, the memory and the T-states. The comment in `z80xcheck.c` lists the forms it leaves out: these are where g800 differs from a real Z80, for example RST timing, DAA's H flag, or the repeated block instructions, which g800 runs in one step. pkforth generates none of them.
2. **Programs.** pkforth's benchmarks, 40 fuzz programs and 10 floating-point fuzz programs are compiled with `--target g850 --no-break`: no ROM calls and no BREAK test, so the same binary runs on both. They run on z80sim and on rt850, and the results at PAD and the T-states must be the same. The one allowed difference is `ADD IX,rr`, which `CATCH` uses: g800 counts it as 10 T-states, a real Z80 as 15. So a program that uses `CATCH` takes 5 T-states more per call on z80sim.

Current result: 228364 instructions with no difference, and all 54 programs the same (14 of them with the `ADD IX` difference).

z80sim's CPU (`pkforth/src/z80/z80cpu.h`) is also the one the compiler uses to compute floats at compile time, so these checks cover that too.
