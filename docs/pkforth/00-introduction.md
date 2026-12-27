# pkforth (Pocket Forth): compiler guide

`pkforth` (Pocket Forth) is an optimising ahead-of-time (AOT) compiler, whose goal is to generate code as close as possible to hand-written assembly. It reads a Forth program written for [Forth850](https://github.com/Robert-van-Engelen/Forth850) and writes native code for one of ten platforms on five processors, the Z80, the eZ80, the 68000, Sharp's LH5801 and the 6502 ([chapter 8](08-platforms.md)): one assembly file in the processor's own syntax, which pkforth also assembles itself ([chapter 13](13-the-assembler.md)). The default platform is the Sharp PC-G850V(S). The code holds only the words the program uses, the data it needs, and the runtime routines they call. Nothing is interpreted at run time.

For the PC-G850V(S), pkforth adds the machine's own words ([8.a-1](08a-1-g850-words.md)): keyboard, screen, sound, graphics, time, files, serial port and printer, and BASIC's own decimal numbers, variables, arrays and string functions. Where the machine's BASIC has the command, the word **keeps BASIC's name** (`PSET`, `LINE`, `CIRCLE`, `PAINT`, `GPRINT`…), with BASIC's arguments in Forth's order, so that they are easy to find and to use for anyone who knows the machine.

**The goal: the code you would write by hand.** An interpreted Forth, such as Forth850 on the machine itself, runs each word through its inner loop and passes every value through a stack in memory. pkforth aims instead for the code a programmer would write in assembly for the same job: values in registers, no call where an instruction will do, a compare and a conditional jump for an `IF`, a counter in a register for a loop, and nothing in memory that the program does not use. For example, on the Z80, the recursive `FIB` of the benchmarks becomes a plain `call` and `ret` with no stack frame, and its `DUP 2 < IF EXIT THEN` a compare of HL and one `ret m` ([8.a-2](08a-2-g850-performance.md)). On the PC-G850VS, its programs run 5 to 7 times faster than the same source on Forth850. The assembly is also written to be read: each line of Forth appears as a comment above the code it became.

The code is optimised with **techniques taken from the compilers of stack-based virtual machines**, such as the Java virtual machine's JIT compilers and native-code Forth compilers: the data stack is followed at compile time so that its items live in registers, small words are inlined and constants folded through them, loops keep their counters in registers and run on addresses, and values still in a register are not loaded again. Being ahead of time, pkforth sees the whole program at once, which lets it do without the guards a JIT needs ([chapter 9](09-optimisations.md)).

## One program, nothing to install

pkforth for macOS on Apple silicon is about 1 MB: 335 KB of compiled code and 534 KB of embedded text, the 171 files of `rt/` and `lib/` (the rest is other constants, strings, and the executable's headers and padding). The files stay inside, as text in C arrays, for these reasons:
- **The compiler and its runtime are one version.** The modules are not data the compiler only copies: it cuts them at their `rt_NAME:` labels, follows their `;! provides:` lines, and relies on the registers each routine takes and keeps. A compiler with the files of another version would write programs that assemble and then fail on the machine. Embedded, a `pkforth` always has the files it was tested with.
- **Nothing to find.** Files outside would need a way to locate them: next to the program, through an environment variable, or under an install prefix, each a source of errors on some system, Windows above all, and when the program is copied elsewhere. One file runs wherever it is copied, and `pocket` ships one file per system.
- **The size does not matter.** The system loads the pages of a program that a run reads, so the embedded text costs nothing at start-up, and 1 MB is small to download.
- **C arrays are the portable form.** Every C compiler, MSVC included, takes them, with no linker or assembler trick of a system (such as `.incbin`), and `tools/embed.c` writes them on any system.

What was weighed against this:
- **One program per processor** would make each about 400 KB smaller, for five programs to build, test, release and choose between, and `--target` would have to run the right one.
- **Files outside the program** would help only if users changed the runtime without a new compiler; they write Forth, and a change to the runtime comes with a version of pkforth. A contributor who changes a file of `rt/` or `lib/` runs `make`, which embeds it again.
- **Compressing the text** would make the program smaller, for a decompressor in the build and no difference that a user would see. Taking the comments out is not an option: they are copied into the output with the routines ([3.4](03-how-a-program-is-compiled.md#34-reading-the-output)).

## Where to start

- **To try it:** the [quick start](01-quick-start.md) compiles, tests and runs a first program with the `pocket` command.
- **To write programs:** the [words](05-words.md), your platform's page in [chapter 8](08-platforms.md) (on the PC-G850VS, its [own words](08a-1-g850-words.md)), and how to [test a program](07-testing-programs.md).
- **For another machine:** [chapter 8](08-platforms.md) lists the platforms and their `--target` names, and has a page for each: how a program is loaded and run there, its memory and its console. The [command line](02-command-line.md) chooses one with `--target`.
- **Coming from Forth850:** the differences, on the [PC-G850V(S) page](08a-g850.md).
- **To see what the compiler does with your code:** [reading the output](03-how-a-program-is-compiled.md#34-reading-the-output), then the [optimisations](09-optimisations.md).

The guide has three parts: using pkforth (chapters 1 to 7), the platforms (chapter 8, one page for each), and the inside of the compiler (chapters 9 to 13). [Appendix A](A-pkforth-on-its-own.md) builds pkforth from source and calls it without `pocket`, for contributors and embedders. It is one Markdown file per chapter in `docs/pkforth/`.
