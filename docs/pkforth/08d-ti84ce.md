# 8.d TI-84 Plus CE (`--target ti84ce`)

The TI-84 Plus CE (and the TI-83 Premium CE) has an eZ80 at 48 MHz and TI-OS, which runs assembly programs in ADL mode. pkforth compiles for it with the eZ80 back end: 24-bit cells, IEEE floats. Processor: [4.b](04b-ez80.md), [10.b](10b-ez80.md); the plain eZ80 machine is [8.c](08c-ez80.md). [The platform's page](../platforms/ti84ce.md) has the machine's own documentation, its sources and its emulators.

**Untested on a calculator.** The code pkforth writes for this target runs in pkforth's tests on ez80sim, with stand-ins for the four TI-OS routines it calls ([8.d.7](#8d7-testing)). TI-OS itself has not run it.

```sh
pkforth/pkforth --target ti84ce prog.fs -o prog.8xp    # program PROG
```

Send `prog.8xp` with TI Connect CE or tilp, then run it from the home screen with `Asm(prgmPROG)` (TI-OS 5.3 and earlier) or from a shell such as Cesium.

## 8.d.1 The machine

The addresses below are those of CE-Programming's include file, `src/include/ti84pce.inc` in its toolchain; the comments of the generated file name them as `ti.NAME`.

| | |
|---|---|
| CPU | eZ80 at 48 MHz, in ADL mode (24-bit addresses) |
| Screen | 320 × 240 dots; TI-OS writes text in its large font |
| Load address | `ti.userMem`, D1A881h. The file starts 2 bytes before it, at D1A87Fh, with EFh 7Bh (`ti.tExtTok`, `ti.tAsm84CeCmp`), which mark an eZ80 program |
| Program file | `-o prog.8xp` (and `--name NAME`, by default the file's name in capitals, at most 8 characters): a protected program, in the layout convbin writes |

## 8.d.2 Start and end

The code after the header:
1. saves SP in `rt_bsp`; the return stack is TI-OS's own (`ti.stackBot`..`ti.stackTop`, 4 KB);
2. turns interrupts off: TI-OS's routines and its interrupt handler want IY to hold `ti.flags` (D00080h), and pkforth's code uses IY;
3. sets IX to D09466h: the data stack grows down through `ti.cmdPixelShadow`, `ti.pixelShadow2` and `ti.pixelShadow`, 25,200 bytes of TI-OS's scratch RAM; keeps IX in `rt_sp0` and sets HL, the cell under the empty stack, to 0;
4. clears the screen and puts the cursor at the top left (`ti.ClrScrnFull`, `ti.HomeUp`);
5. calls the entry word.

The program ends when the entry word returns, at `BYE`, or at an uncaught exception, which prints `ERROR n` on the screen first. It then puts SP back, sets IY to `ti.flags`, clears a pending ON key (`ti.onInterrupt` in `ti.onFlags`), turns interrupts on and returns to TI-OS.

## 8.d.3 Memory map

| Address | What |
|---|---|
| D031F6h–D09465h | the data stack, growing down from D09466h |
| D0EA1Fh | `PAD` (256 bytes), in `ti.saveSScreen` |
| D0EB1Fh | `TIB` (256 bytes), in `ti.saveSScreen` |
| D1987Eh–D1A87Dh | the return stack: TI-OS's stack |
| D1A87Fh | the program: header, code, data, runtime routines |

## 8.d.4 Console

`rt/ez80/targets/ti84ce/console.asm`. `rt_emit` keeps every register and sets IY to `ti.flags` for TI-OS:
- LF (0Ah, `CR`) calls `ti.NewLine`;
- a form feed (0Ch, `PAGE`) calls `ti.ClrScrnFull` and `ti.HomeUp`;
- any other byte goes to `ti.PutC` as it is, in TI's large font.

There are no input words and no cursor words yet.

## 8.d.5 BREAK

None yet: the ON key is not tested, so a program in an endless loop cannot be stopped from the keyboard.

## 8.d.6 Limits

- **Size:** at most 65,230 bytes (what convbin accepts).
- **The data stack** has 25,200 bytes, the return stack TI-OS's 4 KB; nothing checks their depth.
- No keyboard input, cursor or graphics words, and no BREAK test.

## 8.d.7 Testing

`ez80sim --ti84ce` loads the program at D1A87Fh, checks the header and starts after it, with IY = `ti.flags` and interrupts on, as TI-OS does. A call to `ti.PutC` writes A to stdout, `ti.NewLine` writes a line feed, and `ti.ClrScrnFull` and `ti.HomeUp` do nothing. Each stand-in first checks that IY holds `ti.flags` and that interrupts are off; if not, the machine stops there (`halt at 0207B8h` for `ti.PutC`). The tests run on it like on the plain eZ80 ([chapter 12](12-testing-the-compiler.md)):

```sh
python3 pkforth/tests/run_tests.py --target ti84ce
```

This checks the code pkforth writes around TI-OS: the header, the start and the end, and the console's registers. It cannot check TI-OS itself, the screen or the font.
