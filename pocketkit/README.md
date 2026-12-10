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

`@pocketkit/cli` is developed in the [pocketkit repository](https://github.com/monflabs/pocketkit), in `pocketkit/`, next to the developer kit and pkforth. Its development and release notes are in `pocketkit/AGENTS.md` there.
