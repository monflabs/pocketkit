# 10. Platforms

pkforth compiles the same Forth for eight machines, chosen with `--target`. A platform is a machine: a processor, and what is around it (a ROM or an operating system, a screen, a keyboard, the memory a program may use). The processor decides the code: the cell size, the registers, the back end ([chapter 4](04-runtime-model.md)). The platform decides the rest: how the program is loaded and started, where its stacks are, how it prints, and which words only it has. This chapter compares them and explains how a platform is built; each one has a page:

| Page | `--target` | Processor | What it is |
|---|---|---|---|
| [10.a PC-G850V and PC-G850VS](10a-g850.md) | `g850` (the default) | Z80 | Sharp's pocket computers: their ROM, screen, keyboard, BREAK key and 132 words of their own ([10.b](10b-g850-words.md)), how fast they run ([10.c](10c-g850-performance.md)) |
| [10.d Plain Z80](10d-z80.md) | `z80` | Z80 | a Z80 with 64 KB of RAM and a console on I/O port 1: pkforth's test machine, emulated by z80sim |
| [10.e Plain eZ80](10e-ez80.md) | `ez80` | eZ80 | the same with an eZ80 in ADL mode and 16 MB: the eZ80 back end's test machine, ez80sim |
| [10.f TI-84 Plus CE](10f-ti84ce.md) | `ti84ce` | eZ80 | a program for TI-OS, packed as a `.8xp`; untested on a calculator |
| [10.g Plain 68000](10g-m68k.md) | `m68k` | 68000 | a 68000 with 16 MB and a console byte at FFFF01h: the 68000 back end's test machine, m68ksim |
| [10.h TI-92 Plus](10h-ti92p.md) | `ti92p` | 68000 | a program for AMS, relocated where AMS loads it, packed as a `.9xz`; untested on a calculator |
| [10.i Plain LH5801](10i-lh5801.md) | `lh5801` | LH5801 | an LH5801 with 64 KB and a console byte at F001h in ME1: the LH5801 back end's test machine, lh5801sim |
| [10.j Sharp PC-1500](10j-pc1500.md) | `pc1500` | LH5801 | machine code called from BASIC, printing on the display through the ROM; untested on a PC-1500 |

`pkforth --target help` lists them. The words of [chapter 5](05-words.md) work on every platform; the words on a platform's page work only there ([10.3](#103-machine-words)).

