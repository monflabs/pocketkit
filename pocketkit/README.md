# @pocketkit/cli: the `pocket` command

`pocket` creates and runs projects for pocket computers. Its first target is the Sharp PC-G850V / PC-G850VS, programmed in Z80 assembly or in Forth (pkforth). It needs only Node.js 18 or later. The compiler, the assembler and both emulators come prebuilt for your system.

New to pocket? [My first Sharp PC-G850VS project](https://monflabs.github.io/pocketkit/#/pocketkit/docs/first-project) goes step by step from installing it to running a Forth program on a real machine.

```sh
npm install -g @pocketkit/cli
pocket new hello              # a Forth project; --lang asm for assembly
cd hello
pocket setup                  # once per computer: downloads the ROM image, prepares the emulator
pocket test                   # builds src/main.fs and checks its test lines on the real ROM
pocket run                    # opens it in the g800 emulator (then MON, G100)
pocket deploy --port /dev/cu.usbserial-XXXX   # sends it to a real machine over serial
```

On Windows, PowerShell's default execution policy blocks the `pocket.ps1` wrapper that npm installs: type `pocket.cmd` there (the Command Prompt takes `pocket`).

### Without installing: npx

`npx` runs `pocket` without a global install. It downloads `@pocketkit/cli` and its tools package for your system into npm's cache the first time:

```sh
npx @pocketkit/cli new hello
cd hello
npx @pocketkit/cli setup
npx @pocketkit/cli test
npx @pocketkit/cli run
```

`npx @pocketkit/cli@0.8.0 …` pins a version; without one, npx uses the version in its cache, or the latest when there is none (`npx @pocketkit/cli@latest …` checks for a newer one). A project can also install it as a development dependency, so that everyone working on it gets the same version:

```sh
npm install --save-dev @pocketkit/cli
npx pocket test                 # npx finds the project's own pocket first
```

The cache under `~/.pocketkit` (the ROM image and the snapshots) is shared by every way of running `pocket`.

## What a project holds

```
hello/
  pocket.json        the target, the main source, and the tools' options (see below)
  src/main.fs        a first program, with its test lines
  inc/               g850.inc, g850mac.inc, math.inc: the ROM's routines for assembly
  .pocket/           the developer guide and pkforth's docs (read-only, updated by refresh)
  AGENTS.md, CLAUDE.md, .claude/skills/   instructions for AI coding agents
  build/             what build, test and run write (git-ignored)
```

## The target and pocket.json

The target is the pocket computer a project is for. `pocket new` writes it in `pocket.json` (`--target`, `g850` by default, the only target for now), and every other command reads it there: the files a project gets, how its programs are built and tested, the emulator `pocket run` opens, and how `pocket deploy` loads the program on the machine. Outside a project, `--target NAME` picks the target. Inside one, a `--target` other than the project's is an error.

`pocket.json` also holds the options `pocket` passes to the tools. For the g850:

```json
{
  "target": "g850",
  "main": "src/main.fs",
  "org": "0100",
  "pkforth": ["--dstack", "512"],
  "z80asm": ["-DDEBUG=1"],
  "test": { "user": "3FFF" },
  "run": { "user": "3FFF" },
  "serial": { "port": null, "baud": 1200, "flow": true },
  "pocketkit": "0.8.0"
}
```

| Key | Used by |
|---|---|
| `org` | build: the start address (`--org` overrides it) |
| `pkforth` | build, test, and `pocket pkforth`: pkforth's options. pkforth's `--target` is always the project's (`g850`), so a `--target` here is an error. A source's `\ pkforth` lines come after these, then the options after `--` on the command line |
| `z80asm` | build and test: options for the assembler, z88dk's z80asm |
| `test.user`, `run.user` | the end of the machine's USER area for `pocket test` (Forth) and `pocket run` (`--user` overrides it) |
| `serial` | deploy: the port, the baud rate and RTS/CTS flow control (`--port`, `--baud`, `--noflow` override them) |
| `pocketkit` | the version of `@pocketkit/cli` that made the project |

`pocket refresh` updates `inc/`, `.pocket/` and the agent files to the installed version of `@pocketkit/cli`. If you changed one of them, it keeps your version and writes the new one next to it as `NAME.new` (`--force` overwrites instead).

## Commands

| Command | Does |
|---|---|
| `pocket new DIR [--target g850] [--lang forth\|asm] [--example NAME] [--no-agents] [--no-git]` | a new project (`--example` starts from one of the kit's examples) |
| `pocket add NAME [--asm\|--forth]` | a new source file in `src/`, with test lines |
| `pocket examples [list \| add NAME… \| add --all] [--asm\|--forth]` | copies the kit's tested examples (193 in assembly, 11 Forth applications) into `examples/` |
| `pocket build [FILE] [--org ADDR] [-- PKFORTH-OPTIONS]` | `build/NAME.bin`, `.hex` and `.txt`; prints the size and the `USER` command the machine needs |
| `pocket test [FILE…] [-v] [-a]` | runs each program on rt850, an emulator that runs the real ROM, and checks its test lines; `-v` shows the screen and the registers, `-a` the screen pixel by pixel |
| `pocket run [FILE] [--no-run]` | opens the program in g800, already loaded at 0100h |
| `pocket deploy [FILE] [--port P] [--baud N] [--noflow]` | prints the steps for a real machine; with `--port`, sends the Intel HEX over serial |
| `pocket ports` | lists the serial ports |
| `pocket watch [FILE…]` | tests again each time a source changes |
| `pocket setup` / `pocket doctor` | prepares the ROM and the snapshots / checks the tools, the ROM and the project |
| `pocket keys "TEXT"` | the key codes that type TEXT, for test lines |
| `pocket ref NAME\|ADDR` | a ROM routine, variable or macro: its definition in `inc/` and its place in the guide |
| `pocket clean`, `pocket home`, `pocket pkforth -- ARGS` | removes `build/`; shows the cache folder; runs pkforth itself, with the target's `--target` and `pocket.json`'s `pkforth` options before ARGS |

FILE is a path, or a name in `src/` or `examples/`; without it, the `main` of `pocket.json`.

## Test lines

A Forth source says what its screen must show:

```forth
\ setup keys 2C 2D 28          types 1, 2, RETURN (pocket keys "12" gives the codes)
\ expect text 0 "N? 12"        row 0 of the screen
\ expect text 1 "144"
```

An assembly source uses `; @expect`, `; @keys`, `; @mem`, `; @reg` and the other words of the kit's test runner. The guide's chapter on testing, in `.pocket/`, lists them all, and so do the agent skills.

## The ROM image

The PC-G850VS firmware belongs to Sharp, so it is not in this package. `pocket setup` downloads it from the PockEmul project at a fixed commit, checks it against known SHA-1 sums, and keeps it in `~/.pocketkit/g850/roms`. `POCKETKIT_HOME` moves that folder; `POCKET_ROMS` points to a folder of ROM images you already have.

## The native tools

npm installs one of these packages with `@pocketkit/cli`, whichever matches your system:

| Package | System |
|---|---|
| `@pocketkit/darwin-universal` | macOS 11 or later (Apple Silicon and Intel) |
| `@pocketkit/linux-x64`, `@pocketkit/linux-arm64` | Linux with glibc, not Alpine or other musl systems; g800 needs X11 (XWayland under Wayland) |
| `@pocketkit/win32-x64` | Windows 10 or later |

Each one holds:
- `pkforth`, the Forth compiler (MIT);
- `z88dk-z80asm`, z88dk's assembler v2.5 (Artistic License 2.0);
- `rt850`, the headless emulator (MIT, with g800's Z80 core);
- `g800`, maruhiro's emulator (BSD-2-Clause), with SDL2 linked in (zlib).

Their licences are in the package's `LICENSES/` folder. `POCKET_PKFORTH`, `POCKET_Z80ASM`, `POCKET_RT850` and `POCKET_G800` override any of them, and `pocket doctor` shows which copy is used.

Serial transfer uses the `serialport` module, an optional dependency. Without it, `pocket deploy` prints the manual steps.

## Developing it

`@pocketkit/cli` lives in the [pocketkit repository](https://github.com/monflabs/pocketkit), in `pocketkit/`, next to the kit (`Sharp-PC-G850VS/`) and pkforth (`pkforth/`). The guide, the include files and the examples are copied from there, never edited here.

```sh
cd pocketkit
npm install
npm test                       # copies the resources, then unit, project and conformance tests
python3 scripts/build_native.py        # builds the four tools for this system into npm/<platform>/bin/
node scripts/platforms.mjs     # writes npm/<platform>/package.json at the main package's version
npm link                       # puts this copy's `pocket` on the PATH
```

In the repository, `pocket` finds the tools in `npm/<platform>/bin/` first, then those the repository's own checks build (`pkforth/pkforth`, `tools/rt850/rt850`), z88dk in `$Z88DK` or `~/tools/z88dk`, and g800 in `$G800_EXE` or `~/tools/g800`.

The commands (`src/commands/`) are the same for every target. Everything that depends on the machine is in `src/targets/NAME/`, behind the interface that `src/targets/index.mjs` describes: its files, build, test, run, deploy, setup and doctor's checks. A new machine is a new folder there, added to `TARGETS`; `test/targets.test.mjs` checks that it has the whole interface.

The conformance test checks `pocket` against the kit's Python tools:
- the 214 assembly examples must give the same bytes as `runex.py`, and pass;
- the 11 Forth applications must give the same `.bin`, `.hex` and `.txt` as `g850build.py`;
- the kit's and pkforth's Forth tests for the g850 must pass (42 of them; the 3 that compile for `--target z80` are left out).

`build_native.py` downloads its sources at fixed versions and checks their SHA-256: z88dk 2.5, g800 `g800src_20250727.tgz` and SDL2 2.32.10. It needs:
- **macOS:** Xcode's command-line tools and cmake.
- **Linux:** gcc, g++, make, perl, cmake, and the X11 and ALSA/PulseAudio development headers that SDL2 uses.
- **Windows:** Visual Studio's C compiler for pkforth and rt850, and MSYS2's MinGW gcc for g800.

### Building and publishing a release

The packages are built and published by hand, each per-OS package on its own system:

1. Set the version in `package.json`, then run `node scripts/platforms.mjs`. It gives the four per-OS packages the same version and lists them in the `optionalDependencies` of `@pocketkit/cli`.
2. On each system:
   - macOS, for `darwin-universal`;
   - Linux x64, for `linux-x64`;
   - Linux ARM64, for `linux-arm64`;
   - Windows, for `win32-x64`.

   There, run `python3 pocketkit/scripts/build_native.py`, then `npm test` in `pocketkit/`, then `npm publish` in `pocketkit/npm/<platform>/`.
3. Last, publish `@pocketkit/cli` itself: `npm publish` in `pocketkit/`. Its `prepack` script copies the resources from the kit first.

All five packages are public (`publishConfig` in their `package.json`). npm asks for a two-factor code on each publish.

Linux binaries run on systems whose C library is at least as recent as the build machine's, so build them on an older distribution (Ubuntu 22.04, for example) for the widest reach.

The GitHub workflow `.github/workflows/pocketkit.yml` builds and tests the four packages and keeps them as artifacts. It is disabled for now: it runs only when started by hand (`gh workflow run pocketkit`, or the Actions tab).
