# 9.3 PC-G850VS performance

How fast pkforth's programs run on the PC-G850VS, and how much memory they take, compared with Forth850 on the same machine, and with pkforth's options `--size` and `--no-opt`.

## 9.3.1 How it is measured

- **The machine.** rt850, the PC-G850VS emulator of the kit (`Sharp-PC-G850VS/`), which counts the Z80's T-states. Forth850's n-queens takes 6,923,319 T-states on it, 0.865 s at 8 MHz; the README of Forth850's project on GitHub gives a time for the real machine to compare with (that README is not in this repository, so the comparison was not checked again here).
- **The programs.** pkforth's four benchmarks, `pkforth/tests/bench/*.fs`. The same source runs in both systems: each defines `BENCH ( -- n )`, and both must print the expected n.

  | Benchmark | What it does |
  |---|---|
  | `bubble` | bubble sort of 300 cells, then a checksum: nested `DO` loops over a table, `@` and `!`, signed compares |
  | `fib` | recursive `20 FIB`: calls and returns |
  | `nqueens` | all solutions of the 8 queens with backtracking (Forth850's own `NQUEENS.FTH`): `VALUE`s, byte arrays, `BEGIN` loops |
  | `sieve` | primes below 16384 with 8190 byte flags: `FILL`, `C@` `C!`, `BEGIN` loops |

- **Time** is the T-states of one `BENCH`: a run that calls it minus a run that does not, so loading, start-up and printing are not counted. Seconds are at 8 MHz.
- **pkforth** compiles with `--target g850`, so the BREAK checks are included, and runs from the USER area.
- **Memory.** For Forth850, the dictionary space the source takes (`HERE` after loading it, minus `HERE` with an empty source), and the same plus Forth850 itself (its 11,289-byte system image), which must be in memory to run it. For pkforth, the program file (code, data and the runtime routines it uses), and the USER area it needs: the file, the data stack (`--dstack`, 256 bytes) and, when the program has a memory return stack, `--rstack` (128 bytes).

`python3 Sharp-PC-G850VS/forth/perf.py` measures everything again and prints the tables below, in a few seconds (`perf.py nqueens fib` measures some of them). The tables were measured again with it for this version of the page; the two lists of figures marked "when it was added" are history and cannot be measured again.

## 9.3.2 Time

| Benchmark | Forth850 | pkforth | pkforth `--size` | pkforth `--no-opt` |
|---|---|---|---|---|
| `bubble` | 70,855,275 T (8.857 s) | 14,122,128 T (1.765 s), **5.0×** | 15,383,070 T (1.923 s), 4.6× | 14,158,728 T (1.770 s), 5.0× |
| `fib` | 16,461,008 T (2.058 s) | 2,265,743 T (0.283 s), **7.3×** | 2,265,743 T (0.283 s), 7.3× | 2,265,782 T (0.283 s), 7.3× |
| `nqueens` | 6,923,319 T (0.865 s) | 1,282,814 T (0.160 s), **5.4×** | 1,279,258 T (0.160 s), 5.4× | 1,283,001 T (0.160 s), 5.4× |
| `sieve` | 23,308,193 T (2.914 s) | 3,948,612 T (0.494 s), **5.9×** | 4,001,709 T (0.500 s), 5.8× | 3,948,691 T (0.494 s), 5.9× |

pkforth is **5.0 to 7.3 times faster** than Forth850. Where the time goes:

- **`fib`** gains most (7.3×): `FIB` is a recursive word of class keep ([11.1](../11-z80-optimisations.md#111-word-classes)), so a call is a plain `call` and `ret`, with no frame and no return stack, and `DUP 2 < IF EXIT THEN` is a signed compare of HL and one conditional `ret m`.
- **`sieve`** (5.9×) spends its time in a `DO` loop over the flags, whose index stays in BC, and in the inner `BEGIN ... WHILE ... REPEAT` loop that crosses out multiples, whose two values stay in registers ([11.5](../11-z80-optimisations.md#115-registers-across-branches-and-loops)). Its `DO` loop does not run on the address, because it also uses `I` as a number (`I 2* 3 +`).
- **`nqueens`** (5.4×) works on `VALUE`s and a byte array, which live in memory on both sides; pkforth's gain is in the compares, the branches and `+TO`, and in not reloading a `VALUE` that a register still holds ([11.10](../11-z80-optimisations.md#1110-assembly-peephole)): 1,357,897 T-states before that pass, 1,308,591 after (−3.6 %), when it was added. Its `0= SWAP ABS XX YY - = OR IF` jumps on the flags of its second condition ([11.4](../11-z80-optimisations.md#114-compare-and-branch)): 1,282,814 T-states, −2.0 %, when that was added.
- **`bubble`** (5.0×) is the case of [11.6](../11-z80-optimisations.md#116-loops-and-the-return-stack): its inner loop runs on the address of the table (strength reduction), with `ROT` compiled without BC so that the index can stay in BC.

**`--size`** costs nothing on `fib` (`nqueens` is even 0.3 % faster) and 1.3 % on `sieve` (its `jr` are 2 T-states slower when taken). On `bubble` it costs 8.9 %: its inner loop has a variable count (`N I - 0 DO`), so `--size` does not compile it twice, and it runs on the index.

**`--no-opt`** (no inlining, folding or IR rewriting; the back end is unchanged) is within 0.3 % of the default here. These four programs spend their time in one or two words, whose code the back end alone already makes good; the IR optimiser matters more for programs built from many small words, where inlining removes the calls and lets constants fold through them ([chapter 10](../10-optimisations.md)).

**The optimisations on `bubble`**, measured as they were added (history: the earlier versions are not kept):

| pkforth version | T-states | Speed-up over Forth850 |
|---|---|---|
| before | 16,082,222 | 4.4× |
| `ROT` and `-ROT` without BC, so that the inner loop keeps its index in BC | 15,281,637 | 4.6× |
| and the loop on the address, with the test of the count ([11.6](../11-z80-optimisations.md#116-loops-and-the-return-stack)) | 14,156,333 | 5.0× |
| and no reloads of what a register holds ([11.10](../11-z80-optimisations.md#1110-assembly-peephole)) | 14,153,333 | 5.0× |
| and the later back-end changes: multiplication by a constant, more loops with their index in BC ([11.3](../11-z80-optimisations.md#113-virtual-stack), [11.6](../11-z80-optimisations.md#116-loops-and-the-return-stack)) | 14,122,128 | 5.0× |

## 9.3.3 Memory

| Benchmark | Forth850: dictionary | Forth850: with its system | pkforth: file / USER area | `--size`: file / USER area | `--no-opt`: file / USER area |
|---|---|---|---|---|---|
| `bubble` | 859 | 12,148 | 1,413 / 1,797 | 1,303 / 1,687 | 1,502 / 1,886 |
| `fib` | 62 | 11,351 | 89 / 473 | 89 / 473 | 96 / 480 |
| `nqueens` | 312 | 11,601 | 690 / 1,074 | 684 / 1,068 | 728 / 1,112 |
| `sieve` | 8,308 | 19,597 | 8,766 / 9,150 | 8,763 / 9,147 | 8,783 / 9,167 |

All sizes are in bytes. Some points to read it correctly:

- **To run, Forth850 needs its whole system** in memory, 11,289 bytes, whatever the program. A pkforth program needs nothing else: its file and its stacks. So a pkforth program takes **2.1 to 24 times less memory** than Forth850 with the same program: `fib` 473 bytes of USER area against 11,351, `bubble` 1,797 against 12,148, and `sieve`, whose 8 KB table weighs the same on both sides, 9,150 against 19,597. With the 32 KB of the PC-G850VS shared with BASIC and the files, this is often what matters most.
- **The program alone is larger in pkforth.** Forth850's compiled code is a list of 2-byte addresses of its words, which is very compact; pkforth's is Z80 code, plus the runtime routines the program uses. `bubble` takes 859 bytes of dictionary in Forth850 and a 1,413-byte file in pkforth, which includes its 600-byte table and the runtime routines it uses: the terminal `EMIT`, multiplication, the division behind `.`, and `CATCH`/`THROW` with the uncaught-error message.
- **Data** costs the same on both sides: most of `sieve` is its 8,190-byte flag table.
- **`--size`** saves 110 bytes on `bubble` (7.8 %), the second copy of its inner loop, and a few bytes elsewhere (`jr` instead of `jp`).
- **`--no-opt`** makes the files 0.2 to 8 % larger (`fib` 7.9 %, `bubble` 6.3 %, `nqueens` 5.5 %, `sieve` 0.2 %): without inlining, every small word keeps its own entry and exit code.
- **The stacks.** pkforth's data stack has a fixed size (`--dstack`, 256 bytes by default); the memory return stack (`--rstack`, 128 bytes) is there when the program needs one, which is the case of all four here (`fib` for its recursion, the others for the `CATCH` frame of the uncaught-error handler). Both can be made smaller when a program is known to need less. Forth850's stacks are inside its own memory and are not counted here.

The USER area to reserve on the machine is the file plus the stacks, rounded up to the end of a page ([9.1](g850.md#running-a-program)): for `bubble`, 0100h + 1,797 bytes ends at 0804h, so `USER08FF`.

## 9.3.4 On z80sim

pkforth's own benchmark script, `python3 pkforth/tests/bench.py`, runs the same programs with `--target z80` on z80sim. The times are lower and the files smaller than on the PC-G850VS: that target has no BREAK checks, and its `EMIT` is one `out` instruction instead of the terminal code that calls the ROM ([9](../09-platforms.md#what-differs-between-platforms)). For example `bubble` takes 12,978,391 T-states and 968 bytes on z80sim, against 14,122,128 and 1,413 on the PC-G850VS.
