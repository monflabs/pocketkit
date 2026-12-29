# pkforth (Pocket Forth): compiler guide

`pkforth` (Pocket Forth) turns a Forth program into a native program for a small machine: a pocket computer, a calculator, an 8-bit home computer. It is:

- **An ahead-of-time (AOT) Forth compiler.** It compiles the whole program on a PC, before it runs, into the code a programmer would write in assembly for the same job: stack items in registers, small words inlined and constants folded through them, a compare and a conditional jump for an `IF`, loop counters in registers, no call where an instruction will do ([chapter 9](09-optimisations.md)). This is what suits a machine with little memory and a slow processor:
  - the program carries no interpreter, no dictionary and no word names: only the words it uses, the data it needs and the runtime routines they call;
  - it runs at the processor's own speed, with nothing interpreted at run time;
  - code outside definitions runs on the PC while compiling, so a table or a constant computed there costs the machine nothing ([3.1](03-how-a-program-is-compiled.md#31-compile-time-and-run-time));
  - seeing the whole program at once, it does without the guards that a just-in-time compiler needs.
- **A compiler for eight processor families.** The Z80, the eZ80, the 68000, Sharp's LH5801, the 6502, the 6809, the 8086 with the 80186, and Hitachi's HD61700, on eighteen platforms ([chapter 8](08-platforms.md)), each with its processor's cell size: 16 bits, 24 on the eZ80, 32 on the 68000 ([chapter 4](04-runtime-model.md)). The same program compiles for all of them.
- **An assembler for each of them, built in.** pkforth writes assembly in each processor's own syntax and assembles it itself, so no other tool is needed ([chapter 13](13-the-assembler.md)). A program can hold assembly of its own, between `CODE` and `END-CODE` ([5.b](05b-embedded-assembler.md)).
- **Standard floating point.** IEEE 754 numbers of 32 bits (the default) or 64, on the data stack or on a float stack of their own, each operation rounded as the standard defines, on every processor ([chapter 6](06-float.md)).
- **Readable.** Each line of Forth appears as a comment above the code it became ([3.4](03-how-a-program-is-compiled.md#34-reading-the-output)).
- **Testable on a PC.** A program says in its source what it should print, and the test runners check it on a simulator of the machine ([chapter 7](07-testing-programs.md)); `--run` runs it in the compiler's own evaluator ([chapter 2](02-command-line.md)).

## From Forth to the machine

```text
 prog.fs ──► front end ──► optimiser ──► back end ──► prog.asm ──► assembler ──► prog.bin
 (Forth)     the prelude   inlining,     the target   (readable,   built in      or .prg, .8xp,
             and the       folding,      processor's  commented)                 .9xz, .com, .z1
             program,      dead code     code
             to IR
```

To see it at work, open the [playground](https://monflabs.github.io/pocketkit/playground/): it compiles a program as you type, shows its assembly for the eight plain processors, and runs it, all in the browser.

One command does it all: `pkforth --target 6502 prog.fs -o prog.bin` compiles and assembles; `-o prog.asm` stops at the assembly, and `pkforth --target 6502 prog.asm -o prog.bin` assembles one ([chapter 2](02-command-line.md)). The file for the machine depends on the platform: a binary, or the program file its system loads, `.prg`, `.8xp`, `.9xz`, `.com` or `.z1` ([8.1](08-platforms.md#81-what-differs-between-platforms)). [Chapter 3](03-how-a-program-is-compiled.md) follows a program through these stages.

## One program, nothing to install

pkforth for macOS on Apple silicon is about 1.1 MB: 386 KB of compiled code and 569 KB of embedded text, the 200 files of `rt/` and `lib/` (the rest is other constants, strings, and the executable's headers and padding). The files stay inside, as text in C arrays, for these reasons:
- **The compiler and its runtime are one version.** The modules are not data the compiler only copies: it cuts them at their `rt_NAME:` labels, follows their `;! provides:` lines, and relies on the registers each routine takes and keeps. A compiler with the files of another version would write programs that assemble and then fail on the machine. Embedded, a `pkforth` always has the files it was tested with.
- **Nothing to find.** Files outside would need a way to locate them: next to the program, through an environment variable, or under an install prefix, each a source of errors on some system, Windows above all, and when the program is copied elsewhere. One file runs wherever it is copied, and `pocket` ships one file per system.
- **The size does not matter.** The system loads the pages of a program that a run reads, so the embedded text costs nothing at start-up, and 1.1 MB is small to download.
- **C arrays are the portable form.** Every C compiler, MSVC included, takes them, with no linker or assembler trick of a system (such as `.incbin`), and `tools/embed.c` writes them on any system.

What was weighed against this:
- **One program per processor** would make each about 400 KB smaller, for six programs to build, test, release and choose between, and `--target` would have to run the right one.
- **Files outside the program** would help only if users changed the runtime without a new compiler; they write Forth, and a change to the runtime comes with a version of pkforth. A contributor who changes a file of `rt/` or `lib/` runs `make`, which embeds it again.
- **Compressing the text** would make the program smaller, for a decompressor in the build and no difference that a user would see. Taking the comments out is not an option: they are copied into the output with the routines ([3.4](03-how-a-program-is-compiled.md#34-reading-the-output)).

## Where to start

- **To try it:** the [quick start](01-quick-start.md) compiles, tests and runs a first program with the `pocket` command.
- **To write programs:** the [words](05-words.md), the [floating-point numbers](06-float.md), your platform's page in [chapter 8](08-platforms.md) with the words only it has, and how to [test a program](07-testing-programs.md).
- **To choose a machine:** [chapter 8](08-platforms.md) lists the platforms and their `--target` names, and has a page for each: how a program is loaded and run there, its memory and its console. The [command line](02-command-line.md) chooses one with `--target`.
- **To see what the compiler does with your code:** [reading the output](03-how-a-program-is-compiled.md#34-reading-the-output), then the [optimisations](09-optimisations.md).

The guide has three parts: using pkforth (chapters 1 to 7), the platforms (chapter 8, one page for each), and the inside of the compiler (chapters 9 to 13). [Appendix A](A-pkforth-on-its-own.md) builds pkforth from source and calls it without `pocket`, for contributors and embedders. It is one Markdown file per chapter in `docs/pkforth/`.
