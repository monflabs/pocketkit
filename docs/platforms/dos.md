# DOS

The system of the IBM PC and its many compatibles, from 1981: MS-DOS, PC DOS, DR-DOS, and today FreeDOS. Pocket and palmtop computers ran it too, such as the HP 95LX and 200LX.

| | |
|---|---|
| Processor | [8086, 8088 and later](../processors/8086.md) |
| Memory | up to 640 KB for programs, in segments of 64 KB |
| Display | 80 × 25 characters, and the graphics modes of the card |
| A program | a `.COM` file: at most about 64 KB, loaded at offset 0100h; or an `.EXE` |
| In pkforth | [`--target dos`](../pkforth/08l-dos.md) |

**Untested here:** no DOS ran anything for this page.

## A .COM program

DOS puts the file at offset 0100h of a free segment, with CS = DS = ES = SS and SP at its end, over a word 0: a `ret` ends the program. The first 256 bytes of the segment are the **program segment prefix**:

| Offset | What |
|---|---|
| 0000h | `INT 20h`, which the `ret` reaches |
| 0002h | the segment after the program's memory |
| 002Ch | the segment of the environment |
| 0080h | the length of the command line, then its text, then 0Dh |

The program has all the free memory. It ends with `mov ax,4C00h` / `int 21h`, whose AL is the exit code, or with `ret`.

## Memory of a PC

| Address | What |
|---|---|
| 00000h | the interrupt vectors, 1 KB |
| 00400h | the BIOS's variables: 0040:006Ch counts 18.2 a second, 0040:0049h is the video mode |
| from about 00600h | DOS, then the programs, to 9FFFFh |
| A0000h | the graphics memory of the EGA and VGA: mode 13h is 320 × 200, a byte a dot |
| B0000h, B8000h | the text memory, monochrome and colour: for each character, its code and its colour |
| F0000h | the BIOS |

## DOS functions

`int 21h`, the function in AH. After most of the newer ones, C = 1 means an error, with its number in AX.

| AH | What it does | Registers |
|---|---|---|
| 01h | wait for a character and show it | returns AL |
| 02h | write a character | DL |
| 06h | direct console: DL = FFh reads without waiting (Z = 1: none), else writes | DL, AL |
| 07h, 08h | wait for a character without showing it; 08h looks at Ctrl-C | returns AL; 0 first for a key that is no character |
| 09h | write a text that ends with `$` | DS:DX |
| 0Ah | read a line | DS:DX, a buffer whose first byte is its size |
| 0Bh | is a character waiting? | returns AL = FFh |
| 25h, 35h | set, read an interrupt vector | AL; DS:DX, ES:BX |
| 2Ch | the time | CH, CL, DH, DL |
| 3Ch, 3Dh, 3Eh | create, open, close a file | DS:DX its name, up to a 0; AX or BX the handle |
| 3Fh, 40h | read, write | BX the handle, CX bytes, DS:DX. 0 is the keyboard, 1 the screen |
| 42h | move in a file | BX, CX:DX, AL |
| 4Ah | give memory back | ES, BX paragraphs |
| 4Ch | end the program | AL |

## BIOS functions

| INT, AH | What it does |
|---|---|
| 10h, 00h | set the video mode AL: 03h text, 13h 320 × 200 in 256 colours |
| 10h, 02h; 03h | set, read the cursor: DH row, DL column, BH page |
| 10h, 0Eh | write a character AL and move on |
| 10h, 0Fh | read the mode: AL, AH columns, BH page |
| 16h, 00h; 01h | wait for a key; look for one (Z = 1: none): AL its character, AH its scan code |
| 1Ah, 00h | CX:DX = the clock, 18.2 a second |

**Scan codes of keys without a character:** ↑ 48h, ↓ 50h, ← 4Bh, → 4Dh, Home 47h, End 4Fh, Page Up 49h, Page Down 51h, Insert 52h, Delete 53h, F1 to F10 3Bh to 44h.

## Documentation

| Link | What it is |
|---|---|
| [Ralf Brown's Interrupt List](https://www.cs.cmu.edu/~ralf/files.html) | every function of DOS, the BIOS and hundreds of programs; [as web pages](http://www.ctyme.com/rbrown.htm) |
| [microsoft/MS-DOS](https://github.com/microsoft/MS-DOS) | the source of MS-DOS 1.25, 2.0 and 4.0, MIT |
| [FreeDOS](https://www.freedos.org) | a free DOS that is still maintained, GPL |
| [NASM](https://www.nasm.us/doc/) | the assembler whose syntax pkforth uses: its manual has a chapter on `.COM` files |

## Emulators

| Program | What it does |
|---|---|
| [DOSBox Staging](https://www.dosbox-staging.org) | DOS and a PC in a window, today's version of DOSBox: `dosbox prog.com` |
| [DOSBox-X](https://dosbox-x.com) | another, that aims at every kind of DOS and PC, GPL-2.0 |
| [86Box](https://github.com/86Box/86Box) | whole PCs from the 8088 to the Pentium, with their real BIOS, GPL-2.0 |
| [MartyPC](https://martypc.net) | the first PCs, cycle by cycle |
| [PCjs](https://www.pcjs.org) | the first PCs in the browser |
| [v86](https://copy.sh/v86/) | a PC in the browser, with FreeDOS ready to start, BSD-2-Clause |
| [js-dos](https://js-dos.com) | DOSBox in the browser, for a web page |
| [i86sim --dos](../pkforth/08l-dos.md#8l7-testing) | pkforth's, on the command line, for tests: the processor, and stand-ins for the functions a program calls |