The four plain machines exist for pkforth's tests: each is the simplest machine its processor can run, emulated by a simulator of pkforth's own ([10.4](#104-simulators)), and the starting point for a real machine on that processor. The four real ones are the PC-G850V and PC-G850VS, whose tests run on rt850, the kit's emulator of the real ROM, and three machines whose tests run on the simulators with stand-ins for the few ROM routines pkforth calls: what pkforth writes around their operating systems is tested, the operating systems themselves are not.

## 10.1 What differs between platforms

**Running a program:**

| Platform | Cells | Program file | Loaded at | Started by | Tested on |
|---|---|---|---|---|---|
| `g850` | 16 bits | `.bin`, `.hex`, `.txt` (`pocket build`) | 0100h, in the USER area | `G100` in the monitor, `CALL &H100` in BASIC | rt850, with the machine's ROM |
| `z80` | 16 bits | `.bin` | 0100h | z80sim | z80sim |
| `ez80` | 24 bits | `.bin` | 000100h | ez80sim | ez80sim |
| `ti84ce` | 24 bits | `.8xp` | D1A87Fh, `ti.userMem` | `Asm(prgmNAME)`, or a shell | ez80sim `--ti84ce` |
| `m68k` | 32 bits | `.bin` | 001000h | m68ksim | m68ksim |
| `ti92p` | 32 bits | `.9xz` | anywhere: AMS relocates it | `name()` on the home screen | m68ksim `--ti92p` |
| `lh5801` | 16 bits | `.bin` | 0100h | lh5801sim | lh5801sim |
| `pc1500` | 16 bits | `.bin` | 40C5h, BASIC's program memory | `CALL &40C5` in BASIC | lh5801sim `--pc1500` |

**What the machine gives a program:**

| Platform | Stacks | `EMIT` | Input | BREAK | Words of its own |
|---|---|---|---|---|---|
| `g850` | below the end of the USER area | the ROM's screen, with Forth850's cursor, wrapping and scrolling | `KEY`, `GETKEY`, `INKEY`, `ACCEPT`… | tested on every backward branch | 132 ([10.b](10b-g850-words.md)), `--float bcd` |
| `z80` | the top of the 64 KB | I/O port 1 | none | none | none |
| `ez80` | E00000h and F00000h | I/O port 1 | none | none | none |
| `ti84ce` | TI-OS's scratch RAM and stack | TI-OS's `PutC` | none | not yet (the ON key) | none |
| `m68k` | E00000h and F00000h | the byte at FFFF01h | none | none | none |
| `ti92p` | in the program, and AMS's stack | AMS's `DrawChar`, 40 columns, scrolling | none | not yet | none |
| `lh5801` | C000h and EFFFh | the byte at F001h in ME1 | none | none | none |
| `pc1500` | in the program | the ROM's `CHAR_OUT`, one line of 26 characters | none | not yet | none |

[4.1](04-runtime-model.md#41-registers-and-stacks) has the stacks' addresses, [4.6](04-runtime-model.md#46-output) what each `EMIT` does, and [4.7](04-runtime-model.md#47-break) the BREAK test.

## 10.2 How a platform works

The code generator writes the same code for every platform of a processor: a `g850` and a `z80` program differ only where the platform says so. A platform is three things.

**1. An entry in the platform table** (`src/platform.c`, the `Platform` structure of `src/platform.h`). It holds:

| Field | What it gives the generated file | `g850` | `ti92p` |
|---|---|---|---|
| `cpu` | the processor: the cell, the back end, the runtime modules of `rt/<cpu>/` | `cpu_z80` | `cpu_m68k` |
| `head` | lines right after the `org`: a header the machine's loader wants, or the first code to run | none | `movem.l d3-d7/a2-a6,-(sp)`: AMS's registers saved |
| `org` | the default load address (`--org` changes it) | 0100h | 0: AMS relocates it |
| `pad`, `tib` | the addresses of `PAD` and `TIB`; 0 for both: areas of the program (`rt_pad`, `rt_tib`), for a machine that loads programs anywhere | 7B00h, 7C00h | 0, 0 |
| `start` | the start-up lines that set the stacks | `ld sp,(7FFEh)`: the end of the USER area | A6 to the program's data stack, the font set |
| `exit` | the lines run before returning to the caller | 7D00h–7DFFh filled with 0Dh, as Forth850 does | AMS's font back, its registers taken back |
| `brk` | the BREAK test of every backward branch, or none | `in a,(1Fh)` / `add a,a` / `call c,rt_break` | none |

The back end wraps them in what every platform shares: saving the caller's stack pointer, `rt_sp0`, the call of the entry word and `rt_exit` ([4.1](04-runtime-model.md#41-registers-and-stacks)). The routines these lines call are linked in like any other.

**2. Runtime modules of its own,** in `rt/<cpu>/targets/<name>/`: at least `rt_emit`, then `rt_break` if it has a BREAK test, and the routines of its machine words. The linker takes a routine from the processor's shared modules (`rt/<cpu>/`) first, then from the platform's ([12.8](12-processor-optimisations.md#128-the-runtime-routines)), so a platform can only add routines, not replace shared ones. The generated file includes no other file: a platform's modules define the ROM addresses they call, with a comment naming each one.

| Platform | Its modules |
|---|---|
| `g850` | `rt/z80/targets/g850/`: `emit.asm` (the terminal), `brk.asm`, `keys.asm`, `inkeys.asm`, `graphics.asm`, `pixels.asm`, `sound.asm`, `files.asm`, `sio.asm`, `printer.asm`, `system.asm`, and `bcd*.asm` (BASIC's numbers) |
| `z80`, `ez80`, `m68k`, `lh5801` | `console.asm`: `rt_emit` |
| `ti84ce` | `console.asm`: `rt_emit` through TI-OS |
| `ti92p` | `console.asm` (`rt_emit` through AMS, the font) and `data.asm` (the data stack, `PAD`, `TIB`) |
| `pc1500` | `console.asm` (`rt_emit` through the ROM, the display) and `data.asm` (the stacks, `PAD`, `TIB`) |

**3. Forth of its own,** optionally, in `lib/targets/<name>/`: `prelude.fs`, compiled after `lib/prelude.fs` for this platform only, and other files that an option loads. Only `g850` has one: `prelude.fs` holds the machine words written in Forth (`KEY`, `ACCEPT`, `LINE`, the file and string words), and `bcd.fs` the float words of `--float bcd`.

All these files are embedded in pkforth when it is built, and found by the platform's name: a new platform registers nothing else.

## 10.3 Machine words

A word that only some platforms have is a **machine word**. Each one names, in `MACHINE_LIST` (`src/ir/prims.h`), the runtime routine it needs; a platform has the word when one of its own modules provides that routine. Words built on them in Forth are in the platform's prelude. So:
- On a platform that does not have it, a program that uses the word does not compile, and the error points at the use: `X! is only available with --target g850`. A word of another platform's prelude gives the same message (`LINE is only available with --target g850`).
- A definition that is never called, or whose xt is never taken, is not compiled, so it is not checked: a source file can hold words for several platforms.
- A machine word runs only in compiled code: outside definitions, at compile time, it is an error.

The details are in [4.8](04-runtime-model.md#machine-words) and [13.5](13-inside-the-compiler.md#machine-words-internals).

## 10.4 Simulators

Each processor has a simulator in `pkforth/tools/`, a plain machine that runs a compiled program without the hardware: z80sim, ez80sim, m68ksim and lh5801sim. The tests, the fuzzer, the Forth 2012 suite and the benchmarks run on them ([chapter 14](14-testing-the-compiler.md)). Each one is a single C or C++ file, built with the C compiler that builds pkforth: `build.py` builds a simulator when a test script needs it and it is missing or older than its sources, and the Makefile (`make test`, `make check`) builds all four. No ROM is needed.

They take the same command line:

```
NAMEsim [--org ADDR] [--max N] [--dump ADDR LEN]... [--in TEXT] [OPTION] prog.bin
```

| Option | Meaning |
|---|---|
| `--org ADDR` | the address the program is loaded at and called at |
| `--max N` | stop after N time units (default 4,000,000,000) |
| `--dump ADDR LEN` | after the run, print LEN bytes of memory from ADDR in hex, on stderr as `dump ADDR BYTES`; may be repeated (up to 32) |
| `--in TEXT` | console input: each read of the console returns the next byte of TEXT, then 0 |
| `OPTION` | the machine of a platform, run with stand-ins for its ROM: `--ti84ce`, `--ti92p` or `--pc1500` |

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

What differs, in each processor's page:

| Simulator | Memory | Console | `--org` (default) | N counts | Page |
|---|---|---|---|---|---|
| z80sim | 64 KB | I/O port 1 | 0100h | T-states | [10.d](10d-z80.md#10d6-z80sim) |
| ez80sim | 16 MB | I/O port 1 | 000100h | bus cycles, roughly | [10.e](10e-ez80.md#10e6-ez80sim) |
| m68ksim | 16 MB | the byte at FFFF01h | 001000h | clock cycles | [10.g](10g-m68k.md#10g7-m68ksim) |
| lh5801sim | 64 KB of ME0, 64 KB of ME1 | the byte at F001h in ME1 | 0100h | cycles | [10.i](10i-lh5801.md#10i8-lh5801sim) |

## 10.5 Adding a platform

A new Z80, eZ80, 68000 or LH5801 machine takes:
1. an entry in `src/platform.c` (the `Platform` structure of `src/platform.h`): its name and description, its processor (`&cpu_z80`, `&cpu_ez80`, `&cpu_m68k` or `&cpu_lh5801`), an assembly file to include (normally none), the lines right after the `org`: a header the machine's loader wants or the first code to run (normally none; `ti84ce`: EFh 7Bh; `ti92p`: saving AMS's registers), the load address, `PAD` and `TIB` (0 for both: areas of the program, `rt_pad` and `rt_tib`, for a machine that loads programs anywhere), and the lines of assembly for the start (setting the data stack: IX on the eZ80, A6 on the 68000, U on the LH5801; SP (S) if the machine's own stack will not do), the exit and the BREAK test (or none); then add it to the `platforms[]` list, which `--target help` prints. The runtime routines these lines name are linked in;
2. a folder `rt/<cpu>/targets/<name>/` with at least `rt_emit` (the character in A on the Z80 and eZ80, keeping BC, DE, HL and IX; in D0 on the 68000, keeping every register; in A on the LH5801, keeping X, Y and U), `rt_break` if it has a BREAK test, and the routines of the machine words it has (`rt_xy` for the cursor words);
3. optionally a prelude of its own, `lib/targets/<name>/prelude.fs`. The build embeds these files by itself, and pkforth finds them by the platform's name;
4. a page `docs/pkforth/10L-<name>.md`, with the next letter L, its line in `docs/_sidebar.md`, and a line in the table above.

Adding a machine word takes its `PRIM` in `prims.h` with the flag `PF_MACHINE`, an `MCALL(word, "routine")` line in `MACHINE_LIST`, and the routine in the modules of the platforms that have it, following the `MCALL` calling convention ([13.5](13-inside-the-compiler.md#machine-words-internals)).

The front end, the analyser, the optimiser and the code generator need no change. Another processor would add a `Cpu` (`src/cpu.c`: its cell size, byte order and alignment), a back end next to `src/z80/` and its own `rt/<cpu>/`, as the eZ80, the 68000 and the LH5801 did ([13.15](13-inside-the-compiler.md#1315-extending-pkforth)); the target-independent optimisations of [chapter 11](11-optimisations.md) would apply to it unchanged, its back end would be built on the optimising engine that every back end shares ([13.11](13-inside-the-compiler.md#1311-the-z80-back-end)), and [chapter 12](12-processor-optimisations.md) shows what that engine does, and what each back end adds.
