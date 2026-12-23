# 9.6 TI-84 Plus CE (`--target ti84ce`)

The TI-84 Plus CE (and the TI-83 Premium CE) has an eZ80 at 48 MHz and TI-OS, which runs assembly programs in ADL mode. pkforth compiles for it with the eZ80 back end ([9.5](ez80.md)): 24-bit cells, no floating point yet.

**Untested on a calculator.** The code pkforth writes for this target runs in pkforth's tests on ez80sim, with stand-ins for the four TI-OS routines it calls ([below](#testing-without-a-calculator)). TI-OS itself has not run it.

```sh
pkforth/pkforth --target ti84ce prog.fs           # writes prog.asm
z88dk-z80asm -mez80 -b prog.asm                   # writes prog.bin
python3 pkforth/tools/to8xp.py prog.bin PROG      # writes prog.8xp, program PROG
```

Send `prog.8xp` with TI Connect CE or tilp, then run it from the home screen with `Asm(prgmPROG)` (TI-OS 5.3 and earlier) or from a shell such as Cesium.

## The program

The addresses below are those of CE-Programming's include file, `src/include/ti84pce.inc` in its toolchain; the comments of the generated file name them as `ti.NAME`.

| | |
|---|---|
| Load address | `ti.userMem`, D1A881h. The file starts 2 bytes before it, at D1A87Fh, with EFh 7Bh (`ti.tExtTok`, `ti.tAsm84CeCmp`), which mark an eZ80 program |
| Size | at most 65,230 bytes (what `tools/to8xp.py` accepts, as convbin) |
| `.8xp` | `tools/to8xp.py prog.bin NAME`: a protected program, in the layout convbin writes |

## Start and end

The code after the header:
1. saves SP; the return stack is TI-OS's own (`ti.stackBot`..`ti.stackTop`, 4 KB);
2. turns interrupts off: TI-OS's routines and its interrupt handler want IY to hold `ti.flags` (D00080h), and pkforth's code uses IY;
3. sets IX to D09466h: the data stack grows down through `ti.cmdPixelShadow`, `ti.pixelShadow2` and `ti.pixelShadow`, 25,200 bytes of TI-OS's scratch RAM;
4. clears the screen and puts the cursor at the top left (`ti.ClrScrnFull`, `ti.HomeUp`);
5. calls the entry word.

At the end it puts SP and IY back, clears a pending ON key (`ti.onInterrupt` in `ti.onFlags`), turns interrupts on and returns to TI-OS.

## Memory map

| Address | What |
|---|---|
| D031F6h–D09465h | the data stack, growing down from D09466h |
| D0EA1Fh | `PAD` (256 bytes), in `ti.saveSScreen` |
| D0EB1Fh | `TIB` (256 bytes), in `ti.saveSScreen` |
| D1987Eh–D1A87Dh | the return stack: TI-OS's stack |
| D1A87Fh | the program: header, code, data, runtime routines |

## Console

`rt/ez80/targets/ti84ce/console.asm`. `rt_emit` keeps every register and sets IY to `ti.flags` for TI-OS:
- LF (0Ah, `CR`) calls `ti.NewLine`;
- a form feed (0Ch, `PAGE`) calls `ti.ClrScrnFull` and `ti.HomeUp`;
- any other byte goes to `ti.PutC` as it is, in TI's large font.

There are no input words, no cursor words and no BREAK test (the ON key) yet.

## Testing without a calculator

`ez80sim --ti84ce` loads the program at D1A87Fh, checks the header and starts after it, with IY = `ti.flags` and interrupts on, as TI-OS does. A call to `ti.PutC` writes A to stdout, `ti.NewLine` writes a line feed, and `ti.ClrScrnFull` and `ti.HomeUp` do nothing. Each stand-in first checks that IY holds `ti.flags` and that interrupts are off; if not, the machine stops there (`halt at 0207B8h`). The tests run on it like on the plain eZ80:

```sh
python3 pkforth/tests/run_tests.py --target ti84ce
```

This checks the code pkforth writes around TI-OS: the header, the start and the end, and the console's registers. It cannot check TI-OS itself, the screen or the font.
