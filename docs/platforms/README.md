# Platforms Documentation

One section for each machine that pkforth compiles for: its memory, display, keyboard, the ROM's or system's routines, how machine code is loaded and run, the documentation to be found elsewhere, and the emulators.

| Platform | Processor | RAM | Display | A program is |
|---|---|---|---|---|
| [Sharp PC-G850V/VS](g850.md) | [Z80](../processors/z80.md), 8 MHz | 32 KB | 144 × 48 | machine code at 0100h, called from the monitor or BASIC |
| [Sharp PC-1500 and PC-1500A](pc1500.md) | [LH5801](../processors/lh5801.md), 1.3 MHz | 3.5 or 8.5 KB | 156 × 7 | machine code in BASIC's memory, `CALL` |
| [Casio FX-890P, Z-1 and Z-1GR](fx890p.md) | [80C188EB](../processors/8086.md), 3.7 MHz | 32 or 64 KB | 192 × 32 | a `BLOAD` file at 2000h, `CALL` |
| [Casio FX-870P and VX-4](fx870p.md) | [HD61700](../processors/hd61700.md), 0.9 MHz | 32 KB; 8 or 40 KB | 191 × 32 | BASIC lines that install the code |
| [TI-84 Plus CE](ti84ce.md) | [eZ80](../processors/ez80.md), 48 MHz | 256 KB | 320 × 240, colour | a `.8xp` program |
| [TI-92 Plus](ti92p.md) | [68000](../processors/m68k.md), 10 or 12 MHz | 256 KB | 240 × 128 | a `.9xz` program |
| [Commodore 64](c64.md) | [6510](../processors/6502.md), 1 MHz | 64 KB | 320 × 200, colour | a `.prg` file at 0801h, `RUN` |
| [DOS](dos.md) | [8086 and later](../processors/8086.md) | up to 640 KB | the PC's | a `.COM` file |

**How complete each section is.** The PC-G850V/VS has a whole developer guide of its own, with every routine of its ROM and tested examples. The others are one page each, with the facts one needs first and links to the best documentation we know. What pkforth does on each machine (its console, its words, its limits) is in [chapter 8](../pkforth/08-platforms.md) of its guide.

**Where the facts come from.** Each page names its sources, with their licence. Where a source has no licence, or one that does not allow copying it here, the page only links to it, and states facts (addresses, names, sizes) in its own words. The documentation of a machine that pkforth emulates also has what its ROM showed when it ran in the emulator.

**ROM images** are the makers' property. None is in this repository, and these pages do not link to any: an emulator that needs one takes it from your own machine.

## Emulators

| Emulator | Machines here | Runs on |
|---|---|---|
| [PockEmul](https://pockemul.com) | PC-G850V, PC-1500, FX-890P and about a hundred pocket computers | Windows, macOS, Linux, Android, the browser |
| [g800](http://ver0.sakura.ne.jp/pc/index.html#g800) | PC-G850V/VS | Windows, and from its source |
| [Calc-U](https://calc-u.org/) | PC-1500, PC-1500A, PC-1600 | [its site](https://calc-u.org/1600/) says |
| [z1f9](http://ver0.sakura.ne.jp/pc/index.html#z1) | Z-1, FX-890P | Windows, and from its source |
| [fx870p-emulator](https://m5tea.uk/fx870p-emulator/) | FX-870P, VX-4 | the browser |
| [CEmu](https://ce-programming.github.io/CEmu/) | TI-84 Plus CE | Windows, macOS, Linux |
| [TiEmu](https://github.com/debrouxl/tiemu) | TI-92 Plus and its relatives | Linux, Windows |
| [VICE](https://vice-emu.sourceforge.io) | Commodore 64 | Windows, macOS, Linux |
| [DOSBox Staging](https://www.dosbox-staging.org) | DOS | Windows, macOS, Linux |

pkforth has emulators of its own for its tests: `z1sim` and `vxsim` run the Casios' real ROMs, the kit's `rt850` the PC-G850VS's, and the simulators of the plain processors stand in for the few system routines that a program calls on the other machines. They have no window.
