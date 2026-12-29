# 8. Platforms

pkforth compiles the same Forth for eighteen machines. This guide calls each one a **platform**, and the option `--target NAME` chooses it. A platform is a machine: a processor, and what is around it (a ROM or an operating system, a screen, a keyboard, the memory a program may use). The processor decides the code: the cell size, the registers, the back end ([chapter 4](04-runtime-model.md)). The platform decides the rest: how the program is loaded and started, where its stacks are, how it prints, and which words only it has. This chapter compares them and explains how a platform is built; each one has a page:

| Page | `--target` | Processor | What it is |
|---|---|---|---|
| [8.a PC-G850V and PC-G850VS](08a-g850.md) | `g850` (the default) | Z80 | Sharp's pocket computers: their ROM, screen, keyboard, BREAK key and the words of their own ([8.a-1](08a-1-g850-words.md)), how fast they run ([8.a-2](08a-2-g850-performance.md)) |
| [8.b Plain Z80](08b-z80.md) | `z80` | Z80 | a Z80 with 64 KB of RAM and a console on I/O port 1: pkforth's test machine, emulated by z80sim |
| [8.c Plain eZ80](08c-ez80.md) | `ez80` | eZ80 | the same with an eZ80 in ADL mode and 16 MB: the eZ80 back end's test machine, ez80sim |
| [8.d TI-84 Plus CE](08d-ti84ce.md) | `ti84ce` | eZ80 | a program for TI-OS, packed as a `.8xp`; untested on a calculator |
| [8.e Plain 68000](08e-m68k.md) | `m68k` | 68000 | a 68000 with 16 MB and a console byte at FFFF01h: the 68000 back end's test machine, m68ksim |
| [8.f TI-92 Plus](08f-ti92p.md) | `ti92p` | 68000 | a program for AMS, relocated where AMS loads it, packed as a `.9xz`; untested on a calculator |
| [8.g Plain LH5801](08g-lh5801.md) | `lh5801` | LH5801 | an LH5801 with 64 KB and a console byte at F001h in ME1: the LH5801 back end's test machine, lh5801sim |
| [8.h Sharp PC-1500](08h-pc1500.md) | `pc1500` | LH5801 | machine code called from BASIC, printing on the display through the ROM; untested on a PC-1500 |
| [8.i Plain 6502](08i-6502.md) | `6502` | 6502 | a 6502 with 64 KB and a console byte at FFF0h: the 6502 back end's test machine, m6502sim |
| [8.j Commodore 64](08j-c64.md) | `c64` | 6502 | a `.prg` run from BASIC, printing through the KERNAL, stopped by RUN/STOP; untested on a C64 |
| [8.k Plain 8086](08k-8086.md) | `8086` | 8086, 80186 | an 8086 or an 80186 with 1 MB and a console on I/O port 1: the 8086 back end's test machine, i86sim |
| [8.l DOS](08l-dos.md) | `dos` | 8086, 80186 | a `.COM` program for MS-DOS and its relatives; untested under DOS |
| [8.m Casio FX-890P, Z-1, Z-1GR](08m-fx890p.md) | `fx890p`, `z1gr` | 80186 | machine code loaded with `BLOAD` and run with `CALL`, with the screen, the keyboard, graphics and BRK through the ROM; tested under the machines' ROMs in an emulator, untested on a machine |
| [8.n Plain HD61700](08n-hd61700.md) | `hd61700` | HD61700 | an HD61700 with 64 KB and a console byte at FFF0h: the HD61700 back end's test machine, hd61700sim |
| [8.o Casio FX-870P, VX-4](08o-fx870p.md) | `fx870p`, `vx4` | HD61700 | a BASIC program that installs and runs the machine code, with the screen, the keyboard, graphics and BRK; tested under the machines' ROM in an emulator, untested on a machine |
| [8.p Plain 6809](08p-6809.md) | `6809` | 6809 | a 6809 with 64 KB and a console byte at FF00h: the 6809 back end's test machine, m6809sim |

