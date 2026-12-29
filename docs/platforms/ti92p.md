# TI-92 Plus

Texas Instruments' calculator of 1998 with a QWERTY keyboard, a wide display and symbolic algebra. The TI-89 and the Voyage 200 are the same machine in other cases, with the same system, AMS.

| | |
|---|---|
| Processor | [68000](../processors/m68k.md): 10 MHz on hardware version 1, 12 MHz on version 2 |
| Memory | 256 KB of RAM, 2 MB of flash |
| Display | 240 × 128 dots, black and white |
| Connections | a link port |
| A program | an assembly program variable (`.9xz`), run as `name()` |
| In pkforth | [`--target ti92p`](../pkforth/08f-ti92p.md) |

**Untested here:** no calculator and no AMS ran anything for this page. Its numbers are those of GCC4TI's headers and documentation.

## Memory

| Address | What |
|---|---|
| 000000h–0003FFh | the 68000's vectors, mostly protected against writes |
| 0000C8h | the address of the table of ROM calls |
| 004C00h–005AFFh | the display's memory: 128 lines of 30 bytes, a bit a dot, bit 7 on the left, 1 is black |
| to 03FFFFh | the rest of the RAM: AMS's variables, the stack, the heap |
| 400000h | the flash |
| 600000h, 700000h | the I/O ports |

AMS puts a program anywhere in the heap, so its code must be relocatable: a table in the file says which addresses to correct.

## ROM calls

AMS offers its routines, more than a thousand, by number. The table's address is at 0000C8h; entry n, 4 bytes each, holds the address of routine n:

```
        move.l  $C8,a0
        move.l  n*4(a0),a0
        jsr     (a0)
```

Arguments go on the stack, the last one first, as in C: a `short` or a character as a word. The routine may change D0 to D2, A0 and A1, and the caller removes the arguments. Results are in D0 or A0.

| Number | Name | What it does |
|---|---|---|
| 51h | `ngetchx` | wait for a key: D0 = its code |
| 52h | `kbhit` | is a key waiting? |
| 180h | `GKeyFlush` | forget the keys |
| 18Fh | `FontSetSys` | choose the font: 0 4×6, 1 6×8, 2 8×10; returns the one before |
| 18Bh | `ScrRectScroll` | scroll a rectangle up or down |
| 19Eh | `ClrScr` | clear the screen |
| 1A2h, 1A3h | `PortSet`, `PortRestore` | draw into memory; to the display again |
| 1A4h | `DrawChar` | draw a character: x, y, character, mode |
| 1A7h | `DrawLine` | x0, y0, x1, y1, mode |
| 1A8h | `DrawPix` | a dot: x, y, mode |
| 1A9h | `DrawStr` | a text: x, y, text, mode |

**Key codes:** ASCII; ENTER 13, BACKSPACE 257, CLEAR 263, ESC 264, F1 to F8 268 to 275; the arrows are ← 337, ↑ 338, → 340, ↓ 344 (the TI-89 has others). SHIFT adds 4000h (16384), the green diamond 2000h (8192), 2ND 1000h (4096).

**Direct keyboard access:** interrupt 1, which AMS uses to read the keyboard, takes the keys away from a program that reads the matrix itself: such a program redirects auto-interrupts 1 and 5 first. GCC4TI's [`kbd.h` page](https://debrouxl.github.io/gcc4ti/kbd.html) has the matrix.

## Loading and running

A program file (`.9xz`) is sent by the link port, with TI Connect or TiLP, into a folder, `main` if none is said. `name()` on the home screen runs it. AMS limits the size of an assembly program on hardware version 2: 24 KB from AMS 2.09, 8 KB in some earlier versions.

## Documentation and sources

| Link | What it is | Licence |
|---|---|---|
| [GCC4TI](https://debrouxl.github.io/gcc4ti/) | the C compiler and assembler for the family, the successor of TIGCC. Its documentation describes [AMS's functions by topic](https://debrouxl.github.io/gcc4ti/httigcc.html): [display](https://debrouxl.github.io/gcc4ti/graph.html), [keyboard](https://debrouxl.github.io/gcc4ti/kbd.html), [system](https://debrouxl.github.io/gcc4ti/system.html) | see its page |
| [TI-89 / TI-92 Plus Developer Guide](https://tiplanet.org/modules/archives/downloads2/1446144333/sdk8992pguide.pdf) (PDF) | TI's own guide to AMS, at TI-Planet | TI's |
| [AMS ROM calls](https://www.ticalc.org/archives/files/fileinfo/283/28363.html) | a list of the ROM calls, at ticalc.org | |
| [ticalc.org: TI-92 Plus](https://www.ticalc.org/basics/calculators/ti-92plus.html) | the machine, the versions of its ROM, thousands of programs | |

## Emulators

| Program | What it does |
|---|---|
| [TiEmu](https://github.com/debrouxl/tiemu) ([its old site](http://lpg.ticalc.org/prj_tiemu/)) | TI-89, TI-92, TI-92 Plus, Voyage 200, with a debugger; it needs a ROM, or a system update file of TI's |
| [m68ksim --ti92p](../pkforth/08f-ti92p.md#8f7-testing) | pkforth's, on the command line, for tests: the processor, and stand-ins for the ROM calls a program makes |
