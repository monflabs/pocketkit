# pkforth (Pocket Forth): compiler guide

`pkforth` (Pocket Forth) is an optimising ahead-of-time (AOT) compiler, whose goal is to generate code as close as possible to hand-written assembly. It reads a Forth program written for [Forth850](https://github.com/Robert-van-Engelen/Forth850) and writes one Z80 assembly file for z88dk. That file holds native code for the Sharp PC-G850V(S), or for a plain Z80 with `--target z80`: only the words the program uses, the data it needs, and the runtime routines they call. Nothing is interpreted at run time.

For the PC-G850V(S), pkforth adds the machine's own words ([chapter 9.2](platforms/g850-words.md)): keyboard, screen, sound, graphics, time, files, serial port and printer, and BASIC's own decimal numbers, variables, arrays and string functions. Where the machine's BASIC has the command, the word **keeps BASIC's name** (`PSET`, `LINE`, `CIRCLE`, `PAINT`, `GPRINT`…), with BASIC's arguments in Forth's order, so that they are easy to find and to use for anyone who knows the machine.

**The goal: the code you would write by hand.** An interpreted Forth, such as Forth850 on the machine itself, runs each word through its inner loop and passes every value through a stack in memory. pkforth aims instead for the Z80 code a programmer would write in assembly for the same job: values in registers, no call where an instruction will do, a compare and a conditional jump for an `IF`, a counter in a register for a loop, and nothing in memory that the program does not use. For example, the recursive `FIB` of the benchmarks becomes a plain `call` and `ret` with no stack frame, and its `DUP 2 < IF EXIT THEN` a compare of HL and one `ret m` ([9.3](platforms/g850-performance.md)). Its programs run 5 to 7 times faster than the same source on Forth850. The assembly is also written to be read: each line of Forth appears as a comment above the code it became.

The code is optimised with **techniques taken from the compilers of stack-based virtual machines**, such as the Java virtual machine's JIT compilers and native-code Forth compilers: the data stack is followed at compile time so that its items live in registers, small words are inlined and constants folded through them, loops keep their counters in registers and run on addresses, and values still in a register are not loaded again. Being ahead of time, pkforth sees the whole program at once, which lets it do without the guards a JIT needs ([chapter 10](10-optimisations.md)).

## Where to start

- **To try it:** the [quick start](01-quick-start.md) compiles, tests and runs a first program with the `pocket` command.
- **To write programs:** the [words](05-words.md), the [PC-G850VS words](platforms/g850-words.md), and how to [test a program](08-testing-programs.md).
- **Coming from Forth850:** the [differences](06-differences-from-forth850.md).
- **To see what the compiler does with your code:** [reading the output](07-reading-the-output.md), then the [optimisations](10-optimisations.md).

The guide has three parts: using pkforth (chapters 1 to 8), the platforms (chapter 9, one page for each machine), and the inside of the compiler (chapters 10 to 13). [Appendix A](A-pkforth-on-its-own.md) builds pkforth from source and calls it without `pocket`, for contributors and embedders. It is one Markdown file per chapter in `docs/pkforth/`.

## Contents

**Using pkforth**: writing, compiling and testing a program.

- [1. Quick start](01-quick-start.md)
  - [1.1 A project](01-quick-start.md#11-a-project)
  - [1.2 A program](01-quick-start.md#12-a-program)
  - [1.3 Compile, test, run](01-quick-start.md#13-compile-test-run)
  - [1.4 On the machine](01-quick-start.md#14-on-the-machine)
- [2. Command line](02-command-line.md)
- [3. How a program is compiled](03-how-a-program-is-compiled.md)
  - [3.1 Compile time and run time](03-how-a-program-is-compiled.md#31-compile-time-and-run-time)
  - [3.2 Compile-time-only words](03-how-a-program-is-compiled.md#32-compile-time-only-words)
  - [3.3 The prelude](03-how-a-program-is-compiled.md#33-the-prelude)
- [4. Runtime model](04-runtime-model.md)
  - [4.1 Registers and stacks](04-runtime-model.md#41-registers-and-stacks)
  - [4.2 Why SP is the data stack](04-runtime-model.md#42-why-sp-is-the-data-stack)
  - [4.3 How calls are compiled](04-runtime-model.md#43-how-calls-are-compiled)
  - [4.4 Return stack, loop parameters](04-runtime-model.md#44-return-stack-loop-parameters)
  - [4.5 Execution tokens, DEFER, CATCH](04-runtime-model.md#45-execution-tokens-defer-catch)
  - [4.6 Output](04-runtime-model.md#46-output)
  - [4.7 BREAK](04-runtime-model.md#47-break)
  - [4.8 Platforms](04-runtime-model.md#48-platforms)
- [5. Words](05-words.md)
  - [5.1 Summary](05-words.md#51-summary)
  - [5.2 Stack](05-words.md#52-stack)
  - [5.3 Arithmetic](05-words.md#53-arithmetic)
  - [5.4 Logic and comparison](05-words.md#54-logic-and-comparison)
  - [5.5 Memory](05-words.md#55-memory)
  - [5.6 Strings and characters](05-words.md#56-strings-and-characters)
  - [5.7 Output](05-words.md#57-output)
  - [5.8 Control structures](05-words.md#58-control-structures)
  - [5.9 Defining words and data](05-words.md#59-defining-words-and-data)
  - [5.10 Compiler words](05-words.md#510-compiler-words)
  - [5.11 Exceptions and system](05-words.md#511-exceptions-and-system)
  - [5.12 Floating point](05-words.md#512-floating-point)
  - [5.13 Number syntax](05-words.md#513-number-syntax)
  - [5.14 Not available yet](05-words.md#514-not-available-yet)
  - [5.15 Internal names](05-words.md#515-internal-names)
- [6. Differences from Forth850](06-differences-from-forth850.md)
- [7. Reading the output](07-reading-the-output.md)
  - [7.1 Source comments](07-reading-the-output.md#71-source-comments)
- [8. Testing your programs](08-testing-programs.md)
  - [8.1 Running the tests](08-testing-programs.md#81-running-the-tests)
  - [8.2 Directives](08-testing-programs.md#82-directives)
  - [8.3 Without an emulator](08-testing-programs.md#83-without-an-emulator)

**Platforms**: what is particular to each machine.

- [9. Platforms](09-platforms.md)
  - [What differs between platforms](09-platforms.md#what-differs-between-platforms)
  - [Machine words](09-platforms.md#machine-words)
  - [Adding a platform](09-platforms.md#adding-a-platform)
  - [9.1 PC-G850V and PC-G850VS (`--target g850`)](platforms/g850.md)
    - [The machine](platforms/g850.md#the-machine)
    - [Running a program](platforms/g850.md#running-a-program)
    - [Memory map](platforms/g850.md#memory-map)
    - [Screen output](platforms/g850.md#screen-output)
    - [BREAK](platforms/g850.md#break)
    - [The ROM](platforms/g850.md#the-rom)
    - [Errors](platforms/g850.md#errors)
    - [Memory the ROM uses](platforms/g850.md#memory-the-rom-uses)
    - [Words](platforms/g850.md#words)
    - [Limits](platforms/g850.md#limits)
    - [Testing](platforms/g850.md#testing)
  - [9.2 PC-G850VS words](platforms/g850-words.md)
    - [9.2.1 Summary](platforms/g850-words.md#921-summary)
    - [9.2.2 Cursor](platforms/g850-words.md#922-cursor)
    - [9.2.3 Keyboard](platforms/g850-words.md#923-keyboard)
    - [9.2.4 Screen](platforms/g850-words.md#924-screen)
    - [9.2.5 Sound](platforms/g850-words.md#925-sound)
    - [9.2.6 Graphics](platforms/g850-words.md#926-graphics)
    - [9.2.7 Time and system](platforms/g850-words.md#927-time-and-system)
    - [9.2.8 Files](platforms/g850-words.md#928-files)
    - [9.2.9 Serial port and printer](platforms/g850-words.md#929-serial-port-and-printer)
    - [9.2.10 BASIC's numbers](platforms/g850-words.md#9210-basics-numbers)
    - [9.2.11 BASIC's strings](platforms/g850-words.md#9211-basics-strings)
  - [9.3 PC-G850VS performance](platforms/g850-performance.md)
    - [9.3.1 How it is measured](platforms/g850-performance.md#931-how-it-is-measured)
    - [9.3.2 Time](platforms/g850-performance.md#932-time)
    - [9.3.3 Memory](platforms/g850-performance.md#933-memory)
    - [9.3.4 On z80sim](platforms/g850-performance.md#934-on-z80sim)
    - [9.3.5 The sieve: integers, floats, BASIC's numbers, and BASIC](platforms/g850-performance.md#935-the-sieve-integers-floats-basics-numbers-and-basic)
  - [9.4 Plain Z80 (`--target z80`)](platforms/z80.md)
    - [The machine](platforms/z80.md#the-machine)
    - [Start and end](platforms/z80.md#start-and-end)
    - [Memory map](platforms/z80.md#memory-map)
    - [Console](platforms/z80.md#console)
    - [No BREAK checks](platforms/z80.md#no-break-checks)
    - [z80sim](platforms/z80.md#z80sim)

**Inside pkforth**: how the compiler works, for those who want to know or to change it.

- [10. Optimisations](10-optimisations.md)
  - [10.1 The stages, and how to watch them](10-optimisations.md#101-the-stages-and-how-to-watch-them)
  - [10.2 Compile-time execution](10-optimisations.md#102-compile-time-execution)
  - [10.3 Dead-code removal](10-optimisations.md#103-dead-code-removal)
  - [10.4 Inlining](10-optimisations.md#104-inlining)
  - [10.5 Constant folding](10-optimisations.md#105-constant-folding)
  - [10.6 IR rewriting](10-optimisations.md#106-ir-rewriting)
  - [10.7 Control flow](10-optimisations.md#107-control-flow)
  - [10.8 Pure calls run at compile time](10-optimisations.md#108-pure-calls-run-at-compile-time)
  - [10.9 Stack effects](10-optimisations.md#109-stack-effects)
  - [10.10 What is not optimised yet](10-optimisations.md#1010-what-is-not-optimised-yet)
- [11. Z80 optimisations](11-z80-optimisations.md)
  - [11.1 Word classes](11-z80-optimisations.md#111-word-classes)
  - [11.2 Tail calls](11-z80-optimisations.md#112-tail-calls)
  - [11.3 Virtual stack](11-z80-optimisations.md#113-virtual-stack)
  - [11.4 Compare and branch](11-z80-optimisations.md#114-compare-and-branch)
  - [11.5 Registers across branches and loops](11-z80-optimisations.md#115-registers-across-branches-and-loops)
  - [11.6 Loops and the return stack](11-z80-optimisations.md#116-loops-and-the-return-stack)
  - [11.7 BREAK checks](11-z80-optimisations.md#117-break-checks)
  - [11.8 Floating point](11-z80-optimisations.md#118-floating-point)
  - [11.9 Runtime routines and linking](11-z80-optimisations.md#119-runtime-routines-and-linking)
  - [11.10 Assembly peephole](11-z80-optimisations.md#1110-assembly-peephole)
  - [11.11 What is not optimised yet](11-z80-optimisations.md#1111-what-is-not-optimised-yet)
- [12. Inside the compiler](12-inside-the-compiler.md)
  - [12.1 The stages](12-inside-the-compiler.md#121-the-stages)
  - [12.2 Where things are](12-inside-the-compiler.md#122-where-things-are)
  - [12.3 Foundations](12-inside-the-compiler.md#123-foundations)
  - [12.4 The program representation](12-inside-the-compiler.md#124-the-program-representation)
  - [12.5 The primitive table](12-inside-the-compiler.md#125-the-primitive-table)
  - [12.6 The front end](12-inside-the-compiler.md#126-the-front-end)
  - [12.7 The compile-time evaluator](12-inside-the-compiler.md#127-the-compile-time-evaluator)
  - [12.8 Floating point at compile time](12-inside-the-compiler.md#128-floating-point-at-compile-time)
  - [12.9 The analyser](12-inside-the-compiler.md#129-the-analyser)
  - [12.10 The optimiser](12-inside-the-compiler.md#1210-the-optimiser)
  - [12.11 The Z80 back end](12-inside-the-compiler.md#1211-the-z80-back-end)
  - [12.12 Platforms and runtime modules](12-inside-the-compiler.md#1212-platforms-and-runtime-modules)
  - [12.13 Building](12-inside-the-compiler.md#1213-building)
  - [12.14 Errors](12-inside-the-compiler.md#1214-errors)
  - [12.15 Extending pkforth](12-inside-the-compiler.md#1215-extending-pkforth)
- [13. Testing the compiler](13-testing-the-compiler.md)

**Appendix**: for contributors and embedders.

- [Appendix A. pkforth on its own](A-pkforth-on-its-own.md)
  - [A.1 Building pkforth](A-pkforth-on-its-own.md#a1-building-pkforth)
  - [A.2 A program on a plain Z80](A-pkforth-on-its-own.md#a2-a-program-on-a-plain-z80)
  - [A.3 For the PC-G850VS, with the kit's tools](A-pkforth-on-its-own.md#a3-for-the-pc-g850vs-with-the-kits-tools)
  - [A.4 Calling pkforth from another toolchain](A-pkforth-on-its-own.md#a4-calling-pkforth-from-another-toolchain)
