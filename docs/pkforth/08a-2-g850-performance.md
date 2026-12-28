# 8.a-2 PC-G850V/VS performance

How fast pkforth's programs run on the PC-G850V and PC-G850VS, and how much memory they take, compared with Forth850 on the same machine, and with pkforth's options `--size` and `--no-opt`. [8.a-2.5](#8a-25-the-sieve-integers-floats-basics-numbers-and-basic) compares the same program in the machine's own BASIC and in pkforth with three kinds of numbers: BASIC's decimal numbers, floats and integers, and [8.a-2.6](#8a-26-basics-numbers-word-by-word) gives the time of each word of BASIC's numbers.

## 8.a-2.1 How it is measured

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

## 8.a-2.2 Time

| Benchmark | Forth850 | pkforth | pkforth `--size` | pkforth `--no-opt` |
|---|---|---|---|---|
| `bubble` | 70,855,275 T (8.857 s) | 14,113,158 T (1.764 s), **5.0×** | 15,383,070 T (1.923 s), 4.6× | 14,149,758 T (1.769 s), 5.0× |
| `fib` | 16,461,008 T (2.058 s) | 2,178,183 T (0.272 s), **7.6×** | 2,178,183 T (0.272 s), 7.6× | 2,178,222 T (0.272 s), 7.6× |
| `nqueens` | 6,923,319 T (0.865 s) | 1,276,104 T (0.160 s), **5.4×** | 1,270,574 T (0.159 s), 5.4× | 1,283,001 T (0.160 s), 5.4× |
| `sieve` | 23,308,193 T (2.914 s) | 3,817,642 T (0.477 s), **6.1×** | 3,844,545 T (0.481 s), 6.1× | 3,948,691 T (0.494 s), 5.9× |

pkforth is **5.0 to 7.6 times faster** than Forth850. Where the time goes:

- **`fib`** gains most (7.6×): `FIB` is a recursive word of class keep ([10.a.1](10a-z80.md#10a1-words-and-their-class)), so a call is a plain `call` and `ret`, with no frame and no return stack, and `DUP 2 < IF EXIT THEN` is a signed compare of HL and one conditional `ret m`.
- **`sieve`** (6.1×) spends its time in a `DO` loop over the flags, whose index stays in BC, and in the inner `BEGIN ... WHILE ... REPEAT` loop that crosses out multiples, whose two values stay in registers and whose test is at its end, for one jump a turn ([10.4](10-processor-optimisations.md#104-registers-at-labels)): without that, 3,948,612 T-states. Its `DO` loop does not run on the address, because it also uses `I` as a number (`I 2* 3 +`).
- **`nqueens`** (5.4×) works on `VALUE`s and a byte array, which live in memory on both sides; pkforth's gain is in the compares, the branches and `+TO`, and in not reloading a `VALUE` that a register still holds ([10.a.4](10a-z80.md#10a4-labels-and-the-peephole-pass)): 1,357,897 T-states before that pass, 1,308,591 after (−3.6 %), when it was added. Its `0= SWAP ABS XX YY - = OR IF` jumps on the flags of its second condition ([10.a.2](10a-z80.md#10a2-the-primitives)): 1,282,814 T-states, −2.0 %, when that was added.
- **`bubble`** (5.0×) is the case of [10.a.3](10a-z80.md#10a3-loops): its inner loop runs on the address of the table (strength reduction), with `ROT` compiled without BC so that the index can stay in BC.

**`--size`** costs nothing on `fib` (`nqueens` is even 0.4 % faster) and 0.7 % on `sieve` (its `jr` are 2 T-states slower when taken). On `bubble` it costs 9.0 %: its inner loop has a variable count (`N I - 0 DO`), so `--size` does not compile it twice, and it runs on the index.

**`--no-opt`** (no inlining, folding or IR rewriting; the back end is unchanged) is within 0.6 % of the default here, but for `sieve` (3.4 % slower), whose loop's test it leaves at the start. These four programs spend their time in one or two words, whose code the back end alone already makes good; the IR optimiser matters more for programs built from many small words, where inlining removes the calls and lets constants fold through them ([chapter 9](09-optimisations.md)).

**The optimisations on `bubble`**, measured as they were added (history: the earlier versions are not kept):

| pkforth version | T-states | Speed-up over Forth850 |
|---|---|---|
| before | 16,082,222 | 4.4× |
| `ROT` and `-ROT` without BC, so that the inner loop keeps its index in BC | 15,281,637 | 4.6× |
| and the loop on the address, with the test of the count ([10.a.3](10a-z80.md#10a3-loops)) | 14,156,333 | 5.0× |
| and no reloads of what a register holds ([10.a.4](10a-z80.md#10a4-labels-and-the-peephole-pass)) | 14,153,333 | 5.0× |
| and the later back-end changes: multiplication by a constant, more loops with their index in BC ([10.2](10-processor-optimisations.md#102-the-virtual-stack), [10.a.3](10a-z80.md#10a3-loops)) | 14,122,128 | 5.0× |

## 8.a-2.3 Memory

| Benchmark | Forth850: dictionary | Forth850: with its system | pkforth: file / USER area | `--size`: file / USER area | `--no-opt`: file / USER area |
|---|---|---|---|---|---|
| `bubble` | 859 | 12,148 | 1,410 / 1,794 | 1,303 / 1,687 | 1,499 / 1,883 |
| `fib` | 62 | 11,351 | 87 / 471 | 87 / 471 | 94 / 478 |
| `nqueens` | 312 | 11,601 | 690 / 1,074 | 684 / 1,068 | 728 / 1,112 |
| `sieve` | 8,308 | 19,597 | 8,766 / 9,150 | 8,763 / 9,147 | 8,783 / 9,167 |

All sizes are in bytes. Some points to read it correctly:

- **To run, Forth850 needs its whole system** in memory, 11,289 bytes, whatever the program. A pkforth program needs nothing else: its file and its stacks. So a pkforth program takes **2.1 to 24 times less memory** than Forth850 with the same program: `fib` 471 bytes of USER area against 11,351, `bubble` 1,794 against 12,148, and `sieve`, whose 8 KB table weighs the same on both sides, 9,150 against 19,597. With the machine's 32 KB shared with BASIC and the files, this is often what matters most.
- **The program alone is larger in pkforth.** Forth850's compiled code is a list of 2-byte addresses of its words, which is very compact; pkforth's is Z80 code, plus the runtime routines the program uses. `bubble` takes 859 bytes of dictionary in Forth850 and a 1,410-byte file in pkforth, which includes its 600-byte table and the runtime routines it uses: the terminal `EMIT`, multiplication, the division behind `.`, and `CATCH`/`THROW` with the uncaught-error message.
- **Data** costs the same on both sides: most of `sieve` is its 8,190-byte flag table.
- **`--size`** saves 107 bytes on `bubble` (7.6 %), the second copy of its inner loop, and a few bytes elsewhere (`jr` instead of `jp`).
- **`--no-opt`** makes the files 0.2 to 8 % larger (`fib` 8.0 %, `bubble` 6.3 %, `nqueens` 5.5 %, `sieve` 0.2 %): without inlining, every small word keeps its own entry and exit code.
- **The stacks.** pkforth's data stack has a fixed size (`--dstack`, 256 bytes by default); the memory return stack (`--rstack`, 128 bytes) is there when the program needs one, which is the case of all four here (`fib` for its recursion, the others for the `CATCH` frame of the uncaught-error handler). Both can be made smaller when a program is known to need less. Forth850's stacks are inside its own memory and are not counted here.

The USER area to reserve on the machine is the file plus the stacks, rounded up to the end of a page ([8.a.2](08a-g850.md#8a2-running-a-program)): for `bubble`, 0100h + 1,794 bytes ends at 0801h, so `USER08FF`.

## 8.a-2.4 On z80sim

pkforth's own benchmark script, `python3 pkforth/tests/bench.py`, runs the same programs with `--target z80` on z80sim. The times are lower and the files smaller than on the PC-G850V/VS: that target has no BREAK checks, and its `EMIT` is one `out` instruction instead of the terminal code that calls the ROM ([8.1](08-platforms.md#81-what-differs-between-platforms)). For example `bubble` takes 12,969,421 T-states and 965 bytes on z80sim, against 14,113,158 and 1,410 on the PC-G850V/VS.

## 8.a-2.5 The sieve: integers, floats, BASIC's numbers, and BASIC

The kit has the same program four times, to compare what the language and the kind of number cost on the machine. Each finds the primes below 1000 by the sieve of Eratosthenes, line for line the same way:
- a table of 1000 flags, cleared;
- for I from 2 to 31 (the square root of 1000), if I is not crossed out, cross out I×I, I×I+I… up to 999;
- count the numbers not crossed out, and keep the last one.

All four show the same screens: a title, `MULTIPLES OF n` while they cross out, `COUNTING THEM...`, then `168 PRIMES BELOW 1000` and `THE LARGEST: 997`, which each one's test checks.

| Program | Language | Its numbers | Its flags |
|---|---|---|---|
| [`basic/sieve.bas`](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/examples/basic/sieve.bas) | BASIC, interpreted by the ROM | BASIC's: 10-digit decimal (BCD), 8 bytes | the array `F(9,99)`, 8 bytes each |
| [`forth/sieve-b.fs`](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/examples/forth/sieve-b.fs) | pkforth | BASIC's, in BASIC's variables, by the ROM's arithmetic (`--float bcd`: `F+`, `F*`…) | the same array `F(9,99)` |
| [`forth/sieve-f.fs`](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/examples/forth/sieve-f.fs) | pkforth | floats: IEEE single precision, 4 bytes ([5.12](05-words.md#512-floating-point)) | a table of 1000 floats |
| [`forth/sieve.fs`](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/examples/forth/sieve.fs) | pkforth | 16-bit integers | a table of 1000 bytes |

`sieve-b.fs` is `sieve.bas` compiled: the same numbers, the same variables, the same array, the same ROM arithmetic, but no interpreter reading the lines. Its flags are in 10 rows of 100, `F(J/100, J MOD 100)`, as in `sieve.bas`, because an index of a BASIC array goes up to 255; both divide by 100 for each flag they read or cross out. The two other Forth versions have a flat table. The machine's BASIC has no integer type, so it cannot take the place of `sieve.fs`.

**How it is measured.** rt850 with the real ROM, as in [8.a-2.1](#8a-21-how-it-is-measured). `pocket test -v` prints the T-states of a whole run: for BASIC, from `RUN` to the end of the program; for pkforth, from `G100` to the return to the monitor. The second column runs the same programs with their screen output taken out (`PRINT`, `LOCATE` and `CLS`, `PAGE`, `AT-XY` and the printing words), for the time of the sieve alone; those copies are not kept in the repository.

| Program | The whole program | The sieve alone, nothing on the screen | Faster than BASIC (sieve alone) |
|---|---|---|---|
| `sieve.bas`, BASIC | 245,104,027 T (30.64 s) | 243,557,838 T (30.44 s) | 1× |
| `sieve-b.fs`, BASIC's numbers | 138,397,154 T (17.30 s) | 137,371,261 T (17.17 s) | **1.8×** |
| `sieve-f.fs`, floats | 8,905,073 T (1.113 s) | 7,966,117 T (0.996 s) | **31×** |
| `sieve.fs`, integers | 1,483,759 T (0.185 s) | 552,913 T (0.069 s) | **440×** |

What each step costs, from the sieve-alone times:
- **The interpreter: 44 % of BASIC's time.** `sieve.bas` and `sieve-b.fs` do the same arithmetic on the same variables; the 13.3 s between them is the ROM reading each line again each time it runs it: its keywords, its expressions, its line numbers for `NEXT`.
- **BASIC's decimal numbers: 17 times slower than floats.** `sieve-b.fs` takes 17.2 s where `sieve-f.fs` takes 1.0 s. Each float word copies its numbers to the ROM's registers and back and calls the ROM's 10-digit BCD arithmetic ([8.a-1.10](08a-1-g850-words.md#8a-110-basics-numbers)); the variables `I`, `J`… are a copy of 8 bytes from a fixed address, but each read or write of `F(,)` finds the array in BASIC's table by its name, and the flags pay BASIC's row and column. That last part cannot be avoided with BASIC's numbers: BASIC's variables and arrays are the only place to keep them.
- **Floats: 14 times slower than integers.** `sieve-f.fs` takes 1.0 s, `sieve.fs` 0.069 s. A float add or compare is a call to the float library, on 4 bytes, where an integer one is a few Z80 instructions on a register; and the loops are `BEGIN … WHILE … REPEAT` on float variables in memory, where `sieve.fs`'s `DO` loop keeps its integer index in a register.
- **The screen** costs about the same in all four, 0.1 to 0.2 s for these few lines, because all of them call the ROM's routines to print. In `sieve.fs` that is 63 % of the run: a program that prints a lot gains less than its computation does.

**Memory.**

| Program | Program | Data | To reserve |
|---|---|---|---|
| `sieve.bas` | 404 bytes | the array: 8,007 bytes (7 for its name, 8 per element: the PC-G850VS manual, 5.2.4) | nothing: BASIC is in ROM; about 8.4 KB of BASIC's memory |
| `sieve-b.fs` | 3,431-byte file, with the 1 KB ring of `STR$` | the same array, in BASIC's memory above the USER area | `USER10FF` (4 KB), plus the 8 KB array |
| `sieve-f.fs` | 6,918-byte file, with its table of 1000 floats (4,000 bytes) | in the file | `USER1EFF` (7.7 KB) |
| `sieve.fs` | 2,269-byte file, with its table of 1000 bytes | in the file | `USER0BFF` (2.8 KB) |

The USER areas include pkforth's stacks ([8.a-2.3](#8a-23-memory)). `sieve-b.fs` clears BASIC's variables and arrays when it starts (`BCLEAR`, as `RUN` does), then creates `F(,)` with `DIM`.

To measure them again, in a project: `pocket examples add sieve sieve-f sieve-b` (the first copies `sieve.fs` and `sieve.bas`), then `pocket test -v examples/sieve.bas examples/sieve-b.fs examples/sieve-f.fs examples/sieve.fs`.

## 8.a-2.6 BASIC's numbers, word by word

Each word of BASIC's numbers ([8.a-1.10](08a-1-g850-words.md#8a-110-basics-numbers)) copies its numbers between the float stack and the ROM's work registers, then calls the ROM, and the ROM's decimal arithmetic takes most of the time. T-states on rt850 (at 8 MHz, 8,000 is 1 ms), measured with several numbers of up to 10 digits, each as the difference between a program with the word and the same program without it; the time depends on the digits:

| Word | T-states | Note |
|---|---|---|
| a literal, `B@ A` | 290–310 | a copy of 8 bytes |
| `B@ AB` | 1,200 | found in BASIC's table by its name |
| `FDROP` | 100 | |
| `F+` `F-` | 4,700–9,000 | |
| `F*` | 10,000–24,000 | |
| `F/` | 26,000–37,000 | |
| `FSQRT` | 31,000–53,000 | |
| `FSIN` | 236,000–283,000 | |
| `F<` and the other comparisons | 620 | pkforth's own code, not the ROM's |
| `S>F` | 600–2,300 | pkforth's own code, not the ROM's |
| `F>S` | 5,400 | for 1234.5 |
| `STR$` | 14,100 | for 1.234567891 |
| `F.` | 73,000 | for 1.234567891, with the printing |

IEEE floats (`--float f32`) are faster (`F+` takes about 750 T-states, `F*` about 2,000), but they are binary, with 7 digits.
