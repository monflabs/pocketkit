# pkforth on the PC-G850VS

[pkforth](../../pkforth/README.md) (Pocket Forth) is a standalone Forth compiler. Its own tests run on a plain Z80 (`--target z80` on its emulator `pkforth/tools/z80sim`), and nothing in `pkforth/` depends on this kit. This folder tests pkforth's PC-G850VS target, `--target g850`, on the kit's emulator rt850, which runs the real ROM. It also compares pkforth with the real Forth850, running on that same emulator.

The dependency goes one way: these scripts use the pkforth compiler and its test scripts (`pkforth/tests/`), and pkforth never uses this folder.

## Requirements

- pkforth's own requirements: a C99 compiler and z88dk (see [pkforth/README.md](../../pkforth/README.md)).
- rt850, built, and its snapshots `Sharp-PC-850VS/build/booted.ram` and `user.ram` (`cd Sharp-PC-850VS/tools/rt850 && make && ./mkboot.sh`; see [tools/rt850/README.md](../tools/rt850/README.md)).
- For `suite.py`: pkforth's checkout of the Forth 2012 test suite (`git clone --depth 1 https://github.com/gerryjackson/forth2012-test-suite pkforth/build/ext/forth2012-test-suite`).
- For the Forth850 comparisons: `forth850-full.bin` (BSD licence, Robert van Engelen), downloaded once:

  ```sh
  mkdir -p Sharp-PC-850VS/build/ext/forth850 && cd Sharp-PC-850VS/build/ext/forth850
  curl -LO https://raw.githubusercontent.com/Robert-van-Engelen/Forth850/main/forth850-full.bin
  curl -LO https://raw.githubusercontent.com/Robert-van-Engelen/Forth850/main/LICENSE.txt
  ```

- For `simcheck.py`: the g800 sources that rt850 is built from (`G800`, default `~/tools/g800/g800`).

Run everything from the repository root. Output goes to `Sharp-PC-850VS/build/forth/`.

## Scripts

| Script | What it does |
|---|---|
| `run_tests.py` | Checks that the ROM addresses in pkforth's g850 runtime (`pkforth/rt/z80/targets/g850/`) match `inc/g850.inc`. Then it runs pkforth's tests (`pkforth/tests/*.fs`) and the PC-G850-only tests in `tests/` (BREAK, with `\ setup brk 1`) on rt850. The screen is read back from LCD memory. |
| `fuzz.py N SEED` | pkforth's differential fuzzer: the evaluator (`pkforth --run`) against the compiled code on rt850. `--f850` also runs every program in Forth850, leaves out the templates that are not Forth 2012, and requires all three results to agree. |
| `suite.py` | The Forth 2012 test suite through pkforth, with the runtime tests on rt850 in chunks that fit the USER area (0100h–1FFFh). The options are those of `pkforth/tests/suite.py` (`core`, `-v`, `--no-opt`). |
| `bench.py` | pkforth's benchmarks (`pkforth/tests/bench/`), compiled with `--target g850` (BREAK checks included) and timed on rt850 against Forth850 running the same source. `--no-f850` times pkforth only. |
| `f850.py` | Runs Forth source in the real Forth850 on rt850 (see below). |
| `f850bisect.py` | For a fuzz program where Forth850 and pkforth disagree, finds the first token of a word where they differ: `python3 Sharp-PC-850VS/forth/f850bisect.py Sharp-PC-850VS/build/forth/fuzz/f53.fs W5`. |
| `simcheck.py [N]` | Checks pkforth's Z80 emulator against rt850's, so that pkforth's own tests on z80sim can be trusted (see below). |
| `rt850machine.py` | The module behind the others: rt850 as a "machine" for pkforth's test scripts (`pkforth/tests/machine.py`). |

## Forth850 on rt850 (`f850.py`)

Forth850 is a second reference that shares no code with pkforth.

- The first run builds the snapshot `Sharp-PC-850VS/build/forth850.ram`: the booted machine with `USER75FF`, Forth850 at 0100h, and a small loader word `RUNSRC` typed in with keys.
- For each run, the source is written into RAM at 6000h, and `RUNSRC` passes each line to `EVALUATE` under `CATCH`. Forth850's own interpreter compiles the source line by line, as if it were typed, and records the lines that raise an exception. Longer sources are loaded in chunks.
- `python3 Sharp-PC-850VS/forth/f850.py prog.fs -v` runs a file and shows the exceptions and the screen.
- `python3 Sharp-PC-850VS/forth/f850.py --suite` runs the Forth 2012 files unmodified, with the harness `tester850.fs`. `--compat` first loads `f850compat.fs`, which defines the few words pkforth has and Forth850 lacks.

The suite in Forth850, with `--compat`. Every remaining failure is one of the differences in [pkforth's chapter 6](../../pkforth/docs/06-differences-from-forth850.md):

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

`python3 Sharp-PC-850VS/forth/bench.py`, pkforth with `--target g850`:

| Benchmark | What it does | Forth850 (T-states) | pkforth (T-states) | pkforth (s at 8 MHz) | Speed-up | pkforth bytes |
|---|---|---|---|---|---|---|
| `nqueens` | all 8-queens solutions with backtracking (`examples/NQUEENS.FTH` from Forth850) | 6923319 | 1357897 | 0.170 | 5.1× | 745 |
| `sieve` | primes below 16384, byte flags | 23308193 | 3948612 | 0.494 | 5.9× | 8808 |
| `fib` | recursive `20 FIB` | 16461008 | 2265743 | 0.283 | 7.3× | 89 |
| `bubble` | bubble sort of 300 cells | 70855275 | 16082222 | 2.010 | 4.4× | 1403 |

Forth850's n-queens time on rt850, 6923319 T-states or 0.865 s, is the time its README gives for the real machine, so rt850's timing can be trusted.

## z80sim against rt850 (`simcheck.py`)

pkforth tests itself on its own small emulator, so that emulator has to be right. `simcheck.py` checks it in two ways:

1. **Instructions.** `z80xcheck.c` runs random single instructions (300000 by default) with random registers and memory, both on z80sim and on the g800 Z80 core inside rt850. It compares the registers, the documented flags, the memory and the T-states. The comment in `z80xcheck.c` lists the forms it leaves out: these are where g800 differs from a real Z80, for example RST timing, DAA's H flag, or the repeated block instructions, which g800 runs in one step. pkforth generates none of them.
2. **Programs.** pkforth's benchmarks and 40 fuzz programs are compiled with `--target g850 --no-break`: no ROM calls and no BREAK test, so the same binary runs on both. They run on z80sim and on rt850, and the results at PAD and the T-states must be the same. The one allowed difference is `ADD IX,rr`, which `CATCH` uses: g800 counts it as 10 T-states, a real Z80 as 15. So a program that uses `CATCH` takes 5 T-states more per call on z80sim.

Current result: 228364 instructions with no difference, and all 44 programs the same (4 of them with the `ADD IX` difference).
