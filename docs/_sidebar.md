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
    * [4.a Z80](/pkforth/04a-z80)
    * [4.b eZ80](/pkforth/04b-ez80)
    * [4.c 68000](/pkforth/04c-m68k)
    * [4.d LH5801](/pkforth/04d-lh5801)
    * [5. Words](/pkforth/05-words)
    * [6. Floating point](/pkforth/06-float)
    * [7. Testing your programs](/pkforth/07-testing-programs)
  * Platforms
    * [8. Platforms](/pkforth/08-platforms)
    * [8.a PC-G850V/VS](/pkforth/08a-g850)
      * [8.a-1 PC-G850V/VS words](/pkforth/08a-1-g850-words)
      * [8.a-2 PC-G850V/VS performance](/pkforth/08a-2-g850-performance)
    * [8.b Plain Z80](/pkforth/08b-z80)
    * [8.c Plain eZ80](/pkforth/08c-ez80)
    * [8.d TI-84 Plus CE](/pkforth/08d-ti84ce)
    * [8.e Plain 68000](/pkforth/08e-m68k)
    * [8.f TI-92 Plus](/pkforth/08f-ti92p)
    * [8.g Plain LH5801](/pkforth/08g-lh5801)
    * [8.h Sharp PC-1500](/pkforth/08h-pc1500)
  * Inside pkforth
    * [9. Optimisations](/pkforth/09-optimisations)
    * [10. Processor optimisations](/pkforth/10-processor-optimisations)
    * [10.a Z80](/pkforth/10a-z80)
    * [10.b eZ80](/pkforth/10b-ez80)
    * [10.c 68000](/pkforth/10c-m68k)
    * [10.d LH5801](/pkforth/10d-lh5801)
    * [11. Inside the compiler](/pkforth/11-inside-the-compiler)
    * [12. Testing the compiler](/pkforth/12-testing-the-compiler)
    * [13. The assembler](/pkforth/13-the-assembler)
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
