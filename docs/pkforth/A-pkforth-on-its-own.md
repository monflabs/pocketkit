# Appendix A. pkforth on its own

The [`pocket` command](01-quick-start.md) is the way to use pkforth. This appendix is for the other cases:
- **contributors** to pkforth or to the PC-G850VS kit, who build and test them in this repository;
- **embedders**, who call pkforth from another toolchain or build system.

## A.1 Building pkforth

You need Python 3 and a C compiler (and a C++ compiler for lh5801sim); pkforth assembles its programs itself. The PC-G850VS kit's tools use z88dk's assembler `z88dk-z80asm` for assembly sources, and pkforth's tests use it to check pkforth's Z80 and eZ80 output (the [root README](https://github.com/monflabs/pocketkit/blob/main/README.md#testing) says where to get it). The commands below run from the repository root.

```sh
python3 pkforth/build.py        # pkforth/pkforth and the simulators in pkforth/tools/, on any system
```

`build.py` finds a C compiler on macOS, Linux and Windows, and builds the compiler and pkforth's simulators, `z80sim`, `ez80sim`, `m68ksim`, `lh5801sim`, `m6502sim`, `i86sim`, `z1sim`, `hd61700sim` and `vxsim` ([8.4](08-platforms.md#84-simulators)). `make -C pkforth` builds the compiler alone, and `make -C pkforth tools/z80sim` one simulator; [chapter 11](11-inside-the-compiler.md) has the details. pkforth is one program with no files beside it: its runtime and prelude are compiled in.

## A.2 A program on a plain Z80

The program of the [quick start](01-quick-start.md#12-a-program), compiled for a plain Z80, assembled, and run on pkforth's own Z80 emulator ([8.b](08b-z80.md)):

```sh
pkforth/pkforth --target z80 squares.fs -o squares.bin
pkforth/tools/z80sim squares.bin
```

`z80sim` prints what the program prints, then, on stderr, how long it ran:

```text
1 4 9 16 25 36 49 64 81
SUM 285 z80sim: returned states=72096
```

## A.3 For the PC-G850VS, with the kit's tools

The kit in `Sharp-PC-G850VS/` has Python tools that do what `pocket build` and `pocket test` do ([the kit's tools](../g850/tools.md)):

```sh
python3 Sharp-PC-G850VS/tools/g850build.py squares.fs   # Sharp-PC-G850VS/build/squares.bin, .hex, .txt
```

It compiles the file with pkforth (`--target g850`; more pkforth options can follow the file name) and assembles it. It prints the same as `pocket build`, with its files in `Sharp-PC-G850VS/build/`; the assembly is `Sharp-PC-G850VS/build/squares.asm`. This version is larger than the 436 bytes of the z80 one: `EMIT` is Forth850's terminal output, and the loop has a BREAK check, which brings in `THROW` and the error message.

`python3 tools/g850test.py squares.fs -v`, run from `Sharp-PC-G850VS/`, tests it on rt850 as `pocket test` does ([chapter 7](07-testing-programs.md)).

## A.4 Calling pkforth from another toolchain

What a build system needs to know:
- **Input and output.** pkforth reads one source file, and the files it `INCLUDE`s, and writes one file: the assembly (`-o prog.asm`), the raw binary for `--org` (`-o prog.bin`), a calculator's program file (`.8xp`, `.9xz`), or a Commodore program file (`.prg`). The assembly includes nothing: the runtime routines the program uses are copied into it ([3.4](03-how-a-program-is-compiled.md#34-reading-the-output)), and it is in the processor's own syntax, for other assemblers too ([chapter 13](13-the-assembler.md)).
- **The command line** is in [chapter 2](02-command-line.md): options, errors as `file:line:col: error: ...` on stderr, and the exit status (0, 1 for a compile error, 2 for a usage error).
- **Memory.** Where the program's stacks and buffers go depends on the platform: each page of [chapter 8](08-platforms.md) has its memory map. On the Z80 platforms, the stacks follow the code, so the program needs room after it.
- **Another machine**, on any of its processors, is a new platform: [chapter 8](08-platforms.md#85-adding-a-platform).
- **A binary.** `pocket pkforth -- ARGS` runs the prebuilt pkforth that `pocket` installs. pkforth's own release packages, made by `release.py`, hold the program alone with its guide ([RELEASING.md](https://github.com/monflabs/pocketkit/blob/main/pkforth/RELEASING.md)).
