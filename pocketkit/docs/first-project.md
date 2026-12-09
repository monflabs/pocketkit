# My first Sharp PC-G850VS project

This page goes from an empty computer to a Forth program running on a real PC-G850V or PC-G850VS. The program asks for a number and prints its square. You will:

1. install `pocket`;
2. create the project;
3. test the program on the real ROM, in an emulator, with no machine at hand;
4. change it, and see a test fail and then pass;
5. play with it in the g800 emulator;
6. send it to the real machine over a serial cable, and run it there.

Everything below was run with `pocket` 0.8.0 on macOS, and the output shown is what it printed. Linux and Windows work the same way. On Windows, type `pocket.cmd` in PowerShell (`pocket` works in the Command Prompt).

## What you need

- **Node.js 18 or later** ([nodejs.org](https://nodejs.org)). Nothing else: `pocket` comes with the Forth compiler (pkforth), the assembler (z88dk's z80asm) and two emulators (rt850 and g800), prebuilt for your system.
- **An internet connection, once**, to download the machine's ROM image.
- **For the last step only:** a PC-G850V or PC-G850VS, and a serial cable for its 11-pin port (see [step 8](#8-send-it-to-the-machine)).

## 1. Install pocket

```sh
npm install -g @pocketkit/cli
pocket --version
```

```text
0.8.0
```

npm also installs a second package with the native tools for your system, for example `@pocketkit/darwin-universal` on a Mac. `pocket doctor` checks that everything is in place.

You can also skip the install and type `npx @pocketkit/cli` wherever this page says `pocket`, for example `npx @pocketkit/cli new square`.

## 2. Create the project

```sh
pocket new square
```

```text
Created square for the Sharp PC-G850V / PC-G850VS (forth): src/main.fs
  inc/: 3 written
  .pocket/ (the guide and pkforth's docs): 264 written
  AGENTS.md, CLAUDE.md, .claude/skills/: 4 written
  git: initialized

Next:
  cd square
  pocket setup        # once per computer: the ROM image and the emulator
  pocket test         # build src/main.fs and run its test on the real ROM
  pocket run          # open it in g800
```

A project is a folder with:

```
square/
  pocket.json        the target machine, the main source, and the options of the tools
  src/main.fs        the program
  inc/               include files for assembly (unused by this Forth program)
  .pocket/           the PC-G850VS developer guide and pkforth's guide, to read offline
  AGENTS.md, CLAUDE.md, .claude/skills/   instructions for AI coding agents
  .gitignore         ignores build/, where pocket writes its output
```

`pocket.json` says which machine the project is for. Every `pocket` command reads it:

```json
{
  "target": "g850",
  "main": "src/main.fs",
  "org": "0100",
  "pkforth": [],
  "z80asm": [],
  "test": { "user": "3FFF" },
  "run": { "user": "3FFF" },
  "serial": { "port": null, "baud": 1200, "flow": true },
  "pocketkit": "0.8.0"
}
```

The [`pocket` command's page](../README.md#the-target-and-pocketjson) explains each key. You don't need to change any of them for now.

## 3. Set up the emulator, once

```sh
cd square
pocket setup
```

The first time, it downloads the ROM image, checks its SHA-1, and prepares the emulator's memory snapshots:

```text
Downloading the PC-G850VS ROM image (Sharp's firmware) from the PockEmul project:
  https://raw.githubusercontent.com/matsumo/PockEmul/f151af4e93a3b49fb49500e69f0c60914efa6ae1/resources/G850V/
ROM image: downloaded (/Users/you/.pocketkit/g850/roms)
snapshots: /Users/you/.pocketkit/g850/snapshots/510dec9ff729
ready: pocket test runs programs on the real ROM.
```

The ROM is Sharp's firmware, so it is never distributed with `pocket`. It goes in `~/.pocketkit`, which all your projects share: other projects don't need `pocket setup` again.

## 4. Read the program

`src/main.fs`:

```forth
\ square: asks for a number and prints its square. Test: pocket test src/main.fs
\ The lines below are its test: keys typed (12 RETURN), then what the screen must show.
\ setup keys 2C 2D 28
\ expect text 0 "N? 12"
\ expect text 1 "144"
CREATE BUF 8 ALLOT
: SQUARE ( n -- n*n )  DUP * ;
: READ-NUMBER ( -- n )  BUF 6 ACCEPT  BUF SWAP  0. 2SWAP >NUMBER 2DROP D>S ;
: MAIN  PAGE ." N? " READ-NUMBER CR SQUARE . ;
```

- `\` starts a comment. The first lines are the program's **test lines**. `\ setup keys 2C 2D 28` types keys before the program starts: 2C and 2D are the keys 1 and 2, and 28 is RETURN. Each `\ expect text ROW "TEXT"` says what a row of the screen must show at the end (rows 0 to 5, 24 characters each).
- `CREATE BUF 8 ALLOT` reserves 8 bytes for the text typed.
- `SQUARE` multiplies the number on the stack by itself.
- `READ-NUMBER` reads up to 6 characters with `ACCEPT`, then turns them into a number with `>NUMBER`.
- `MAIN` is where the program starts. It clears the screen (`PAGE`), prints `N? `, reads a number, goes to the next line (`CR`), and prints the square (`.`).

pkforth compiles this into Z80 machine code for the PC-G850VS: no interpreter runs on the machine. Its [quick start](../../pkforth/docs/01-quick-start.md) and [list of words](../../pkforth/docs/05-words.md) say more about the language.

To find the codes of other keys, ask `pocket keys`:

```sh
pocket keys "12"
```

```text
2C 2D
```

## 5. Test it

```sh
pocket test
```

```text
ok    src/main.fs
1/1 passed on rt850
```

`pocket test` compiled `src/main.fs` and ran it on rt850, an emulator that runs the real ROM. It typed `1 2 RETURN`, then checked the screen against the `expect` lines. With `-v` it also shows the screen, the Z80's registers at the end, the size of the program and how long it ran:

```sh
pocket test -v
```

```text
ok    src/main.fs
  +------------------------+
  |N? 12                   |
  |144                     |
  |                        |
  |                        |
  |                        |
  |                        |
  +------------------------+
  call 0100: returned states=1462476 AF=0101 BC=0000 DE=7E00 HL=7DFF IX=0113 IY=0000 SP=7FF4 PC=0000 bank=01 Cy=1 Z=0 iff=0 irq=00/0F
  2164 bytes, 1462476 T-states (0.183 s at 8 MHz)
1/1 passed on rt850
```

`-a` draws the screen pixel by pixel, for programs that draw graphics.

## 6. Change it

Let's make the program print the cube as well. First, write the test: add a third `expect` line, for row 2, and the word `CUBE`:

```forth
\ expect text 2 "CUBE 1728"
```

```forth
: CUBE ( n -- n*n*n )  DUP SQUARE * ;
```

`MAIN` doesn't print the cube yet, so the test fails, and says why:

```text
FAIL  src/main.fs
      line 2: got "", want "CUBE 1728"
0/1 passed on rt850
```

Now change `MAIN`. `DUP` keeps a copy of the number for the cube:

```forth
: MAIN  PAGE ." N? " READ-NUMBER CR
        DUP SQUARE . CR
        ." CUBE " CUBE . ;
```

The whole file is now:

```forth
\ square: asks for a number and prints its square. Test: pocket test src/main.fs
\ The lines below are its test: keys typed (12 RETURN), then what the screen must show.
\ setup keys 2C 2D 28
\ expect text 0 "N? 12"
\ expect text 1 "144"
\ expect text 2 "CUBE 1728"
CREATE BUF 8 ALLOT
: SQUARE ( n -- n*n )  DUP * ;
: CUBE ( n -- n*n*n )  DUP SQUARE * ;
: READ-NUMBER ( -- n )  BUF 6 ACCEPT  BUF SWAP  0. 2SWAP >NUMBER 2DROP D>S ;
: MAIN  PAGE ." N? " READ-NUMBER CR
        DUP SQUARE . CR
        ." CUBE " CUBE . ;
```

```sh
pocket test -v
```

```text
ok    src/main.fs
  +------------------------+
  |N? 12                   |
  |144                     |
  |CUBE 1728               |
  |                        |
  |                        |
  |                        |
  +------------------------+
  call 0100: returned states=1492763 AF=0101 BC=0000 DE=7E00 HL=7DFF IX=0113 IY=0000 SP=7FF4 PC=0000 bank=01 Cy=1 Z=0 iff=0 irq=00/0F
  2216 bytes, 1492763 T-states (0.187 s at 8 MHz)
1/1 passed on rt850
```

`pocket watch` runs the tests again each time you save a source, which is handy while you work. Numbers are 16-bit on the PC-G850VS, from -32768 to 32767: the cube of 32 doesn't fit, and the program prints `CUBE -32768`.

## 7. Play with it in the g800 emulator

rt850 has no window. g800 is an emulator with one: its window shows the machine's screen, and your keyboard is the machine's keyboard.

```sh
pocket run
```

```text
main: 2216 bytes at 0100h-09A7h, in a PC-G850VS with MON USER3FFF done.
In g800:
  1. If it asks MEMORY CLEAR O.K.? (Y/N), press N: Y erases the program.
  2. Type MON and RETURN, then G100 and RETURN.
G100 runs it again. F9 is BREAK, Home is CLS. Close the window to quit.
```

The window opens with the program already in the machine's memory, at address 0100h. In it:

1. If the machine asks `MEMORY CLEAR O.K.? (Y/N)`, press **N**. Y would erase the program.
2. Type `MON` and RETURN. The screen shows `MACHINE LANGUAGE MONITOR` and the `*` prompt.
3. Type `G100` and RETURN: the program starts and shows `N?`.
4. Type a number, for example `7`, and RETURN. It prints `49`, then `CUBE 343`, and goes back to the `*` prompt.

`G100` runs it again. F9 is the machine's BREAK key, and Home (fn+← on a laptop) is CLS. Close the window to quit. `pocket run` writes the emulator's settings and memory in `build/run/`, so each project has its own and your own g800 settings are left alone.

## 8. Send it to the machine

### Build it

```sh
pocket build
```

```text
main: 2216 bytes, 0100h-09A7h
wrote build/main.bin, build/main.hex, build/main.txt, build/main.asm
on the machine: MON, then USER0BFF (or larger), then load, then G100
(this includes 514 bytes for pkforth's stacks; a program that uses files, CIRCLE or PAINT also needs BASIC's free memory above the USER area)
```

The program goes at 0100h in the machine's RAM, in the **USER area**, which the monitor's `USER` command reserves. `USER0BFF` reserves 0100h to 0BFFh: the 2216 bytes of the program, plus the stacks the Forth program uses.

- `build/main.hex` is the program in Intel HEX, the format the machine receives over serial.
- `build/main.txt` is the same bytes as a listing to type in by hand, with checksums. At 2216 bytes that is a lot of typing: use a cable.
- `build/main.asm` is the Z80 assembly pkforth wrote, if you are curious.

### The cable

The PC-G850V(S) has an 11-pin serial port on its left side. Its signals are **inverted TTL levels**, so a PC's serial port or an ordinary USB-serial adapter can't be connected to it directly. Use one of:

- Sharp's **CE-T800** or **CE-T801** cable, with a USB to RS-232 adapter on the computer side;
- or an **FTDI FT232R USB to TTL cable (5 V)**, with its signals inverted once with FTDI's FT_PROG tool and wired to the port. Section [1.4 of the developer guide](../../Sharp-PC-G850VS/docs/01-getting-started.md#14-hello-world-on-a-real-pc-g850vs) gives the wiring.

Plug it in, then list the serial ports:

```sh
pocket ports
```

The adapter is usually named `/dev/cu.usbserial-…` on a Mac, `/dev/ttyUSB0` on Linux, and `COM3` or similar on Windows.

### On the machine: reserve memory and wait for the program

1. Check the serial settings: in TEXT mode, press `S` (SIO), then `F` (Format). The defaults are what `pocket` sends: 1200 baud, 8 data bits, no parity, 1 stop bit, flow RS/CS.
2. In BASIC, type `MON` and RETURN.
3. Type `USER0BFF` and RETURN. The machine answers `FREE:0100-0BFF`.
4. Type `R` and RETURN. The machine waits for the program.

### On the computer: send it

```sh
pocket deploy --port /dev/cu.usbserial-XXXX
```

`pocket deploy` builds the program, prints the steps above as a reminder, and sends `build/main.hex`, showing its progress. When it is done, the machine shows the address range it loaded and the `*` prompt. A transmission error shows `I/O DEVICE ERROR` (CLS clears it). To give up, hold BREAK until the prompt comes back.

To avoid typing the port each time, put it in `pocket.json`: `"serial": { "port": "/dev/cu.usbserial-XXXX", "baud": 1200, "flow": true }`. If you change the machine's baud rate, change `baud` too, or give `--baud`. Without a port, `pocket deploy` only prints the steps.

### Run it

Press CLS, then type `G100` and RETURN. The program asks `N?`: type a number and RETURN.

From BASIC, `CALL &H100` runs it too. The program stays in the machine until the USER area is removed or the memory is cleared, so you can run it again at any time.

The cable transfer has been tested against g800's emulated serial port and a virtual serial port, but not yet with a real cable and a real machine. If something goes wrong there, the developer guide's [section 1.4](../../Sharp-PC-G850VS/docs/01-getting-started.md#14-hello-world-on-a-real-pc-g850vs) has the details.

## Next steps

- `pocket examples list` lists the kit's 193 assembly examples and 11 Forth applications. `pocket examples add NAME` copies one into `examples/`, where `pocket test` and `pocket run` find it. Try `mandel` or `loan`.
- `pocket add NAME` adds another source file to `src/`, with its test lines. `pocket new NAME --lang asm` starts a project in Z80 assembly instead.
- The [pocket command's page](../README.md) lists every command and option.
- pkforth's [guide](../../pkforth/docs/00-introduction.md) covers the language, and its [PC-G850VS words](../../pkforth/docs/05.1-g850-words.md) cover graphics, sound, the keyboard and files.
- The PC-G850VS [developer guide](../../Sharp-PC-G850VS/docs/00-introduction.md) explains the machine and its ROM, for programs in assembly.
