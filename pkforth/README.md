# pkforth (Pocket Forth): a Forth compiler for the PC-G850VS

`pkforth` (Pocket Forth) runs on a Mac, Linux or Windows PC. It compiles a Forth program, using the words and behaviour of [Forth850](https://github.com/Robert-van-Engelen/Forth850), into a single readable Z80 assembly file. z88dk assembles that file, and the result runs as native code on the PC-G850V(S) with no Forth system in memory.

```forth
\ hello.fs
: MAIN ." HELLO, WORLD" CR 6 7 * . ;
```

```sh
pkforth/pkforth hello.fs -o build/hello.asm
python3 tools/g850build.py build/hello.asm     # -> build/hello.bin / .hex / .txt
```

Load the program at 0100h and start it with `G100` in the monitor, or with `CALL &H100` from BASIC.

## Main points

- **Native code.**
  - Subroutine-threaded code, with small words inlined.
  - The top of the data stack is kept in HL, the rest of the stack is on SP, and cells are 16 bits.
  - A virtual-stack code generator keeps intermediate values in registers or as constants.
  - The generated code is meant to read like hand-written assembler. Each line of Forth source appears as a comment above its code. With `--comments code`, the exact Forth words also appear above each piece of code they generate.
- **Only what is used.**
  - The compiler starts from the entry word and emits only the words, data and runtime routines that can be reached from it.
  - `: MAIN ." HELLO" ;` assembles to 214 bytes, start-up code included.
- **Forth850 behaviour.**
  - Same number syntax, 16-bit arithmetic, `/` rounding toward zero, and the same error codes for CATCH/THROW.
  - EMIT behaves like Forth850's terminal: the cursor, wrapping, scrolling and control codes are the same.
  - BREAK raises THROW -28.
- **Code outside definitions runs at compile time.**
  - It runs in a Forth evaluator built into the compiler.
  - `CONSTANT`s, tables built with `CREATE ,` and `ALLOT`, `DOES>` and your own `IMMEDIATE` words all work.
  - The program itself starts at an entry word: `MAIN` by default.
- **Portable.**
  - Plain C99 with only the standard library, no dependencies.
  - The code is split into a front end, a target-independent analyser and optimiser, and a Z80 back end, so other processors can be added later.

The full guide is in `docs/`, one file per chapter; start with [the introduction and contents](docs/00-introduction.md). It covers how to use the compiler, the runtime model, the word list, the differences from Forth850, every optimisation, and testing.

## Building

```sh
make -C pkforth          # builds pkforth/pkforth
```

Any C99 compiler works, for example `cc` or `gcc` on macOS and Linux, or MinGW and MSVC on Windows.
- The Makefile first builds `tools/embed`, which turns `rt/z80/*.asm`, `rt/g850/*.asm` and `lib/prelude.fs` into `src/embedded.c`. That way `pkforth` is a single file with nothing to install.
- Without make, run these three commands in `pkforth/`:
  ```sh
  cc -std=c99 -O2 -o tools/embed tools/embed.c
  tools/embed src/embedded.c -a z80_rt_modules rt/z80/*.asm -a g850_rt_modules rt/g850/*.asm -a forth_lib_files lib/prelude.fs
  cc -std=c99 -O2 -Isrc -o pkforth src/*.c src/*/*.c
  ```

To assemble the output you need z88dk's `z88dk-z80asm` and the repository's `inc/` folder (see [Getting started](../docs/01-getting-started.md)).

## Status

| Part | State |
|---|---|
| Core language: stack, arithmetic, double cells, logic, memory, control structures, defining words, strings, CATCH/THROW, DEFER, CREATE/DOES>, compile-time evaluator | Done, tested on rt850 |
| Optimiser: inlining, constant folding, compile-time execution of pure words, virtual stack, registers kept across branches and loops, compare-and-branch, byte tests after `C@`, loop index or count in BC, `>R` in BC, word classes, tail calls, asm peephole | Done, checked with a differential fuzzer |
| Keyboard and sound: `KEY` `KEY?` `GETKEY` `INKEY` `KEY-CLEAR` `BEEP`, plus `TMP` `UMD*` `MD*` | Not yet. Their names are reserved and rejected in compiled code |
| String and extra words: `COMPARE` `SEARCH` `/STRING` `-TRAILING` `>NUMBER` `ROLL` `2ROT` `M*/` `DMAX` … | Done, checked with the Forth 2012 test suite |
| `ACCEPT` `EDIT` `DRAW` `VIEW` `REVERSE` | Not yet |
| Floating point (a port of Forth850's `mathr.asm`) | Planned |
| Comparison with Forth850 itself running on rt850 | Planned |

## Layout

```
pkforth/
  README.md           this file
  docs/*.md           the compiler guide, one file per chapter (00-introduction.md has the contents)
  Makefile
  src/
    main.c            command line
    util.c/.h         buffers, vectors, diagnostics
    ir/               IR definition, the primitive table (prims.h)
    front/            lexer, compiler (dictionary, control flow, defining words), compile-time evaluator
    analyze/          call graph, reachability, recursion; target-independent optimiser
    z80/z80_gen.c     Z80 back end: virtual stack, instruction selection, asm peephole, runtime linking
    target.h          the interface between the analyser and a back end
    platform.c/.h     the machines (--target): start and exit code, BREAK test, buffers, runtime folder
  rt/z80/*.asm        generic Z80 runtime modules, each included only if it is used
  rt/g850/*.asm       PC-G850 runtime modules (EMIT through the ROM, the BREAK handler)
  lib/prelude.fs      Forth850 words that are written in Forth (. U. .R <# # #S #> SPACES ...)
  tools/embed.c       build-time tool that embeds rt/ and lib/ in the binary
  tests/              *.fs tests run on rt850, run_tests.py, fuzz.py, suite.py (Forth 2012 test suite),
                      f850.py (the real Forth850 on rt850, as a reference),
                      bench.py and bench/ (benchmarks against Forth850)
```

## Tests

```sh
python3 pkforth/tests/run_tests.py        # compile every tests/*.fs, run it on rt850, check the screen
python3 pkforth/tests/fuzz.py 300 1       # 300 random programs: compiler evaluator vs. Z80 code on rt850
python3 pkforth/tests/suite.py            # Forth 2012 test suite (core, core ext, double, exception, string)
python3 pkforth/tests/fuzz.py 300 1 --f850   # the same random programs also in the real Forth850
python3 pkforth/tests/f850.py --suite     # the Forth 2012 files in Forth850, for comparison
python3 pkforth/tests/bench.py            # benchmarks (n-queens, sieve, fib, bubble sort): pkforth vs. Forth850
```

All three need z88dk and the rt850 snapshot `build/user.ram` (see `tools/README.md`). `suite.py` also needs a checkout of
[forth2012-test-suite](https://github.com/gerryjackson/forth2012-test-suite) in `build/pkforth/ext/` (see [docs/10-testing.md](docs/10-testing.md)).
`f850.py` needs `forth850-full.bin` in `build/pkforth/ext/forth850/` (download commands in [docs/10-testing.md](docs/10-testing.md)).
On the files it runs, all 1137 tests converted to Z80 code pass, plus 171 run at compile time.

## Licence and attribution

Some files are ported from Forth850 v1.4 by Robert van Engelen:
- `rt/g850/emit.asm`: EMIT and its cursor, wrap and scroll logic.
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
