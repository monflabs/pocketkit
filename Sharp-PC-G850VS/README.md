# PC-G850VS ROM: developer kit

How to call the routines of the Sharp PC-G850VS ROM from your own Z80 machine code, with tested examples. Part of [pocketkit](../README.md).

| Folder | What is in it |
|---|---|
| [`../docs/g850/`](../docs/g850/00-introduction.md) | The developer guide, one Markdown file per chapter, in the repository's documentation folder and on the [documentation site](https://monflabs.github.io/pocketkit/). Start at [`00-introduction.md`](../docs/g850/00-introduction.md); [`01-running-programs.md`](../docs/g850/01-running-programs.md) loads and runs a program on the machine, and [`tools.md`](../docs/g850/tools.md) covers the kit's tools. |
| `inc/` | Include files for z88dk-z80asm: [`g850.inc`](inc/g850.inc) (every constant: IOCS entries, RAM variables, ports, key codes, far-call vectors), [`g850mac.inc`](inc/g850mac.inc) (helper macros, documented in [`macros.md`](../docs/g850/macros.md)) and [`math.inc`](inc/math.inc) (math far-call stubs and print helpers). |
| [`examples/`](examples/README.md) | Programs, each tested on the emulator: in [`asm/`](examples/asm/README.md), 214 small Z80 programs, one or more per topic of the guide, listed by category; in [`forth/`](examples/forth/README.md), 14 applications written in Forth with pkforth (statistics, a loan table, a fuel logbook in a file, graphs, the Game of Life…); in [`basic/`](examples/basic/README.md), 17 BASIC programs (11 of them written for the kit, 6 by other authors under open licences: games, puzzles, maths and graphics). |
| [`tools/`](tools/README.md) | `g850test.py`, which builds a program and tests it on the emulator; `g850build.py`, which makes the files for a machine; `play.py`, which opens a program in g800; `sendhex.py`, which sends it over a serial cable; `runex.py`, which tests the assembly examples; and `rt850/`, a command-line emulator that runs the real ROM image. |
| [`forth/`](forth/README.md) | Tests of the [pkforth](../pkforth/README.md) compiler's PC-G850VS target on rt850, and comparisons with the real Forth850 running on the same emulator: correctness, the Forth 2012 test suite and benchmarks. |
| [`skills/`](AGENTS.md) | Instructions for AI agents, one skill per language: [assembly](skills/g850-assembly/SKILL.md) and [pkforth](skills/g850-pkforth/SKILL.md). [`AGENTS.md`](AGENTS.md) points to them. |
| [`roms/`](roms/README.md) | The ROM image that the emulator runs. Not included: `roms/fetch.py` downloads it from the PockEmul project and checks it (see [`roms/README.md`](roms/README.md)). |
| `build/` | Generated files: the RAM snapshots made by `tools/rt850/rtbuild.py` (or `mkboot.sh`), the assembled examples, and the output of `forth/`'s tests. It can be rebuilt at any time. |
| [`research/`](research/README.md) | How the content was made: the reverse-engineering notes, the ROM-analysis scripts, and the name tables the include file and guide are generated from. A developer does not need it. |

## Quick start

For a project of your own, the [`pocket` command](../docs/cli/README.md) does all of this with only Node.js, and copies the include files, the guide and the examples into the project. This kit's own tools are for working on the guide and the examples in this repository. They need [z88dk](https://z88dk.org) (`z88dk-z80asm`), Python 3 and a C compiler. The Z80 core of maruhiro's g800 emulator, which rt850 is built on, is in the repository ([`tools/rt850/README.md`](tools/rt850/README.md)). To run g800 itself, an emulator with a window that runs your programs by hand and emulates the serial transfer, you need its full source ([The kit's tools](../docs/g850/tools.md#g800-the-emulator-with-a-window)).

Run the commands of this kit, here and in the guide, from the `Sharp-PC-G850VS/` folder:

```sh
python3 roms/fetch.py                               # download and check the ROM image (once; asks whether you own the machine)
python3 tools/rt850/rtbuild.py                      # build the emulator and the RAM snapshots
python3 tools/runex.py ex_hello -v                  # assemble, run and check one example
python3 tools/runex.py                              # all of them
python3 tools/g850test.py my/prog.asm -v            # test a program of your own (.asm or .fs)
python3 tools/g850build.py examples/asm/ex_hello.asm   # .bin, Intel HEX and type-in listing in build/
python3 tools/g850build.py examples/forth/loan.fs      # the same for a Forth program, compiled with pkforth
python3 tools/play.py mandel                        # run an example in the g800 emulator (g800 installed)
```

The same commands work on macOS, Linux and Windows (type `py` for `python3` on Windows). `python3 check.py` here does the first two steps and runs every test of the kit; `--quick` runs only the assembly examples, pkforth's test files and the Forth applications, on rt850. On macOS and Linux, `make` and `./mkboot.sh` in `tools/rt850` still work.

**For AI agents:** [`AGENTS.md`](AGENTS.md) points to two skills, [`skills/g850-assembly`](skills/g850-assembly/SKILL.md) and [`skills/g850-pkforth`](skills/g850-pkforth/SKILL.md), which take an agent through writing, testing (`tools/g850test.py`), emulating and deploying a program.

**Not affiliated with Sharp.** pocketkit is an independent project. It is not affiliated with, endorsed by or sponsored by Sharp Corporation. Sharp is a trademark of Sharp Corporation; the PC-G850, PC-G850V and PC-G850VS are its products, named here only to say which machine pocketkit is for.
