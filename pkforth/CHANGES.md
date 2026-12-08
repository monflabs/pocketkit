# pkforth changes

## 0.1.0 (not released yet)

The first release of pkforth (Pocket Forth): a compiler from Forth850-compatible Forth to native Z80 assembly, for the Sharp PC-G850V(S) or a plain Z80.

- **Targets.** `--target g850` (the default): the PC-G850V and PC-G850VS, with EMIT through the ROM, the BREAK key and Forth850's screen behaviour. `--target z80`: a plain Z80 with a console on I/O port 1.
- **Language.** Forth850's words and behaviour: stack, arithmetic and double cells, logic, memory, control structures, defining words (`CREATE`/`DOES>`, `VALUE`, `DEFER`, `BUFFER:`), strings, pictured numeric output, `CATCH`/`THROW`. Code outside definitions runs at compile time, in a Forth evaluator built into the compiler.
- **Code.** Subroutine-threaded native code with the top of stack in HL: inlining, constant folding, a virtual-stack code generator, compare-and-branch, loop counters in registers, tail calls and an assembly peephole pass. Only the words and runtime routines the program uses are emitted, and the output is one readable `.asm` file that assembles with z88dk's `z88dk-z80asm` alone.
- **Tested.** All 1137 Forth 2012 test suite tests that pkforth runs as Z80 code pass (core, core extensions, double, exception, string), plus 171 at compile time. A differential fuzzer compares the compiled code with the evaluator. On the PC-G850VS emulator, pkforth is 4.4 to 7.3 times faster than Forth850 on the benchmarks.
- **Documented.** A guide in `docs/`, with an entry for every word: its stack effect, what it does and, for most, an example; the 210 examples are compiled and run by the tests.
- **Not yet:** keyboard input and sound (`KEY`, `GETKEY`, `INKEY`, `BEEP`…), `ACCEPT`, `EDIT`, the graphics words, and floating point. See the [status](README.md#status).
- **Runs on** macOS, Linux and Windows: one program with nothing to install. `pkforth --version` prints the version.
