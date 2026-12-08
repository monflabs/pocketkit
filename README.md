# PocketPlayground

Tools and documentation for programming the Sharp PC-G850VS pocket computer.

| Folder | What is in it |
|---|---|
| [`Sharp-PC-G850VS/`](Sharp-PC-G850VS/README.md) | The PC-G850VS ROM developer kit: how to call the routines of the ROM from your own Z80 machine code. A developer guide ([`Sharp-PC-G850VS/docs/`](Sharp-PC-G850VS/docs/00-introduction.md)), include files for z88dk, 193 tested example programs, and tools: `rt850`, a command-line emulator that runs the real ROM, a test runner, and build and transfer scripts. |
| [`pkforth/`](pkforth/README.md) | pkforth (Pocket Forth): a Forth850-compatible compiler that turns a Forth program into native Z80 code, for the PC-G850V(S) (`--target g850`) or a plain Z80 (`--target z80`). Its guide is in [`pkforth/docs/`](pkforth/docs/00-introduction.md). It stands alone: it tests itself on its own Z80 emulator and needs nothing from `Sharp-PC-G850VS/`. |

The dependency goes one way: [`Sharp-PC-G850VS/forth/`](Sharp-PC-G850VS/forth/README.md) uses pkforth, and tests its PC-G850VS target on the kit's emulator against the real Forth850.

## Testing

```sh
python3 check.py               # every test: pkforth on its own Z80 emulator, then the kit
                               # (examples, pkforth on rt850, comparisons with Forth850)
python3 check.py --quick       # the quick ones
python3 check.py pkforth       # pkforth only (or: kit)
```

`check.py` works the same on macOS, Linux and Windows (there, type `py` for `python3`), and needs no make and no Unix shell. `make check` and `make test` run it too. It was tested on macOS, Ubuntu 26.04 (gcc) and Windows 11 (Visual Studio 2022 Build Tools), with identical results.

What you need:
- **Python 3.**
- **A C compiler.** `check.py` uses `$CC` if set, else `cc`, `gcc`, `clang` or `cl` on the PATH. On Windows, if none is on the PATH, it finds Visual Studio's C compiler (the free Build Tools are enough), so an ordinary command prompt works.
- **z88dk**, at least its assembler `z88dk-z80asm`, in `~/tools/z88dk` (on Windows `%USERPROFILE%\tools\z88dk`), in `$Z88DK`, or on the PATH. The [releases](https://github.com/z88dk/z88dk/releases) include a Windows zip and a macOS zip. On Linux, build it from source; the assembler alone (`make -C src/z80asm`) needs only gcc and g++.
- **The network, once:** the kit downloads the PC-G850VS ROM image from the PockEmul project and checks it (`Sharp-PC-G850VS/roms/fetch.py`). The image is Sharp's firmware, so it is never part of the repository.

Everything else is in the repository: the Forth 2012 test suite files, Forth850, and the Z80 core of the g800 emulator that rt850 is built on.

Start with [`Sharp-PC-G850VS/docs/01-getting-started.md`](Sharp-PC-G850VS/docs/01-getting-started.md), which builds a first program and runs it on a real machine and on the emulators. The commands of the kit run from `Sharp-PC-G850VS/`; those of pkforth run from this folder.
