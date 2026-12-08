# PC-G850VS ROM: developer kit

How to call the routines of the Sharp PC-G850VS ROM from your own Z80 machine code, with tested examples. Part of [PocketPlayground](../README.md).

| Folder | What is in it |
|---|---|
| [`docs/`](docs/00-introduction.md) | The developer guide, one Markdown file per chapter. Start at [`docs/00-introduction.md`](docs/00-introduction.md); [`docs/01-getting-started.md`](docs/01-getting-started.md) builds and runs a first program. |
| `inc/` | Include files for z88dk-z80asm: [`g850.inc`](inc/g850.inc) (every constant: IOCS entries, RAM variables, ports, key codes, far-call vectors), [`g850mac.inc`](inc/g850mac.inc) (helper macros) and [`math.inc`](inc/math.inc) (math far-call stubs and print helpers). |
| [`examples/`](examples/README.md) | 193 small programs, one or more per topic, each tested on the emulator. [`examples/README.md`](examples/README.md) lists them by category. |
| [`tools/`](tools/README.md) | `runex.py`, which assembles and tests a program on the emulator, and `rt850/`, a command-line emulator that runs the real ROM image. |
| [`forth/`](forth/README.md) | Tests of the [pkforth](../pkforth/README.md) compiler's PC-G850VS target on rt850, and comparisons with the real Forth850 running on the same emulator: correctness, the Forth 2012 test suite and benchmarks. |
| [`roms/`](roms/README.md) | The ROM image that the emulator runs. Not included: `roms/fetch.py` downloads it from the PockEmul project and checks it (see [`roms/README.md`](roms/README.md)). |
| `build/` | Generated files: the RAM snapshots made by `tools/rt850/rtbuild.py` (or `mkboot.sh`), the assembled examples, and the output of `forth/`'s tests. It can be rebuilt at any time. |
| [`research/`](research/README.md) | How the content was made: the reverse-engineering notes, the ROM-analysis scripts, and the name tables the include file and guide are generated from. A developer does not need it. |

## Quick start

You need [z88dk](https://z88dk.org) (`z88dk-z80asm`), Python 3 and a C compiler. The Z80 core of maruhiro's g800 emulator, which rt850 is built on, is in the repository ([`tools/rt850/README.md`](tools/rt850/README.md)); to run g800 itself you need its full source. The same source builds g800 itself, an emulator with a window, which runs your programs by hand and emulates the serial transfer.

Run the commands of this kit, here and in the guide, from the `Sharp-PC-G850VS/` folder:

```sh
python3 roms/fetch.py                               # download and check the ROM image (once)
python3 tools/rt850/rtbuild.py                      # build the emulator and the RAM snapshots
python3 tools/runex.py ex_hello -v                  # assemble, run and check one example
python3 tools/runex.py                              # all of them
python3 tools/g850build.py examples/ex_hello.asm   # .bin, Intel HEX and type-in listing in build/
```

The same commands work on macOS, Linux and Windows (type `py` for `python3` on Windows). `python3 check.py` here does the first two steps and runs every test of the kit; `--quick` runs only the examples and pkforth's test files on rt850. On macOS and Linux, `make` and `./mkboot.sh` in `tools/rt850` still work.

[Getting started](docs/01-getting-started.md) takes Hello world to a real PC-G850V(S) (typed in or over a serial cable) and to the g800 and PockEmul emulators, step by step.
