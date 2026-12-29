# 8.l DOS (`--target dos`)

A `.COM` program for MS-DOS, PC DOS, FreeDOS and the other systems that run them. pkforth compiles for it with the 8086 back end: 16-bit cells, IEEE floats. Processor: [4.f](04f-8086.md), [10.f](10f-8086.md); the plain 8086 machine is [8.k](08k-8086.md). [The page on DOS](../platforms/dos.md) has the system's functions, its documentation and the emulators.

**Untested under DOS.** The code pkforth writes for this target runs in pkforth's tests on i86sim, which loads the program as DOS does and stands in for the DOS and BIOS functions it calls ([8.l.7](#8l7-testing)). No DOS has run it, nor an emulator of a PC.

```sh
pkforth/pkforth --target dos prog.fs -o prog.com
pkforth/pkforth --target dos --cpu 80186 prog.fs -o prog.com    # for an 80186, a V20 or later
```

`prog.com` is run by its name at DOS's prompt, on a PC or in an emulator such as DOSBox. `-o prog.asm` gives the source, in NASM's syntax.

## 8.l.1 The machine

| | |
|---|---|
| CPU | 8086 or later; with `--cpu 80186`, an 80186, a V20 or later |
| Load address | offset 0100h of a segment that DOS chooses, in CS, DS, ES and SS |
| Stack | SP at the end of the segment, over a word 0: a `ret` there ends the program |
| Output | INT 21h, function 02h; the cursor and the clear screen, INT 10h |
| Input | INT 21h, functions 08h and 0Bh |

## 8.l.2 Start and end

The start-up code is that of [the plain 8086](08k-8086.md#8k2-start-and-end), except for the stacks: the return stack is the one DOS gives, and the data stack starts 2048 bytes below it (`mov si,sp` / `sub si,2048`). The program ends when the entry word returns, at `BYE`, or at an uncaught exception, which prints `ERROR n` first; its `ret` then goes back to DOS.

## 8.l.3 Memory map

Offsets in the program's segment:

| Offset | What |
|---|---|
| 0000h | DOS's program segment prefix (256 bytes): the command line is at 80h, its length first |
| 0100h | the program: code, runtime routines, data |
| after it | `PAD` (256 bytes), then `TIB` (128 bytes) |
| … | the data stack, growing down from 2048 bytes below the return stack's start |
| …FFFFh | the return stack: 2048 bytes |

Everything is in one segment by default. With `--model small` the data and the stacks have their own segment, after the code; DOS gives a `.COM` program all the free memory, so there is room for it on a PC with 640 KB. The `.com` file itself holds at most about 60 KB.

## 8.l.4 Console

`rt/8086/targets/dos/console.asm`. `EMIT` writes through DOS, so a program's output can be redirected to a file. `CR` writes CR and LF. `PAGE` sets the video mode again, which clears the screen.

**Words of its own** ([8.3](08-platforms.md#83-machine-words)):

| Word | Stack | Description |
|---|---|---|
| `KEY` | `( -- char )` | Wait for a key. A key that is no character (an arrow, a function key) is 256 plus the code DOS gives it: 328 is the up arrow. |
| `GETKEY` | `( -- char )` | The same. |
| `INKEY` | `( -- char )` | The key typed, 0 if none. |
| `KEY?` | `( -- flag )` | True if a key waits. |
| `KEY-CLEAR` | `( -- )` | Forget the keys typed before. |
| `ACCEPT` | `( c-addr +n1 -- +n2 )` | Read a line; backspace erases. |
| `AT-XY` | `( x y -- )` | Move the cursor to column x, row y. |
| `X!` `Y!` | `( n -- )` | Set the cursor's column, its row. |
| `X@` `Y@` | `( -- n )` | The cursor's column, its row. |
| `BEEP` | `( -- )` | The bell. |

## 8.l.5 BREAK

No code is compiled on backward branches. DOS itself ends a program at Ctrl-C when it calls DOS for a character or a key.

## 8.l.6 Limits

- **Memory.** The code, the data and the stacks share 64 KB, unless `--model small`. `: MAIN 1 . ;` takes 452 bytes; a program that prints a float (`1.5E F.`) takes 2,448.
- **The stacks.** The return stack has 2 KB, which DOS uses too. Nothing checks the stacks' depth.
- No files, no graphics and no time words: a program can call DOS for them in assembly ([5.b](05b-embedded-assembler.md)), and write to the screen's memory with `!L` ([4.f.2](04f-8086.md#4f2-segments-and-addresses)).

## 8.l.7 Testing

`i86sim --dos prog.com` loads the program at 0100h of a segment, sets the registers as DOS does, and stands in for the functions it calls: INT 21h's 02h, 06h, 07h, 08h, 0Bh, 40h and 4Ch, INT 20h, and INT 10h's 00h, 02h, 03h and 0Fh. `--in TEXT` types the keys; `<N>` in TEXT is the byte N.

```sh
python3 pkforth/tests/run_tests.py --target dos    # pkforth's tests, and tests/dos/
python3 pkforth/tests/suite.py --target dos
```

These tests check the code pkforth writes around DOS, not DOS, the BIOS or the screen.
