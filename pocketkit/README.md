# @pocketkit/cli: the `pocket` command

[![npm](https://img.shields.io/npm/v/@pocketkit/cli?label=%40pocketkit%2Fcli)](https://www.npmjs.com/package/@pocketkit/cli)
[![docs](https://img.shields.io/badge/docs-monflabs.github.io%2Fpocketkit-blue)](https://monflabs.github.io/pocketkit/)

`pocket` creates, tests and runs projects for pocket computers. Its first target is the Sharp PC-G850V / PC-G850VS, programmed in Forth (with pkforth, an optimising compiler to native Z80 code), in Z80 assembly, or in the machine's own BASIC. It needs only Node.js 18 or later: the compiler, the assembler and two emulators come prebuilt for macOS, Linux and Windows.

```sh
npm install -g @pocketkit/cli     # or type npx @pocketkit/cli instead of pocket
pocket new hello                  # a Forth project; --lang asm for assembly, --lang basic for BASIC
cd hello
pocket setup                      # once per computer: the ROM image (if you own the machine), the emulator
pocket test                       # builds src/main.fs and checks its test lines on the real ROM
pocket run                        # opens it in the g800 emulator (then MON, G100)
pocket deploy --port /dev/cu.usbserial-XXXX   # sends it to a real machine over serial
```

On Windows, type `pocket.cmd` in PowerShell (`pocket` works in the Command Prompt).

## Documentation

The documentation is at **<https://monflabs.github.io/pocketkit/>**:
- [My first Sharp PC-G850VS project](https://monflabs.github.io/pocketkit/#/cli/first-project): from installing `pocket` to running a Forth program on a real machine, step by step;
- [The pocket command](https://monflabs.github.io/pocketkit/#/cli/): every command, the project files, `pocket.json`, test lines, the ROM image and the native tools;
- the PC-G850VS ROM developer guide, and pkforth's guide.

Each project also gets a copy of the guides in `.pocket/docs/`, to read offline and for AI coding agents.

## Trademarks

**Not affiliated with Sharp.** pocketkit is an independent project. It is not affiliated with, endorsed by or sponsored by Sharp Corporation. Sharp is a trademark of Sharp Corporation; the PC-G850, PC-G850V and PC-G850VS are its products, named here only to say which machine pocketkit is for. The ROM image `pocket setup` downloads is Sharp's firmware, for owners of the machine; it is not in these packages.

## Developing it

`@pocketkit/cli` lives in the [pocketkit repository](https://github.com/monflabs/pocketkit), in `pocketkit/`, next to the kit (`Sharp-PC-G850VS/`) and pkforth (`pkforth/`). The guides (`docs/`), the include files and the examples are copied from there into `resources/`, never edited here. The user documentation of `pocket` is in [`docs/cli/`](../docs/cli/README.md).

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

`test/basic.test.mjs` runs the kit's BASIC examples, and sends a program both ways through the ROM's own TEXT > Sio code, which rt850 emulates at the bit level of the 11-pin port.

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
