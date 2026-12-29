# pocketkit

[![npm](https://img.shields.io/npm/v/@pocketkit/cli?label=%40pocketkit%2Fcli)](https://www.npmjs.com/package/@pocketkit/cli)
[![docs](https://img.shields.io/badge/docs-monflabs.github.io%2Fpocketkit-blue)](https://monflabs.github.io/pocketkit/)

Tools and documentation for programming pocket computers, starting with the Sharp PC-G850V / PC-G850VS: the `pocket` command, a ROM developer guide, and pkforth, an optimising Forth compiler.

**Documentation: <https://monflabs.github.io/pocketkit/>**

## Start here: the `pocket` command

The best way to use pocketkit is the `pocket` command, from npm. You do not need this repository: `pocket` brings everything with it, prebuilt for macOS, Linux and Windows (pkforth, z88dk's assembler, the rt850 and g800 emulators), and each project it makes gets the include files, the guides, the examples and the skills for AI agents. All you need is Node.js 18 or later.

```sh
npm install -g @pocketkit/cli     # the pocket command
pocket new hello                  # a new project: src/main.fs, a small Forth program
cd hello
pocket setup                      # once per computer: the PC-G850VS ROM image and the emulator
pocket run                        # build src/main.fs and open it in g800, a PC-G850VS on your screen
```

`pocket setup` downloads the machine's ROM image (Sharp's firmware, which is not in this repository) after asking whether you own a PC-G850VS. `pocket run` compiles the program to Z80 machine code and opens the g800 emulator with it already in memory. In g800, press N if it asks `MEMORY CLEAR O.K.?`, then type `MON`, RETURN, and `G100`, RETURN: the program asks for a number and prints its square. Change `src/main.fs` and run it again.

Then:
- `pocket test` runs the program on the real ROM, without a window, and checks the screen against the test lines at the top of the file.
- `pocket examples list` shows the 245 tested examples; `pocket examples add mandel` and `pocket run mandel` open a Mandelbrot explorer.
- `pocket new NAME --lang asm` or `--lang basic` starts a project in Z80 assembly or in the machine's BASIC.
- `pocket deploy --port P` sends the program to a real machine over a serial cable.

Without installing anything, `npx @pocketkit/cli new hello` does the same, then `npx @pocketkit/cli run` and so on. [My first Sharp PC-G850VS project](https://monflabs.github.io/pocketkit/#/cli/first-project) goes through all of it, up to running a program on the real machine, and [the `pocket` command](https://monflabs.github.io/pocketkit/#/cli/) describes every command.

## What is in this repository

| Folder | What is in it |
|---|---|
| [`pocketkit/`](pocketkit/README.md) | `pocket` (npm package `@pocketkit/cli`), a Node.js command for your own PC-G850VS projects in Forth, assembly or BASIC: `pocket new`, `build`, `test` (on the real ROM), `run` (in g800), `deploy` (over serial). It ships pkforth, z88dk's assembler, rt850 and g800 prebuilt for macOS, Linux and Windows, and copies the kit's include files, guide, examples and agent skills into each project. |
| [`pkforth/`](pkforth/README.md) | pkforth (Pocket Forth): an optimising ahead-of-time compiler for Forth850 programs, whose goal is Z80 code as close as possible to hand-written assembly. It turns a Forth program into native Z80 code, for the PC-G850V(S) (`--target g850`) or a plain Z80 (`--target z80`). Its guide is in [`docs/pkforth/`](docs/pkforth/00-introduction.md). It stands alone: it tests itself on its own Z80 emulator and needs nothing from `Sharp-PC-G850VS/`. |
| [`pkforth-playground/`](pkforth-playground/README.md) | The [playground](https://monflabs.github.io/pocketkit/playground/): pkforth and its simulators in the browser, as WebAssembly, published next to the documentation. |
| [`docs/`](docs/README.md) | The documentation, published as it is on GitHub Pages with docsify: the introduction, the `pocket` command ([`docs/cli/`](docs/cli/README.md)), the PC-G850VS ROM developer guide ([`docs/g850/`](docs/g850/00-introduction.md)), pkforth's guide ([`docs/pkforth/`](docs/pkforth/00-introduction.md)), and a page for each [platform](docs/platforms/README.md) and each [processor](docs/processors/README.md) that pkforth compiles for. |
| [`Sharp-PC-G850VS/`](Sharp-PC-G850VS/README.md) | The PC-G850VS ROM developer kit: how to call the routines of the ROM from your own Z80 machine code. Its developer guide is in [`docs/g850/`](docs/g850/00-introduction.md). The kit has include files for z88dk, 214 tested example programs, 14 Forth applications, 17 BASIC programs, and tools: `rt850`, a command-line emulator that runs the real ROM, a test runner, build and transfer scripts, and `play.py`, which opens any example in the g800 emulator. |

The dependency goes one way: [`Sharp-PC-G850VS/forth/`](Sharp-PC-G850VS/forth/README.md) uses pkforth, and tests its PC-G850VS target on the kit's emulator against the real Forth850.

---

# Working in this repository - For Contributors

> **The rest of this README is for contributors**: people who work on the guide, the kit, pkforth or `pocket` itself. To write programs for the PC-G850VS, you do not need any of it: use `pocket`, [above](#start-here-the-pocket-command).

Here, the kit's commands run from `Sharp-PC-G850VS/` ([the kit's tools](docs/g850/tools.md)), and pkforth's from this folder ([pkforth on its own](docs/pkforth/A-pkforth-on-its-own.md)).

## Testing

```sh
python3 check.py               # every test: the docs' links, pkforth on its own Z80 emulator, then the kit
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
- **z88dk**, at least its assembler `z88dk-z80asm`, for the kit's assembly examples (pkforth assembles its own programs), in `~/tools/z88dk` (on Windows `%USERPROFILE%\tools\z88dk`), in `$Z88DK`, or on the PATH. The [releases](https://github.com/z88dk/z88dk/releases) include a Windows zip and a macOS zip. On Linux, build it from source; the assembler alone (`make -C src/z80asm`) needs only gcc and g++.
- **The network, once:** the kit downloads the PC-G850VS ROM image from the PockEmul project and checks it (`Sharp-PC-G850VS/roms/fetch.py`), after asking whether you own the machine (`python3 check.py --own-machine` answers yes, for scripts). The image is Sharp's firmware, so it is never part of the repository.

Everything else is in the repository: the Forth 2012 test suite files, Forth850, and the Z80 core of the g800 emulator that rt850 is built on.

## Running the examples

The kit has 214 assembly examples, 14 Forth applications and 17 BASIC programs ([`Sharp-PC-G850VS/examples/`](Sharp-PC-G850VS/examples/README.md)). Once the [g800 emulator](docs/g850/tools.md#g800-the-emulator-with-a-window) is installed, one command builds any of them and opens it in g800:

```sh
cd Sharp-PC-G850VS
python3 tools/play.py          # choose from a list
python3 tools/play.py mandel   # or by name
```

In g800, press N if it asks `MEMORY CLEAR O.K.?` (Y erases the program), then type `MON` and `G100`. [The kit's tools](docs/g850/tools.md#running-any-example-in-g800-playpy) say more.

## Documentation site

`docs/` is the documentation site as it is: docsify renders its Markdown in the browser, and a push to `main` that changes it publishes it on GitHub Pages (`.github/workflows/docs.yml`). The sidebar is [`docs/_sidebar.md`](docs/_sidebar.md): a new page needs a line there.

```sh
python3 docs/check.py                    # the sidebar and every link between the pages (also: python3 check.py docs)
npx docsify-cli serve docs               # preview at http://localhost:3000
```

Pages serves `docs/` only, so a page links to the repository's other files (an example's `.asm`, an include file) by their GitHub URL; `docs/check.py` refuses a relative link that leaves `docs/`.

## Licence

MIT, see [LICENSE](LICENSE). Third-party files keep their own licences (Forth850, g800's Z80 core, the Forth 2012 test suite); LICENSE lists them. The Sharp ROM images are not in the repository: `Sharp-PC-G850VS/roms/fetch.py` downloads them, for owners of the machine.

**Not affiliated with Sharp.** pocketkit is an independent project. It is not affiliated with, endorsed by or sponsored by Sharp Corporation. Sharp is a trademark of Sharp Corporation; the PC-G850, PC-G850V and PC-G850VS are its products, named here only to say which machine pocketkit is for.

AI agents: see [AGENTS.md](AGENTS.md), which points to the kit's [Sharp-PC-G850VS/AGENTS.md](Sharp-PC-G850VS/AGENTS.md) and its skills (Claude Code reads both through [CLAUDE.md](CLAUDE.md)).