This chapter is about pkforth on these machines. The machines themselves (memory, display, ROM routines, documentation, emulators) are in the [Platforms Documentation](../platforms/README.md), and the processors in the [Processors Documentation](../processors/README.md).

`pkforth --target help` lists them. The words of [chapter 5](05-words.md) work on every platform; the words on a platform's page work only there ([8.3](#83-machine-words)).

The eight plain machines exist for pkforth's tests and its playground: each is the simplest machine its processor can run, emulated by a simulator of pkforth's own ([8.4](#84-simulators)), and the starting point for a real machine on that processor. The others are real. The tests of the PC-G850V and PC-G850VS run on rt850, the kit's emulator of the real ROM, and those of the Casios on z1sim and vxsim, which run their ROMs. For the TI-84 Plus CE, the TI-92 Plus, the PC-1500, the Commodore 64 and DOS, they run on the simulators, with stand-ins for the few system routines pkforth calls: what pkforth writes around their operating systems is tested, the operating systems themselves are not.

## 8.1 What differs between platforms

**Running a program:**

| Platform | Cells | Program file | Loaded at | Started by | Tested on |
|---|---|---|---|---|---|
| `g850` | 16 bits | `.bin`, `.hex`, `.txt` (`pocket build`) | 0100h, in the USER area | `G100` in the monitor, `CALL &H100` in BASIC | rt850, with the machine's ROM |
| `z80` | 16 bits | `.bin` | 0100h | z80sim | z80sim |
| `ez80` | 24 bits | `.bin` | 000100h | ez80sim | ez80sim |
| `ti84ce` | 24 bits | `.8xp` | D1A87Fh: a 2-byte header, then the code at `ti.userMem`, D1A881h | `Asm(prgmNAME)`, or a shell | ez80sim `--ti84ce` |
| `m68k` | 32 bits | `.bin` | 001000h | m68ksim | m68ksim |
| `ti92p` | 32 bits | `.9xz` | anywhere: AMS relocates it | `name()` on the home screen | m68ksim `--ti92p` |
| `lh5801` | 16 bits | `.bin` | 0100h | lh5801sim | lh5801sim |
| `pc1500` | 16 bits | `.bin` | 40C5h, BASIC's program memory | `CALL &40C5` in BASIC | lh5801sim `--pc1500` |
| `6502` | 16 bits | `.bin` | 0800h | m6502sim | m6502sim |
| `c64` | 16 bits | `.prg` | 0801h, BASIC's program memory, with a line `10 SYS 2061` | `LOAD` and `RUN` in BASIC | m6502sim `--c64` |
| `6809` | 16 bits | `.bin` | 0800h | m6809sim | m6809sim |
| `8086` | 16 bits | `.bin` | offset 0100h | i86sim | i86sim |
| `dos` | 16 bits | `.com` | offset 0100h of the segment DOS gives | its name at the prompt | i86sim `--dos` |
| `fx890p`, `z1gr` | 16 bits | `.z1` | 2000h, the assembler area | `CLEAR`, `BLOAD` and `CALL 8192` in BASIC | z1sim, with the machine's ROM |
| `hd61700` | 16 bits | `.bin` | 1000h | hd61700sim | hd61700sim |
| `fx870p`, `vx4` | 16 bits | `.bas`, `.pbf` | 1CD0h, the machine-code area | `LOAD` and `RUN` in BASIC, then `MODE110(7376)` | vxsim, with the machine's ROM |

**What the machine gives a program:**

| Platform | Stacks | `EMIT` | Input | BREAK | Words of its own |
|---|---|---|---|---|---|
| `g850` | below the end of the USER area | the ROM's screen, with Forth850's cursor, wrapping and scrolling | `KEY`, `GETKEY`, `INKEY`, `ACCEPT`… | tested on every backward branch ([8.a.6](08a-g850.md#8a6-break)) | the words of [8.a-1](08a-1-g850-words.md), `--float bcd` |
| `z80` | the top of the 64 KB | I/O port 1 | none | none | none |
| `ez80` | E00000h and F00000h | I/O port 1 | none | none | none |
| `ti84ce` | TI-OS's scratch RAM and stack | TI-OS's `PutC` | none | not yet (the ON key) | none |
| `m68k` | E00000h and F00000h | the byte at FFFF01h | none | none | none |
| `ti92p` | in the program, and AMS's stack | AMS's `DrawChar`, 40 columns, scrolling | none | not yet | none |
| `lh5801` | C000h and EFFFh | the byte at F001h in ME1 | none | none | none |
| `pc1500` | in the program | the ROM's `CHAR_OUT`, one line of 26 characters | none | not yet | none |
| `6502` | pages 1 to 3, and down from F000h | the byte at FFF0h | none | none | none |
| `c64` | page 1, and C000h–CFFFh | the KERNAL's `CHROUT`, in PETSCII | none | RUN/STOP, on every backward branch ([8.j.5](08j-c64.md#8j5-break)) | none |
| `8086` | down from F000h, and the end of the segment | I/O port 1 | none | none | none |
| `dos` | the end of the segment | DOS, function 02h | `KEY`, `GETKEY`, `INKEY`, `KEY?`, `ACCEPT` | none (Ctrl-C is DOS's) | cursor and keyboard ([8.l.4](08l-dos.md#8l4-console)) |
| `fx890p`, `z1gr` | the end of the assembler area | the ROM's `INT 41h`, 32 columns, scrolling | `KEY`, `GETKEY`, `INKEY`, `KEY?`, `ACCEPT` | BRK, on every backward branch and in `KEY` ([8.m.6](08m-fx890p.md#8m6-break)) | cursor, keyboard, graphics, sound, time ([8.m.5](08m-fx890p.md#8m5-words-of-its-own)) |
| `hd61700` | down from F000h and FFF0h | the byte at FFF0h | none | none | none |
| `fx870p`, `vx4` | the ROM's user stack (124 cells), and the end of the area | the ROM's, 32 columns, scrolling | `KEY`, `GETKEY`, `INKEY`, `KEY?`, `ACCEPT` | BRK, on every backward branch and in `KEY` ([8.o.6](08o-fx870p.md#8o6-break)) | cursor, keyboard, graphics, sound, `MS` ([8.o.5](08o-fx870p.md#8o5-words-of-its-own)) |

On every platform, a program ends when its entry word returns, at `BYE`, or at an exception that no `CATCH` takes: that one first prints `ERROR n` and a new line through `EMIT` (nothing for -1, -2 and -56, as in Forth850). Then the exit code of the platform runs, and the program returns to its caller.

## 8.2 How a platform works

The code generator writes the same code for every platform of a processor: a `g850` and a `z80` program differ only where the platform says so. A platform is three things.

**1. An entry in the platform table** (`src/platform.c`, the `Platform` structure of `src/platform.h`). It holds:

| Field | What it gives the generated file | `g850` | `ti92p` |
|---|---|---|---|
| `name`, `desc` | the name of `--target`, and its line in `--target help` | `g850` | `ti92p` |
| `cpu` | the processor: the cell, the back end, the runtime modules of `rt/<cpu>/` | `cpu_z80` | `cpu_m68k` |
| `include` | an assembly file the generated file includes; normally none, since the modules define the addresses they call | none | none |
| `head` | lines right after the `org`: a header the machine's loader wants, or the first code to run | none | `movem.l d3-d7/a2-a6,-(sp)`: AMS's registers saved |
| `org` | the default load address (`--org` changes it) | 0100h | 0: AMS relocates it |
| `pad`, `tib` | the addresses of `PAD` and `TIB`; 0 for both: areas of the program (`rt_pad`, `rt_tib`), for a machine that loads programs anywhere | 7B00h, 7C00h | 0, 0 |
| `start` | the start-up lines that set the stacks | `ld sp,(7FFEh)`: the end of the USER area | A6 to the program's data stack, the font set |
| `exit` | the lines run before returning to the caller | 7D00h–7DFFh filled with 0Dh, as Forth850 does | AMS's font back, its registers taken back |
| `brk` | the BREAK test of every backward branch, or none | `in a,(1Fh)` / `add a,a` / `call c,rt_break` | none |
| `ret` | the instruction that returns to the caller, when it is not the processor's usual one (`iret` on the FX-890P) | none | none |
| `model`, `one_segment` | on the 8086: the memory model by default, and whether it is the only one ([4.f.2](04f-8086.md#4f2-segments-and-addresses)) | 0 | 0 |
| `room` | the bytes that the program needs after its own, for the `CLEAR` line that pkforth prints for a `.z1`, and the room that a `.bas` asks for | 0 | 0 |
| `like` | another platform whose runtime modules and prelude it uses (`z1gr`: `fx890p`; `vx4`: `fx870p`) | none | none |

The back end wraps them in what every platform shares: saving the caller's stack pointer, `rt_sp0`, the call of the entry word and `rt_exit` ([4.1](04-runtime-model.md#41-registers-and-stacks)). The routines these lines call are linked in like any other.

**2. Runtime modules of its own,** in `rt/<cpu>/targets/<name>/`: at least `rt_emit`, then `rt_break` if it has a BREAK test, and the routines of its machine words. The linker takes a routine from the processor's shared modules (`rt/<cpu>/`) first, then from the platform's ([10.8](10-processor-optimisations.md#108-the-runtime-routines)), so a platform can only add routines, not replace shared ones. A platform's modules define the ROM addresses they call, with a comment naming each one.

| Platform | Its modules |
|---|---|
| `g850` | `rt/z80/targets/g850/`: `emit.asm` (the terminal), `brk.asm`, `keys.asm`, `inkeys.asm`, `graphics.asm`, `pixels.asm`, `sound.asm`, `files.asm`, `sio.asm`, `printer.asm`, `system.asm`, and `bcd*.asm` (BASIC's numbers) |
| `z80`, `ez80`, `m68k`, `lh5801` | `console.asm`: `rt_emit` |
| `ti84ce` | `console.asm`: `rt_emit` through TI-OS |
| `ti92p` | `console.asm` (`rt_emit` through AMS, the font) and `data.asm` (the data stack, `PAD`, `TIB`) |
| `pc1500` | `console.asm` (`rt_emit` through the ROM, the display) and `data.asm` (the stacks, `PAD`, `TIB`) |
| `6502` | `console.asm` (`rt_emit`) and `data.asm` (the data stack's two arrays) |
| `6809` | `console.asm` (`rt_emit`) |
| `c64` | `console.asm` (`rt_emit` through the KERNAL, BASIC's zero page saved and given back), `brk.asm` and `data.asm` |
| `8086` | `console.asm`: `rt_emit` |
| `dos` | `console.asm` (`rt_emit`, the cursor), `keys.asm`, `system.asm` (`PAD`, `TIB`) |
| `fx890p`, `z1gr` | `rt/8086/targets/fx890p/`: `console.asm` (`rt_emit`, the cursor), `keys.asm`, `pixels.asm` (`POINT`), `system.asm` (the start and the end, BRK, `PAD`, `TIB`) |
| `hd61700` | `console.asm`: `rt_emit` |
| `fx870p`, `vx4` | `rt/hd61700/targets/fx870p/`: `console.asm` (`rt_emit`, the cursor, the calls of the ROM), `keys.asm`, `pixels.asm` (`POINT`), `system.asm` (the start, BRK) |

**3. Forth of its own,** optionally, in `lib/targets/<name>/`: `prelude.fs`, compiled after `lib/prelude.fs` for this platform only, and other files that an option loads. `g850`'s holds the machine words written in Forth (`KEY`, `ACCEPT`, `LINE`, the file and string words), with `bcd.fs` for the float words of `--float bcd`; `dos` has one for `KEY` and `ACCEPT`, and `fx890p` and `fx870p` each one for `KEY`, `ACCEPT`, the graphics and the time words.

All these files are embedded in pkforth when it is built, and found by the platform's name: a new platform registers nothing else.

## 8.3 Machine words

A word that only some platforms have is a **machine word**. Each one names, in `MACHINE_LIST` (`src/ir/prims.h`), the runtime routine it needs; a platform has the word when one of its own modules provides that routine. Words built on them in Forth are in the platform's prelude. So:
- On a platform that does not have it, a program that uses the word does not compile, and the error points at the use, and names the targets that have it: `BATTERY? is only available with --target g850`. A word of another platform's prelude gives the same message (`PAINT is only available with --target g850`).
- A definition that is never called, or whose xt is never taken, is not compiled, so a primitive in it (`X!`, `BEEP`) is not checked: a source file can hold words for several platforms. A word written in a platform's prelude (`LINE`, `OPEN-FILE`) is reported even there.
- A machine word runs only in compiled code: outside definitions, at compile time, it is an error.
- `[DEFINED]` is true for a machine word only on a platform that has it, so one source can use it where it exists and do without elsewhere; `TARGET-G850` and the other constants of [5.a.2](05a-conditional-compilation.md#5a2-what-the-program-is-compiled-for) tell which platform it is compiled for.

How one is compiled is in [chapter 11](11-inside-the-compiler.md).

## 8.4 Simulators

Each processor has a simulator in `pkforth/tools/`, a plain machine that runs a compiled program without the hardware: z80sim, ez80sim, m68ksim, lh5801sim, m6502sim, m6809sim, i86sim and hd61700sim. Two more emulate Casio's machines whole, need their ROM, and have a command line of their own: z1sim, the FX-890P, Z-1 and Z-1GR ([8.m.8](08m-fx890p.md#8m8-testing)), and vxsim, the FX-870P and VX-4 ([8.o.8](08o-fx870p.md#8o8-testing)). The rest of this section is about the eight others. The tests, the fuzzer, the Forth 2012 suite and the benchmarks run on them ([chapter 12](12-testing-the-compiler.md)). Each one is a single C or C++ file, built with the C compiler that builds pkforth: `build.py` builds a simulator when a test script needs it and it is missing or older than its sources, and the Makefile (`make test`, `make check`) builds them all. No ROM is needed.

They take the same command line:

```
NAMEsim [--org ADDR] [--max N] [--dump ADDR LEN]... [--in TEXT | --keys TEXT] [OPTION] prog.bin
```

| Option | Meaning |
|---|---|
| `--org ADDR` | the address the program is loaded at and called at |
| `--max N` | stop after N time units (default 4,000,000,000) |
| `--dump ADDR LEN` | after the run, print LEN bytes of memory from ADDR in hex, on stderr as `dump ADDR BYTES`; may be repeated (up to 32) |
| `--in TEXT` | console input: each read of the console returns the next byte of TEXT, then 0 |
| `--keys TEXT` | the same, for a program compiled with `--playground`, which can wait for a key ([below](#a-keyboard-for-the-plain-machines)); `<N>` in TEXT is the byte N: `--keys "Bob<13>"` |
| `OPTION` | the machine of a platform, run with stand-ins for its ROM: `--ti84ce`, `--ti92p`, `--pc1500`, `--c64` or `--dos` |

Numbers are decimal, or hexadecimal written `FB00h` or `0xFB00` (`--max` is decimal only); a bare `FB00` is not read as hexadecimal.

The machine:
- Memory starts as zeros.
- The program is called like a subroutine, with a return address on a small stack below it: when its final return reaches that address, the machine stops.
- A byte written to the console goes to stdout. There are no interrupts.

At the end, the simulator writes one line on stderr, `NAMEsim: returned states=N` when the program returned, or the reason it stopped (`timeout at ADDR states=N` after `--max`, and the stops of each simulator), then the `--dump` lines. N is the time the program took, in the processor's own unit. The exit status is 0 when the program returned, 1 when it stopped otherwise, 2 for a usage error or a file that cannot be read.

For example, with `prog.fs` holding `: MAIN 1234 PAD ! ." HI" ;`:

```sh
pkforth/pkforth --target z80 prog.fs -o prog.bin
pkforth/tools/z80sim --dump FB00h 2 prog.bin     # HI, then on stderr:
                                                 # z80sim: returned states=…
                                                 # dump FB00 D204
```

### A keyboard for the plain machines

The plain machines have no input words: `KEY` does not compile. With pkforth's option `--playground` they have a keyboard, which is the page of pkforth's playground, or the simulator's `--keys TEXT`:

| Word | Effect |
|---|---|
| `KEY`, `GETKEY` `( -- char )` | wait for a key, without echo: Return is 13, Backspace 8 |
| `KEY?` `( -- flag )` | is there a key to read? |
| `INKEY` `( -- char )` | the key typed, 0 if none |
| `KEY-CLEAR` `( -- )` | forget the keys typed before |
| `ACCEPT` `( c-addr +n1 -- +n2 )` | read a line of at most +n1 characters, up to Return; Backspace erases |

The rest of the program is compiled as without the option. On the other platforms, which have words of their own for their keyboard or none, `--playground` is an error.

The words are in `rt/<cpu>/playground/keys.asm` and `lib/playground/prelude.fs`. They read three registers:

| Register | `z80`, `ez80`, `8086` | `m68k` | `lh5801` (ME1) | `6502`, `hd61700` | `6809` | A read gives |
|---|---|---|---|---|---|---|
| data | port 1 | FFFF01h | F001h | FFF0h | FF00h | the next byte, 0 if there is none; a write prints |
| status | port 2 | FFFF03h | F002h | FFF1h | FF01h | 1 if there is a byte, else 0 |
| wait | port 3 | FFFF05h | F003h | FFF2h | FF02h | the same, and tells the machine that the program waits if there is none |

`KEY` reads the wait register until it gives 1, then the data. In the page, the simulator sleeps meanwhile. In the command, nothing more can come: the run ends with `NAMEsim: waiting for input at ADDR states=N` and the exit status 1. Status and wait exist only with `--keys` and in the page; without, these addresses are as they always were. A program for the page is compiled the same way for the command:

```sh
pkforth/pkforth --target 6502 --playground hello.fs -o hello.bin
pkforth/tools/m6502sim --keys "Bob<13>" hello.bin
```

What the page calls in a simulator, to run a program in slices, is described in `tools/simapi.h`.

### What differs

On each plain machine's page:

| Simulator | Memory | Console | `--org` (default) | N counts | Page |
|---|---|---|---|---|---|
| z80sim | 64 KB | I/O port 1 | 0100h | T-states | [8.b.7](08b-z80.md#8b7-testing) |
| ez80sim | 16 MB | I/O port 1 | 000100h | bus cycles, roughly | [8.c.7](08c-ez80.md#8c7-testing) |
| m68ksim | 16 MB | the byte at FFFF01h | 001000h | clock cycles | [8.e.7](08e-m68k.md#8e7-testing) |
| lh5801sim | 64 KB of ME0, 64 KB of ME1 | the byte at F001h in ME1 | 0100h | cycles | [8.g.7](08g-lh5801.md#8g7-testing) |
| m6502sim | 64 KB | the byte at FFF0h | 0800h | cycles | [8.i.7](08i-6502.md#8i7-testing) |
| m6809sim | 64 KB | the byte at FF00h | 0800h | cycles | [8.p.7](08p-6809.md#8p7-testing) |
| i86sim | 1 MB | I/O port 1 | 0100h, in segment 1000h | clock cycles | [8.k.7](08k-8086.md#8k7-testing) |
| hd61700sim | 64 KB, bank 1 | the byte at FFF0h | 1000h | clock cycles | [8.n.7](08n-hd61700.md#8n7-testing) |

## 8.5 Adding a platform

A new Z80, eZ80, 68000, LH5801, 6502, 6809, 8086 or HD61700 machine takes:
1. an entry in `src/platform.c` (the `Platform` structure of `src/platform.h`): its name and description, its processor (`&cpu_z80`, `&cpu_ez80`, `&cpu_m68k`, `&cpu_lh5801`, `&cpu_6502`, `&cpu_6809`, `&cpu_8086`, `&cpu_80186` or `&cpu_hd61700`), an assembly file to include (normally none), the lines right after the `org`: a header the machine's loader wants or the first code to run (normally none; `ti84ce`: EFh 7Bh; `ti92p`: saving AMS's registers), the load address, `PAD` and `TIB` (0 for both: areas of the program, `rt_pad` and `rt_tib`, for a machine that loads programs anywhere), and the lines of assembly for the start (setting the data stack: IX on the eZ80, A6 on the 68000, U on the LH5801, `zfp` on the 6502, U on the 6809, SI on the 8086, US on the HD61700; SP (S, SS) if the machine's own stack will not do), the exit and the BREAK test (or none), and on the 6502 the first byte of the zero page the program may use; then add it to the `platforms[]` list, which `--target help` prints. The runtime routines these lines name are linked in;
2. a folder `rt/<cpu>/targets/<name>/` with at least `rt_emit` (the character in A on the Z80 and eZ80, keeping BC, DE, HL and IX; in D0 on the 68000, keeping every register; in A on the LH5801, keeping X, Y and U; in A on the 6502, keeping every register and the zero page; in B on the 6809, keeping every register; in AL on the 8086, keeping every register but AX and ES; in `$0` on the HD61700, changing only `$0`, `$1`, `$12` to `$15`, IX, IY and IZ; on the 6502, also `rt_dlo` and `rt_dhi`, the data stack's two arrays, each aligned on a page), `rt_break` if it has a BREAK test, and the routines of the machine words it has (`rt_xy` for the cursor words);
3. optionally a prelude of its own, `lib/targets/<name>/prelude.fs`. The build embeds these files by itself, and pkforth finds them by the platform's name;
4. a page `docs/pkforth/08L-<name>.md` (L the next letter), with the sections of the other platform pages, its line in `docs/_sidebar.md` under chapter 8, and a row in the tables at the top of this chapter and in [8.1](#81-what-differs-between-platforms).

Adding a machine word takes its `PRIM` in `prims.h` with the flag `PF_MACHINE`, an `MCALL(word, "routine")` line in `MACHINE_LIST`, and the routine in the modules of the platforms that have it, following the `MCALL` calling convention ([11.5](11-inside-the-compiler.md#machine-words-internals)).

The front end, the analyser, the optimiser and the code generator need no change. Another processor would add a `Cpu` (`src/cpu.c`: its cell size, byte order and alignment), a back end next to `src/z80/` and its own `rt/<cpu>/`, as the eZ80, the 68000, the LH5801, the 6502, the 6809, the 8086 and the HD61700 did ([11.16](11-inside-the-compiler.md#1116-extending-pkforth)); the target-independent optimisations of [chapter 9](09-optimisations.md) would apply to it unchanged, its back end would be built on the optimising engine that every back end shares ([11.12](11-inside-the-compiler.md#1112-the-back-ends)), and [chapter 10](10-processor-optimisations.md) shows what that engine does, and what each back end adds.
