# TI-84 Plus CE

Texas Instruments' colour graphing calculator of 2015, and its European version, the TI-83 Premium CE: a fast eZ80 with an operating system that descends from the TI-83 Plus's.

| | |
|---|---|
| Processor | [eZ80](../processors/ez80.md), 48 MHz, in ADL mode |
| Memory | 4 MB of flash, 256 KB of RAM, 150 KB of video RAM |
| Display | 320 × 240, 16 bits a dot under TI-OS |
| Connections | USB |
| A program | a `.8xp` file, run with `Asm(prgmNAME)` or a shell |
| In pkforth | [`--target ti84ce`](../pkforth/08d-ti84ce.md) |

**Untested here:** no calculator and no TI-OS ran anything for this page. Its addresses are those of CE-Programming's include file, `ti84pce.inc`.

## Memory

| Address | What |
|---|---|
| 000000h–3FFFFFh | flash: the boot code, TI-OS, applications, archived variables. A write there crashes the calculator |
| D00000h–D3FFFFh | RAM, TI-OS's variables first |
| D1A881h | `userMem`: where an assembly program is loaded and run |
| D40000h–D657FFh | the video RAM |
| E00000h and up | the devices |

| Address | Name | What |
|---|---|---|
| D00080h | `flags` | TI-OS's flags: IY must point here when TI-OS runs |
| D00595h, D00596h | `curRow`, `curCol` | the text cursor |
| D005F8h | `OP1` | the first of TI's floating-point registers |
| D031F6h | `pixelShadow` | scratch memory, 8,400 bytes, and the areas after it |
| D09466h, D0EA1Fh | `plotSScreen`, `saveSScreen` | 21,945 bytes each, free while no graph is shown |
| D1987Eh–D1A87Eh | `stackBot`, `stackTop` | the stack, 4 KB |

## Programs

A program is a protected program variable whose first two bytes are EFh 7Bh. TI-OS copies it to `userMem` and calls it in ADL mode; it returns with `ret`, with IY at `flags` and interrupts on. It holds at most about 64 KB.

**TI removed `Asm(`** from TI-OS: in version 5.5.1 for the [TI-83 Premium CE](https://ticalc.org/archives/news/articles/14/149/149342.html), and from 5.6 on, according to TI's support pages, for the TI-84 Plus CE. A calculator that was updated cannot go back to an older version. Programs then need [arTIfiCE](https://yvantt.github.io/arTIfiCE/), a way to run them. A shell such as [Cesium](https://github.com/mateoconlechuga/cesium) starts them from a menu.

**To send a file:** TI Connect CE, or TiLP, by USB.

## Routines of TI-OS

Reached by a jump table from 020104h, 4 bytes an entry, the same in every version of the system. Call them in ADL mode with IY = D00080h.

| Address | Name | What it does |
|---|---|---|
| 02014Ch | `GetCSC` | A = the scan code of the key pressed, 0 if none |
| 020D8Ch | `GetKey` | wait for a key, with TI-OS's menus: A = its code |
| 0207B8h | `PutC` | write the character A in the large font, and move on |
| 0207C0h | `PutS` | write the text at HL, up to a 0 |
| 0207F0h | `NewLine` | go to the next line, and scroll |
| 020810h | `ClrScrnFull` | clear the screen |
| 020828h | `HomeUp` | the cursor to the top left |
| 020834h | `VPutS` | write a text in the small font |
| 020848h | `RunIndicOff` | hide the busy sign |
| 021A3Ch | `DrawStatusBar` | draw the bar at the top again |
| 021EE0h | `DispHL` | write the number HL |
| 0201C0h, 0201D8h | `FPAdd`, `FPMult` | OP1 + OP2, OP1 × OP2, in TI's decimal floats |
| 02050Ch | `ChkFindSym` | find a variable by the name in OP1 |

**`GetCSC`'s codes:** ↓ 1, ← 2, → 3, ↑ 4, ENTER 9, CLEAR 0Fh, 2ND 36h, MODE 37h, DEL 38h, ALPHA 30h.

## Devices

Reached as memory:

| Address | What |
|---|---|
| E30000h | the display's controller (a PL111): the address of the picture at + 10h, its format at + 18h. 1 to 24 bits a dot; with 8 bits and a palette, two pictures fit in the video RAM |
| F00000h | the interrupt controller |
| F20000h | three timers of 32 bits |
| F30000h | the real-time clock |
| F50000h | the keyboard, scanned by the hardware: a bit a key from F50012h |
| F60024h | the backlight's brightness |

## Speed

The eZ80 waits for the memory most of the time. A read of the RAM takes 4 cycles instead of 1. Calculators before revision M (2019) read the flash in about 10; from revision M on, an 8 KB cache makes most reads take 2 or 3, and a miss about 200.

## Documentation and sources

| Link | What it is | Licence |
|---|---|---|
| [CE-Programming's toolchain](https://ce-programming.github.io/toolchain/) | the C compiler, its libraries (graphics, keys, files), and [a tour of the hardware](https://ce-programming.github.io/toolchain/static/hardware.html) | LGPL-3.0 |
| [WikiTI, the 84+CE](https://wikiti.brandonw.net/index.php?title=Category:84PCE) | memory, ports, [wait states](https://wikiti.brandonw.net/index.php?title=84PCE:Wait_States), and [the include file](https://wikiti.brandonw.net/index.php?title=84PCE:OS:Include_File) | see the site |
| [Cemetech](https://www.cemetech.net) | a forum and programs | |
| [ticalc.org](https://www.ticalc.org/) | the archive of programs for all of TI's calculators | |
| [Texas Instruments' education site](https://education.ti.com/) | the user guides, TI Connect CE | |

## Emulators

| Program | What it does |
|---|---|
| [CEmu](https://ce-programming.github.io/CEmu/) ([source](https://github.com/CE-Programming/CEmu)) | the calculator, with a debugger made for developers; it needs the ROM, which it helps to take from your own calculator |
| [ez80sim --ti84ce](../pkforth/08d-ti84ce.md#8d7-testing) | pkforth's, on the command line, for tests: the processor, and stand-ins for the four routines a program calls |
