# Processors Documentation

One page for each processor that pkforth compiles for: its registers, flags, instructions with their opcodes and timings, its pitfalls, the documentation to be found elsewhere, and the emulators.

| Processor | Data / address bits | Registers | Byte order | Machines here |
|---|---|---|---|---|
| [Z80](z80.md) | 8 / 16 | A, BC, DE, HL and a second set; IX, IY, SP | low byte first | [Sharp PC-G850V/VS](../platforms/g850.md) |
| [eZ80](ez80.md) | 8 / 24 | the Z80's, 24 bits wide | low byte first | [TI-84 Plus CE](../platforms/ti84ce.md) |
| [68000](m68k.md) | 16 / 24 | D0–D7, A0–A7, 32 bits | high byte first | [TI-92 Plus](../platforms/ti92p.md) |
| [LH5801](lh5801.md) | 8 / 16, twice | A; X, Y, U, S | high byte first | [Sharp PC-1500](../platforms/pc1500.md) |
| [6502](6502.md) | 8 / 16 | A, X, Y; S | low byte first | [Commodore 64](../platforms/c64.md) |
| [6809](6809.md) | 8 / 16 | A and B (D); X, Y, U, S; DP | high byte first | none yet |
| [8086 and 80186](8086.md) | 16 / 20 | AX, BX, CX, DX, SI, DI, BP, SP; four segments | low byte first | [DOS](../platforms/dos.md), [Casio FX-890P, Z-1, Z-1GR](../platforms/fx890p.md) |
| [HD61700](hd61700.md) | 8 / 18 | 32 of a byte; IX, IY, IZ, US, SS | low byte first | [Casio FX-870P and VX-4](../platforms/fx870p.md) |

**How much detail.** The LH5801 and the HD61700 are hard to find documentation for, so their pages have every instruction. The 6502 and the 6809 are small enough for full tables. The Z80, the eZ80, the 68000 and the 8086 have excellent manuals: their pages have what one looks up most often, and point to the manuals.

**Where the numbers come from.** The opcodes of the LH5801, HD61700, 6502 and 6809 are those of pkforth's own assembler, which its tests check against other assemblers and disassemblers. The cycles are those of its simulators. Each page names its other sources, and links to them with their licence.

## Trying a processor

- **[The playground](https://monflabs.github.io/pocketkit/playground/)** compiles a Forth program for each of these processors, shows the assembly, and runs it in the browser, instruction by instruction if you like.
- **On your computer**, `python3 pkforth/build.py` builds one simulator for each, in `pkforth/tools/`: `z80sim`, `ez80sim`, `m68ksim`, `lh5801sim`, `m6502sim`, `m6809sim`, `i86sim` and `hd61700sim`. Each runs a program and prints its output and its cycles. [Chapter 12](../pkforth/12-testing-the-compiler.md) of pkforth's guide describes them.
- **Writing assembly for them:** pkforth has an assembler for each processor, for code inside a Forth program ([5.b](../pkforth/05b-embedded-assembler.md)) or for a whole file ([chapter 13](../pkforth/13-the-assembler.md)).

## For several processors

| Link | What it is |
|---|---|
| [bitsavers.org](https://bitsavers.org/) | scans of the makers' data sheets and manuals, by maker |
| [MAME](https://github.com/mamedev/mame) | emulates all of these processors; its sources, in `src/devices/cpu/`, are a description of each |
| [SingleStepTests](https://github.com/SingleStepTests) | tests for the authors of emulators: thousands of cases an instruction, with the state before and after, for the Z80, 68000, 8088, 6502 and others |
| [PockEmul](https://pockemul.com) | an emulator of about a hundred pocket computers, GPL-2.0 |
