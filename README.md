# pocketkit

Tools and documentation for programming the Sharp PC-G850VS pocket computer.

| Folder | What is in it |
|---|---|
| [`Sharp-PC-G850VS/`](Sharp-PC-G850VS/README.md) | The PC-G850VS ROM developer kit: how to call the routines of the ROM from your own Z80 machine code. A developer guide ([`Sharp-PC-G850VS/docs/`](Sharp-PC-G850VS/docs/00-introduction.md)), include files for z88dk, 193 tested example programs, 11 Forth applications, and tools: `rt850`, a command-line emulator that runs the real ROM, a test runner, build and transfer scripts, and `play.py`, which opens any example in the g800 emulator. |
| [`pkforth/`](pkforth/README.md) | pkforth (Pocket Forth): a Forth850-compatible compiler that turns a Forth program into native Z80 code, for the PC-G850V(S) (`--target g850`) or a plain Z80 (`--target z80`). Its guide is in [`pkforth/docs/`](pkforth/docs/00-introduction.md). It stands alone: it tests itself on its own Z80 emulator and needs nothing from `Sharp-PC-G850VS/`. |
| [`pocketkit/`](pocketkit/README.md) | `pocket` (npm package `@pocketkit/cli`), a Node.js command for your own PC-G850VS projects in assembly or Forth: `pocket new`, `build`, `test` (on the real ROM), `run` (in g800), `deploy` (over serial). It ships pkforth, z88dk's assembler, rt850 and g800 prebuilt for macOS, Linux and Windows, and copies the kit's include files, guide, examples and agent skills into each project. |

The dependency goes one way: [`Sharp-PC-G850VS/forth/`](Sharp-PC-G850VS/forth/README.md) uses pkforth, and tests its PC-G850VS target on the kit's emulator against the real Forth850.

## Testing

```sh
python3 check.py               # every test: pkforth on its own Z80 emulator, then the kit
                               # (examples, pkforth on rt850, comparisons with Forth850)
python3 check.py --quick       # the quick ones
python3 check.py pkforth       # pkforth only (or: kit); add --quick for its quick tests
python3 check.py clean         # remove what the builds and tests made
```

pocketkit has its own tests: `cd pocketkit && npm install && npm test` (they compare it with the kit's Python tools).

`check.py` works the same on macOS, Linux and Windows (there, type `py` for `python3`), and needs no make and no Unix shell. `make check` and `make test` (the quick tests) run it too, as do `make check-pkforth`, `make check-kit` and `make clean`. It was tested on macOS, Ubuntu 26.04 (gcc) and Windows 11 (Visual Studio 2022 Build Tools), with identical results.

What you need:
- **Python 3.**
- **A C compiler.** `check.py` uses `$CC` if set, else `cc`, `gcc`, `clang` or `cl` on the PATH. On Windows, if none is on the PATH, it finds Visual Studio's C compiler (the free Build Tools are enough), so an ordinary command prompt works.
- **z88dk**, at least its assembler `z88dk-z80asm`, in `~/tools/z88dk` (on Windows `%USERPROFILE%\tools\z88dk`), in `$Z88DK`, or on the PATH. The [releases](https://github.com/z88dk/z88dk/releases) include a Windows zip and a macOS zip. On Linux, build it from source; the assembler alone (`make -C src/z80asm`) needs only gcc and g++.
- **The network, once:** the kit downloads the PC-G850VS ROM image from the PockEmul project and checks it (`Sharp-PC-G850VS/roms/fetch.py`). The image is Sharp's firmware, so it is never part of the repository.

Everything else is in the repository: the Forth 2012 test suite files, Forth850, and the Z80 core of the g800 emulator that rt850 is built on.

## Running the examples

The kit has 193 assembly examples and 11 Forth applications ([`Sharp-PC-G850VS/examples/`](Sharp-PC-G850VS/examples/README.md)). Once the [g800 emulator](Sharp-PC-G850VS/docs/01-getting-started.md#15-hello-world-on-g800) is installed, one command builds any of them and opens it in g800:

```sh
cd Sharp-PC-G850VS
python3 tools/play.py          # choose from a list
python3 tools/play.py mandel   # or by name
```

In g800, press N if it asks `MEMORY CLEAR O.K.?` (Y erases the program), then type `MON` and `G100`. [Section 1.7 of Getting started](Sharp-PC-G850VS/docs/01-getting-started.md#17-run-any-example-in-g800-with-playpy) says more.

## Getting started

Start with [`Sharp-PC-G850VS/docs/01-getting-started.md`](Sharp-PC-G850VS/docs/01-getting-started.md), which builds a first program and runs it on a real machine and on the emulators. The commands of the kit run from `Sharp-PC-G850VS/`; those of pkforth run from this folder.

## Documentation site

The guides are also published as a website with docsify: an introduction ([`site/README.md`](site/README.md)), then the CLI, the PC-G850V/VS kit and pkforth in the sidebar ([`site/_sidebar.md`](site/_sidebar.md)). The pages stay where they are; `site/build.py` copies them into `build/site/`, checks every link between them, and points the links to other files (examples, include files) at GitHub. A push to `main` publishes it (`.github/workflows/docs.yml`).

```sh
python3 site/build.py                    # fails on a broken link, or a chapter missing from the sidebar
npx docsify-cli serve build/site         # preview at http://localhost:3000
```

A new chapter needs a line in `site/_sidebar.md`.

## Licence

MIT, see [LICENSE](LICENSE). Third-party files keep their own licences (Forth850, g800's Z80 core, the Forth 2012 test suite); LICENSE lists them. The Sharp ROM images are not in the repository: `Sharp-PC-G850VS/roms/fetch.py` downloads them.

AI agents: see [CLAUDE.md](CLAUDE.md) and [Sharp-PC-G850VS/AGENTS.md](Sharp-PC-G850VS/AGENTS.md).
