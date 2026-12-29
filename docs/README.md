# pocketkit

Tools and documentation for programming pocket computers in Z80 assembly and in Forth. The first machine is the **Sharp PC-G850V / PC-G850VS**: its ROM is documented routine by routine, every example is tested on the real ROM, and a Forth compiler turns Forth programs into native Z80 code for it.

Programming these machines used to mean typing code on their small keyboard, or bytes into the monitor, and finding bugs on a 24-character screen. Today you can do the work on a powerful computer instead: write the program in your usual editor, compile it there, and test it in an emulator that runs the machine's real ROM, all in a few seconds. When it works, you send it to the device over a serial cable and run it there.

That workflow also lets an AI coding agent help. Each project comes with instructions and skills for agents (`AGENTS.md`, `CLAUDE.md`, `.claude/skills/`) and a copy of the guides, so an agent can look up the ROM's routines and pkforth's words. Because every program carries its own test lines, an agent can run `pocket test` to check its work on the real ROM before you load anything on the machine.

pocketkit has three parts:

| | What it is |
|---|---|
| [**The pocket CLI**](cli/README.md) | `pocket` (npm package `@pocketkit/cli`), one command for your own projects: `pocket new`, `build`, `test` on the real ROM, `run` in the g800 emulator, `deploy` to a real machine over serial. It needs only Node.js: the compiler, the assembler and both emulators come prebuilt for macOS, Linux and Windows. |
| [**Sharp PC-G850V/VS**](g850/00-introduction.md) | The ROM developer kit: a [developer guide](g850/00-introduction.md) to calling the ROM's routines from your own machine code, include files for z88dk, 214 tested assembly examples, 14 Forth applications and 17 BASIC programs, and [the kit's tools](g850/tools.md), among them rt850, a command-line emulator that runs the real ROM. |
| [**pkforth**](pkforth/00-introduction.md) | pkforth (Pocket Forth), an optimising ahead-of-time compiler for Forth850 programs. Its goal is native code as close as possible to hand-written assembly: values stay in registers, small words are inlined, and nothing is interpreted at run time. It compiles for the PC-G850V(S), and for seventeen other platforms on the Z80, eZ80, 68000, LH5801, 6502, 6809, 8086 and HD61700, among them the Casio FX-890P and Z-1GR. Its [guide](pkforth/00-introduction.md) covers the language, the runtime, the optimisations and the compiler's inside. |

The site also documents the machines and the processors themselves, whatever language you program them in: the [**Platforms Documentation**](platforms/README.md) (the PC-G850V/VS, the Sharp PC-1500, the Casio FX-890P, Z-1GR, FX-870P and VX-4, the TI-84 Plus CE and TI-92 Plus, the Commodore 64, DOS) and the [**Processors Documentation**](processors/README.md) (the Z80, eZ80, 68000, LH5801, 6502, 6809, 8086 and HD61700). Each page has the facts one needs first, and links to the best documentation and emulators elsewhere.

## pkforth: Forth that runs like assembly

Forth on a pocket computer has usually meant an interpreter in the machine's memory, such as Forth850 on the PC-G850VS: easy to use, but each word goes through the interpreter's inner loop, and the whole Forth system must stay in memory.

pkforth takes the other route. It is an **optimising ahead-of-time (AOT) compiler**: it compiles the whole program on your computer, before it runs, into native machine code: for the PC-G850VS, Z80 code. Its goal is code **as close as possible to what you would write by hand in assembly**:
- the data stack is followed at compile time, so values live in the processor's registers instead of going through memory;
- small words are inlined, and constants are folded through them;
- loop counters stay in registers, and loops over a table run on its address;
- comparisons become a compare and a conditional jump, or a conditional return;
- only the words, data and runtime routines the program uses are kept.

**[Try it in your browser](https://monflabs.github.io/pocketkit/playground/)**: the playground compiles a program as you type, shows its assembly for eight processors, and runs it on their simulators. There is nothing to install.

For example, on the Z80, a recursive word like `FIB` compiles to a plain `call` and `ret`, and its `DUP 2 < IF EXIT THEN` to a compare of the HL register and one `ret m`. On the PC-G850VS, pkforth's programs run **5 to 7.6 times faster** than the same source on Forth850, and need no Forth system in memory; the same sieve of Eratosthenes takes 30.6 s in the machine's BASIC, 17.3 s compiled by pkforth with BASIC's decimal numbers, 0.9 s with floats and 0.19 s with integers ([the measurements](pkforth/08a-2-g850-performance.md)). The assembly it writes is meant to be read: each line of Forth appears as a comment above its code.

## Quick start

With Node.js 18 or later:

```sh
npx @pocketkit/cli new hello     # a Forth project; --lang asm for assembly
cd hello
npx @pocketkit/cli setup         # once per computer: the ROM image and the emulator
npx @pocketkit/cli test          # builds src/main.fs and checks its test lines on the real ROM
npx @pocketkit/cli run           # opens it in the g800 emulator (then MON, G100)
```

[My first Sharp PC-G850VS project](cli/first-project.md) walks through every step, from an empty computer to the program running on a real machine. `npm install -g @pocketkit/cli` installs the `pocket` command instead, so that `pocket test` works anywhere. The [CLI's page](cli/README.md) has the commands, the project files and `pocket.json`.

## Where to start

- **New to pocket:** [My first Sharp PC-G850VS project](cli/first-project.md) creates a Forth program, tests it, runs it in an emulator and sends it to a real machine.
- **New to the machine:** [chapter 1](g850/01-running-programs.md) of the developer guide loads a program on a real PC-G850VS by hand, and [chapter 2](g850/02-basics.md) explains the memory, the banks and how to call the ROM.
- **Writing assembly:** after chapter 2, chapters 3 to 6 cover the display, the keyboard, numbers and strings, memory and files, each with tested examples; [Helper macros](g850/macros.md) wraps the common calls in macros.
- **Writing Forth:** pkforth's [quick start](pkforth/01-quick-start.md), then its [words](pkforth/05-words.md) and the [PC-G850VS words](pkforth/08a-1-g850-words.md).
- **Another machine:** its page in the [Platforms Documentation](platforms/README.md) says what is in it and how a program gets there; the [Processors Documentation](processors/README.md) has its instructions.

## Licence

MIT. Third-party files keep their own licences (Forth850, g800's Z80 core, the Forth 2012 test suite). The Sharp ROM image is Sharp's firmware: it is never distributed, and `pocket setup` downloads it from the PockEmul project, for owners of the machine.

**Not affiliated with Sharp**, nor with Casio, Texas Instruments, Commodore or any other maker named on this site. pocketkit is an independent project. It is not affiliated with, endorsed by or sponsored by Sharp Corporation. Sharp is a trademark of Sharp Corporation; the PC-G850, PC-G850V and PC-G850VS are its products, named here only to say which machine pocketkit is for.
