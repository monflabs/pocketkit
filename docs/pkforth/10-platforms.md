# 10. Platforms

pkforth compiles the same Forth for several machines, chosen with `--target`. Everything that depends on the machine is described in one page per platform:

| Platform | `--target` | Page |
|---|---|---|
| Sharp PC-G850V and PC-G850VS | `g850` (the default) | [10.1 PC-G850V and PC-G850VS](platforms/g850.md): running a program, memory map, screen, BREAK, the ROM, errors; its words are in [chapter 10.2](platforms/g850-words.md) |
| Plain Z80 with a console on port 1 | `z80` | [10.4 Plain Z80](platforms/z80.md): pkforth's test machine and its emulator, z80sim |
| Plain eZ80 (ADL mode) with a console on port 1 | `ez80` | [10.5 Plain eZ80](platforms/ez80.md): 24-bit cells, the eZ80 back end and its emulator, ez80sim |
| TI-84 Plus CE | `ti84ce` | [10.6 TI-84 Plus CE](platforms/ti84ce.md): an eZ80 program for TI-OS, packed as a `.8xp`; untested on a calculator |
| Plain 68000 with a console byte at FFFF01h | `m68k` | [10.7 Plain 68000](platforms/m68k.md): 32-bit cells, the 68000 back end, its syntax, Motorola's, and its emulator (m68ksim) |
| TI-92 Plus | `ti92p` | [10.8 TI-92 Plus](platforms/ti92p.md): a 68000 program for AMS, relocated by AMS, packed as a `.9xz`; untested on a calculator |
| Plain LH5801 with a console byte at F001h (ME1) | `lh5801` | [10.9 Plain LH5801](platforms/lh5801.md): 16-bit cells, high byte first, the LH5801 back end, its syntax, TASM's, and its emulator (lh5801sim) |
| Sharp PC-1500, PC-1500A | `pc1500` | [10.10 Sharp PC-1500](platforms/pc1500.md): machine code called from BASIC, the display through the ROM; untested on a PC-1500 |

`pkforth --target help` lists them. The words of [chapter 5](05-words.md) work on every platform; the words on a platform's page work only there.

## What differs between platforms

A platform's processor chooses the cell size and the back end ([13.15](13-inside-the-compiler.md#1315-extending-pkforth)): `g850` and `z80` have a Z80 and 16-bit cells, `ez80` and `ti84ce` an eZ80 in ADL mode and 24-bit cells, `m68k` and `ti92p` a 68000 and 32-bit cells, `lh5801` and `pc1500` an LH5801 and 16-bit cells stored high byte first; their pages describe them. Between the two Z80 platforms, the code generator emits the same code, and a platform only adds:

