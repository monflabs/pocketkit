* [Introduction](/)

* The pocket CLI
  * [My first Sharp PC-G850VS project](/cli/first-project)
  * [The pocket command](/cli/)

* pkforth
  * [Introduction](/pkforth/00-introduction)
  * Using pkforth
    * [1. Quick start](/pkforth/01-quick-start)
    * [2. Command line](/pkforth/02-command-line)
    * [3. How a program is compiled](/pkforth/03-how-a-program-is-compiled)
    * [4. Runtime model](/pkforth/04-runtime-model)
    * [5. Words](/pkforth/05-words)
    * [6. Floating point](/pkforth/06-float)
    * [7. Differences from Forth850](/pkforth/07-differences-from-forth850)
    * [8. Reading the output](/pkforth/08-reading-the-output)
    * [9. Testing your programs](/pkforth/09-testing-programs)
  * Platforms
    * [10. Platforms](/pkforth/10-platforms)
    * [10.1 PC-G850V/VS](/pkforth/platforms/g850)
    * [10.2 PC-G850VS words](/pkforth/platforms/g850-words)
    * [10.3 PC-G850VS performance](/pkforth/platforms/g850-performance)
    * [10.4 Plain Z80](/pkforth/platforms/z80)
    * [10.5 Plain eZ80](/pkforth/platforms/ez80)
    * [10.6 TI-84 Plus CE](/pkforth/platforms/ti84ce)
    * [10.7 Plain 68000](/pkforth/platforms/m68k)
    * [10.8 TI-92 Plus](/pkforth/platforms/ti92p)
    * [10.9 Plain LH5801](/pkforth/platforms/lh5801)
    * [10.10 Sharp PC-1500](/pkforth/platforms/pc1500)
  * Inside pkforth
    * [11. Optimisations](/pkforth/11-optimisations)
    * [12. Processor optimisations](/pkforth/12-processor-optimisations)
    * [12.a Z80](/pkforth/12a-z80)
    * [12.b eZ80](/pkforth/12b-ez80)
    * [12.c 68000](/pkforth/12c-m68k)
    * [12.d LH5801](/pkforth/12d-lh5801)
    * [13. Inside the compiler](/pkforth/13-inside-the-compiler)
    * [14. Testing the compiler](/pkforth/14-testing-the-compiler)
    * [15. The assembler](/pkforth/15-the-assembler)
  * Appendix
    * [A. pkforth on its own](/pkforth/A-pkforth-on-its-own)
  * [Changes (GitHub)](https://github.com/monflabs/pocketkit/blob/main/pkforth/CHANGES.md)

* Sharp PC-G850V/VS
  * ROM developer guide
    * [Introduction](/g850/00-introduction)
    * [1. Running a program on the machine](/g850/01-running-programs)
    * [2. Basics: memory, banks, calling the ROM](/g850/02-basics)
    * [3. Text display and graphics](/g850/03-display)
    * [4. Keyboard, input, time, sound](/g850/04-keyboard-system)
    * [5. Numbers, strings, BASIC variables](/g850/05-numbers-strings)
    * [6. Memory, files and I/O](/g850/06-memory-files-io)
    * [7. System internals](/g850/07-system-internals)
    * [8. BASIC interpreter internals](/g850/08-interpreter-internals)
    * [9. Bank vectors 01h, 03h, 0Fh](/g850/09-bank-vectors)
    * [10. Other bank vectors](/g850/10-other-bank-vectors)
    * [A. BASIC error codes](/g850/A-errors)
    * [B. IOCS jump table](/g850/B-iocs-reference)
  * Development kit
    * [Helper macros (g850mac.inc)](/g850/macros)
    * [The kit's tools](/g850/tools)
  * On GitHub
    * [The developer kit](https://github.com/monflabs/pocketkit/tree/main/Sharp-PC-G850VS)
    * [Assembly examples](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/examples/asm/README.md)
    * [Forth applications](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/examples/forth/README.md)
    * [The kit's tools and rt850](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/tools/README.md)
