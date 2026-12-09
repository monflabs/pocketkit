# pocketkit

Tools and documentation for programming pocket computers in Z80 assembly and in Forth. The first machine is the **Sharp PC-G850V / PC-G850VS**: its ROM is documented routine by routine, every example is tested on the real ROM, and a Forth compiler turns Forth programs into native Z80 code for it.

pocketkit has three parts:

| | What it is |
|---|---|
| [**The pocket CLI**](pocketkit/README.md) | `pocket` (npm package `@pocketkit/cli`), one command for your own projects: `pocket new`, `build`, `test` on the real ROM, `run` in the g800 emulator, `deploy` to a real machine over serial. It needs only Node.js: the compiler, the assembler and both emulators come prebuilt for macOS, Linux and Windows. |
| [**Sharp PC-G850V/VS**](Sharp-PC-G850VS/README.md) | The ROM developer kit: a [developer guide](Sharp-PC-G850VS/docs/00-introduction.md) to calling the ROM's routines from your own machine code, include files for z88dk, 193 tested assembly examples and 11 Forth applications, and rt850, a command-line emulator that runs the real ROM. |
| [**pkforth**](pkforth/README.md) | pkforth (Pocket Forth), a Forth850-compatible compiler that turns a Forth program into native Z80 code, for the PC-G850V(S) or a plain Z80. Its [guide](pkforth/docs/00-introduction.md) covers the language, the runtime, the optimisations and the compiler's inside. |

## Quick start

With Node.js 18 or later:

```sh
npx @pocketkit/cli new hello     # a Forth project; --lang asm for assembly
cd hello
npx @pocketkit/cli setup         # once per computer: the ROM image and the emulator
npx @pocketkit/cli test          # builds src/main.fs and checks its test lines on the real ROM
npx @pocketkit/cli run           # opens it in the g800 emulator (then MON, G100)
```

[My first Sharp PC-G850VS project](pocketkit/docs/first-project.md) walks through every step, from an empty computer to the program running on a real machine. `npm install -g @pocketkit/cli` installs the `pocket` command instead, so that `pocket test` works anywhere. The [CLI's page](pocketkit/README.md) has the commands, the project files and `pocket.json`.

## Where to start

- **New to pocket:** [My first Sharp PC-G850VS project](pocketkit/docs/first-project.md) creates a Forth program, tests it, runs it in an emulator and sends it to a real machine.
- **New to the machine:** [Getting started](Sharp-PC-G850VS/docs/01-getting-started.md) builds a first program and runs it on a real PC-G850VS and on the emulators.
- **Writing assembly:** [Basics](Sharp-PC-G850VS/docs/02-basics.md) explains memory, banks and how to call the ROM; the other chapters cover the display, the keyboard, numbers, files and the system, each with tested examples.
- **Writing Forth:** pkforth's [quick start](pkforth/docs/01-quick-start.md), then its [words](pkforth/docs/05-words.md) and the [PC-G850VS words](pkforth/docs/05.1-g850-words.md).

## Licence

MIT. Third-party files keep their own licences (Forth850, g800's Z80 core, the Forth 2012 test suite). The Sharp ROM image is Sharp's firmware: it is never distributed, and `pocket setup` downloads it from the PockEmul project.