| | `g850` | `z80` |
|---|---|---|
| Default load address | 0100h | 0100h |
| Start-up: set SP | `ld sp,(7FFEh)`, the end of the USER area | `ld sp,0`: the stacks at the top of the 64 KB |
| Memory map | [10.1](platforms/g850.md#memory-map) | [10.4](platforms/z80.md#memory-map) |
| Before returning to the caller | fill 7D00h–7DFFh with 0Dh | nothing |
| BREAK test on backward branches | `in a,(1Fh)` / `add a,a` / `call c,rt_break` | none |
| `PAD`, `TIB` | 7B00h, 7C00h | FB00h, FC00h |
| `EMIT` | Forth850's terminal: a cursor, wrapping, scrolling, control codes | `out (1),a` |
| `PAGE` | clears the screen | sends a form feed (0Ch) |
| Runtime modules of its own | `rt/z80/targets/g850/`: `emit.asm`, `brk.asm`, and the modules of the machine words | `rt/z80/targets/z80/console.asm` |
| Prelude of its own | `lib/targets/g850/prelude.fs`: the machine words written in Forth; `lib/targets/g850/bcd.fs`: the float words of `--float bcd` | none |
| Machine words | 132, marked (G) in [chapter 10.2](platforms/g850-words.md) | none |

The other runtime modules, in `rt/z80/`, are shared by all platforms: multiplication and division, CATCH and THROW, MOVE and FILL, TYPE, the double-cell words, floating point and the uncaught-error message (which prints through `rt_emit`). The linker looks for a routine in the shared modules first, then in the platform's ([12.a.9](12a-z80.md#12a9-runtime-routines-and-linking)).

The generated file includes no other file: a platform's modules define the ROM addresses they call.

## Machine words

A word that only some platforms have is a **machine word**. Each one names, in `MACHINE_LIST` (`src/ir/prims.h`), the runtime routine it needs; a platform has the word when one of its own modules provides that routine. Words built on them in Forth are in the platform's prelude. So:
- On a platform that does not have it, a program that uses the word does not compile, and the error points at the use: `X! is only available with --target g850`. A word of another platform's prelude gives the same message (`LINE is only available with --target g850`).
- A definition that is never called, or whose xt is never taken, is not compiled, so it is not checked: a source file can hold words for several platforms.
- A machine word runs only in compiled code: outside definitions, at compile time, it is an error.

The details are in [4.8](04-runtime-model.md#machine-words) and [13.5](13-inside-the-compiler.md#machine-words-internals).

## Simulators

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
| z80sim | 64 KB | I/O port 1 | 0100h | T-states | [10.4](platforms/z80.md#z80sim) |
| ez80sim | 16 MB | I/O port 1 | 000100h | bus cycles, roughly | [10.5](platforms/ez80.md#ez80sim) |
| m68ksim | 16 MB | the byte at FFFF01h | 001000h | clock cycles | [10.7](platforms/m68k.md#m68ksim) |
| lh5801sim | 64 KB of ME0, 64 KB of ME1 | the byte at F001h in ME1 | 0100h | cycles | [10.9](platforms/lh5801.md#lh5801sim) |

## Adding a platform

A new Z80, eZ80, 68000 or LH5801 machine takes:
1. an entry in `src/platform.c` (the `Platform` structure of `src/platform.h`): its name and description, its processor (`&cpu_z80`, `&cpu_ez80`, `&cpu_m68k` or `&cpu_lh5801`), an assembly file to include (normally none), the lines right after the `org`: a header the machine's loader wants or the first code to run (normally none; `ti84ce`: EFh 7Bh; `ti92p`: saving AMS's registers), the load address, `PAD` and `TIB` (0 for both: areas of the program, `rt_pad` and `rt_tib`, for a machine that loads programs anywhere), and the lines of assembly for the start (setting the data stack: IX on the eZ80, A6 on the 68000, U on the LH5801; SP (S) if the machine's own stack will not do), the exit and the BREAK test (or none); then add it to the `platforms[]` list, which `--target help` prints. The runtime routines these lines name are linked in;
2. a folder `rt/<cpu>/targets/<name>/` with at least `rt_emit` (the character in A on the Z80 and eZ80, keeping BC, DE, HL and IX; in D0 on the 68000, keeping every register; in A on the LH5801, keeping X, Y and U), `rt_break` if it has a BREAK test, and the routines of the machine words it has (`rt_xy` for the cursor words);
3. optionally a prelude of its own, `lib/targets/<name>/prelude.fs`. The build embeds these files by itself, and pkforth finds them by the platform's name;
4. a page `docs/pkforth/platforms/<name>.md`, and a line in the table above.

Adding a machine word takes its `PRIM` in `prims.h` with the flag `PF_MACHINE`, an `MCALL(word, "routine")` line in `MACHINE_LIST`, and the routine in the modules of the platforms that have it, following the `MCALL` calling convention ([13.5](13-inside-the-compiler.md#machine-words-internals)).

The front end, the analyser, the optimiser and the code generator need no change. Another processor would add a `Cpu` (`src/cpu.c`: its cell size, byte order and alignment), a back end next to `src/z80/` and its own `rt/<cpu>/`, as the eZ80, the 68000 and the LH5801 did ([13.15](13-inside-the-compiler.md#1315-extending-pkforth)); the target-independent optimisations of [chapter 11](11-optimisations.md) would apply to it unchanged, its back end would be built on the optimising engine that every back end shares ([13.11](13-inside-the-compiler.md#1311-the-z80-back-end)), and [chapter 12](12-processor-optimisations.md) shows what that engine does, and what each back end adds.
