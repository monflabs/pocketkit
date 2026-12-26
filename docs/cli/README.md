# The pocket command

`pocket` (npm package `@pocketkit/cli`) creates and runs projects for pocket computers. Its first target is the Sharp PC-G850V / PC-G850VS, programmed in Z80 assembly, in Forth (pkforth) or in the machine's own BASIC. It needs only Node.js 18 or later. The compiler, the assembler and both emulators come prebuilt for your system.

New to pocket? [My first Sharp PC-G850VS project](first-project.md) goes step by step from installing it to running a Forth program on a real machine.

## Quick start

```sh
npm install -g @pocketkit/cli
pocket new hello              # a Forth project; --lang asm for assembly, --lang basic for BASIC
cd hello
pocket setup                  # once per computer: the ROM image (if you own the machine), the emulator
pocket test                   # builds src/main.fs and checks its test lines on the real ROM
pocket run                    # opens it in the g800 emulator (then MON, G100)
pocket deploy --port /dev/cu.usbserial-XXXX   # sends it to a real machine over serial
```

## Installing

`npm install -g @pocketkit/cli` installs the `pocket` command, and the package of native tools for your system ([below](#the-native-tools)). `pocket --version` prints its version, and `pocket doctor` checks that everything is in place.

On Windows, PowerShell's default execution policy blocks the `pocket.ps1` wrapper that npm installs: type `pocket.cmd` there (the Command Prompt takes `pocket`).

### Without installing: npx

`npx` runs `pocket` without a global install. It downloads `@pocketkit/cli` and its tools package for your system into npm's cache the first time:

```sh
npx @pocketkit/cli new hello
cd hello
npx @pocketkit/cli setup
npx @pocketkit/cli test
npx @pocketkit/cli run
```

`npx @pocketkit/cli@0.8.0 …` pins a version; without one, npx uses the version in its cache, or the latest when there is none (`npx @pocketkit/cli@latest …` checks for a newer one). A project can also install it as a development dependency, so that everyone working on it gets the same version:

```sh
npm install --save-dev @pocketkit/cli
npx pocket test                 # npx finds the project's own pocket first
```

The cache under `~/.pocketkit` (the ROM image and the snapshots) is shared by every way of running `pocket`.

## What a project holds

```
hello/
  pocket.json        the target, the main source, and the tools' options (see below)
  src/main.fs        a first program, with its test lines
  inc/               g850.inc, g850mac.inc, math.inc: the ROM's routines for assembly
  .pocket/           the developer guide and pkforth's docs (read-only, updated by refresh)
  AGENTS.md, CLAUDE.md, .claude/skills/   instructions for AI coding agents
  build/             what build, test and run write (git-ignored)
```

`pocket refresh` updates `inc/`, `.pocket/` and the agent files to the installed version of `@pocketkit/cli`. If you changed one of them, it keeps your version and writes the new one next to it as `NAME.new` (`--force` overwrites instead).

## The target and pocket.json

The target is the pocket computer a project is for. `pocket new` writes it in `pocket.json` (`--target`, `g850` by default, the only target for now), and every other command reads it there: the files a project gets, how its programs are built and tested, the emulator `pocket run` opens, and how `pocket deploy` loads the program on the machine. Outside a project, `--target NAME` picks the target. Inside one, a `--target` other than the project's is an error.

`pocket.json` also holds the options `pocket` passes to the tools. For the g850:

```json
{
  "target": "g850",
  "main": "src/main.fs",
  "org": "0100",
  "pkforth": ["--dstack", "512"],
  "z80asm": ["-DDEBUG=1"],
  "test": { "user": "3FFF" },
  "run": { "user": "3FFF" },
  "serial": { "port": null, "baud": 1200, "flow": true },
  "pocketkit": "0.8.0"
}
```

| Key | Used by |
|---|---|
| `org` | build: the start address (`--org` overrides it) |
| `pkforth` | build, test, and `pocket pkforth`: pkforth's options. pkforth's `--target` is always the project's (`g850`), so a `--target` here is an error. A source's `\ pkforth` lines come after these, then the options after `--` on the command line, where a `--target` compiles for another of pkforth's platforms (`pocket pkforth` only) |
| `z80asm` | build and test of an assembly source: options for its assembler, z88dk's z80asm (pkforth assembles a Forth program itself) |
| `test.user`, `run.user` | the end of the machine's USER area for `pocket test` (Forth) and `pocket run` (`--user` overrides it) |
| `serial` | deploy: the port, the baud rate and RTS/CTS flow control (`--port`, `--baud`, `--noflow` override them) |
| `pocketkit` | the version of `@pocketkit/cli` that made the project |

## Commands

`pocket --help` lists them. FILE is a `.fs`, `.asm` or `.bas` path, with or without its extension (`examples/mandel`), or a name in `src/` or `examples/` (`mandel`); without it, a command uses the `main` of `pocket.json`. [How pocket finds the file](#how-pocket-finds-the-file) gives the rules.

**Project**

| Command | Does |
|---|---|
| `pocket new DIR [--lang forth\|asm\|basic] [--example NAME] [--target g850] [--no-agents] [--no-git]` | a new project (`--example` starts from one of the kit's examples; for a name that is an example in two languages, such as `sieve`, `--lang` picks one) |
| `pocket add NAME [--asm\|--forth\|--basic]` | a new source file in `src/` from the template, with its test lines (by default in the language of `main`); to copy an example, use `pocket examples add NAME` |
| `pocket examples [list \| add NAME… \| add --all] [--asm\|--forth\|--basic]` | copies the kit's tested examples (214 in assembly, 14 Forth applications, 17 BASIC programs) into `examples/`. A name that is an example in two languages, such as `sieve` (Forth and BASIC), copies both; `--forth`, `--basic` or an extension (`sieve.bas`) picks one |
| `pocket refresh [--force]` | updates `inc/`, `.pocket/` and the agent files to this version of `pocket` ([above](#what-a-project-holds)) |

**Programs**

| Command | Does |
|---|---|
| `pocket build [FILE] [--org ADDR] [-- PKFORTH-OPTIONS]` | `build/NAME.bin`, `.hex` and `.txt` (and `.asm` for Forth); prints the size and the `USER` command the machine needs. For BASIC, [below](#basic-programs) |
| `pocket test [FILE…] [-v] [-a] [--user END]` | runs each program on rt850, an emulator that runs the real ROM, and checks its [test lines](#test-lines); without FILE, `main` and every source with test lines. `-v` shows the screen and the registers, `-a` the screen pixel by pixel |
| `pocket run [FILE] [--user END] [--no-run]` | opens the program in g800, already loaded at 0100h (a BASIC program: in BASIC's memory, and read back when the window closes); `--no-run` only prepares it, in `build/run/` |
| `pocket deploy [FILE] [--port P] [--baud N] [--noflow]` | prints the steps for a real machine; with a port, sends the Intel HEX over serial, then the end-of-file byte, with a 20 ms pause after each record for the monitor's `R` ([guide 1.2](../g850/01-running-programs.md#12-loading-a-program)); a BASIC program: its text |
| `pocket receive FILE.bas [--port P] [--baud N] [--noflow] [--force]` | prints the steps for sending the machine's BASIC program; with a port, receives it into FILE.bas |
| `pocket ports` | lists the serial ports (on macOS, the `/dev/cu.*` names to use) |
| `pocket watch [FILE…]` | tests again each time a source changes |

**Tools**

| Command | Does |
|---|---|
| `pocket setup [--own-machine]` | once per computer: the ROM image and the emulator's snapshots ([below](#the-rom-image)) |
| `pocket doctor` | checks the tools, the ROM, the snapshots and the project |
| `pocket keys "TEXT"` | the key codes that type TEXT, for test lines (add 28 for RETURN) |
| `pocket ref NAME\|ADDR [--all]` | a ROM routine, variable or macro: its definition in `inc/` and its place in the guide |
| `pocket clean` | removes `build/` |
| `pocket pkforth -- ARGS` | runs pkforth itself, with the target's `--target` and `pocket.json`'s `pkforth` options before ARGS |
| `pocket home` | shows the cache folder (`~/.pocketkit`) |

### How pocket finds the file

`pocket build`, `test`, `run` and `deploy` take the same FILE argument. pocket tries, in this order, and takes the first match:

1. **No FILE:** the `main` of `pocket.json`, normally `src/main.fs` (or `.asm`, `.bas`).
2. **FILE is a file:** that file, from the current folder: `pocket run examples/mandel.fs`.
3. **FILE with an extension added:** `FILE.fs`, then `FILE.asm`, then `FILE.bas`, from the current folder, then from the project's folder: `pocket run examples/mandel` finds `examples/mandel.fs`.
4. **A name in the project:** the name in `src/`, then in `examples/`, as given and then with `.fs`, `.asm` or `.bas` added: `pocket run mandel` finds `examples/mandel.fs` after `pocket examples add mandel`.
   - If the name is in both folders, pocket stops and asks for the folder: `mandel is in both src/ and examples/: give src/mandel or examples/mandel`.
5. **Nothing found:** `no file FILE`.

Two consequences:
- **The current folder comes first.** Inside `examples/`, `pocket run mandel` takes `examples/mandel.fs` (step 3), even if `src/mandel.fs` exists too.
- **The extensions are tried in a fixed order.** If `mandel.fs` and `mandel.asm` are both there, a name without an extension takes `mandel.fs`: give the extension to take the other one. This is the case after `pocket examples add sieve`, which copies `sieve.fs` and `sieve.bas`: `pocket run sieve` takes the Forth one, `pocket run sieve.bas` the BASIC one.

A name can be in both folders after `pocket add` with an example's name: `pocket add mandel` makes `src/mandel.fs` from the template (the same starter program as `main`), not a copy of the example, and says so. `pocket examples add mandel` copies the example into `examples/`. To be sure which file a command uses, give its folder: `src/mandel` or `examples/mandel`.

pocket 0.8.0 had only steps 1, 2 and 4, and took `src/` without a word when a name was in both folders.

## Test lines

A source says in comments what the program must do; `pocket test` runs it and checks. The languages have the same lines, written their own way.

**Forth**: `\ ` then the line. For example, `pocket new`'s program types 1, 2 and RETURN, then checks two rows of the screen:

```forth
\ setup keys 2C 2D 28
\ expect text 0 "N? 12"
\ expect text 1 "144"
```

`pocket keys "12"` gives the codes `2C 2D`; 28 is RETURN. pkforth's [chapter 7](../pkforth/07-testing-programs.md#72-directives) lists every line: `\ expect text`, `mem`, `pixel`, `out`, `beeps`, `halt` and `size-max`, `\ setup`, `\ pkforth`, `\ error` and `\ floats`, and those for programs meant for several processors.

**Assembly**: `; @` then the line:

| Line | Does |
|---|---|
| `; @expect text R "TEXT"` | screen row R (0–5) shows TEXT, trailing spaces ignored; `; @expect text R C "TEXT"` from column C |
| `; @expect mem ADDR BYTES` | memory at ADDR (hex) holds BYTES (hex) |
| `; @expect reg R VAL` | register `a` … `l`, `bc`, `de`, `hl`, `ix` or `iy` holds VAL (hex), or flag `cy` or `z` is 0 or 1 |
| `; @expect pixel X Y V` | LCD dot (X 0–143, Y 0–47) is V (0 or 1) |
| `; @expect out PORT` | the program wrote to I/O port PORT |
| `; @expect beeps` | the speaker sounded |
| `; @expect halt` | the program stops in HALT, waiting for a key, instead of returning |
| `; @keys 2C 2D 28` | keys pressed one by one whenever the program waits in HALT; code + 80h is with SHIFT |
| `; @setup COMMAND` | an rt850 command, run before the call |
| `; @timer` | lets HALT wait for the 1-second timer, for timed routines |
| `; @jump` | starts the program with a jump, for a program that never returns (with `; @expect halt`) |
| `; @snapshot booted` | starts from a machine with no USER area |
| `; @max N` | the budget in T-states (hex, default 4000000) |

Any comment of the form `; @word …` is read as a test line.

**BASIC**: `' @` then the line, on a line of its own without a number. `' @expect text`, `mem`, `pixel`, `out` and `beeps` are as in assembly, and `' @setup` too; then:

| Line | Does |
|---|---|
| `' @type TEXT` | TEXT, then RETURN, typed when the program waits for input (one line per `INPUT`) |
| `' @keys 2C 2D 28` | key codes, as in assembly |
| `' @max N` | look at the screen after N T-states (hex) even if the program is still running: for a program that loops on purpose |

The test types `RUN` in RUN mode, so rows 0 and 1 show `RUN MODE` and `RUN` until the program clears the screen. Without `@max`, the program must end, or wait for a key, within 10000000h T-states. A BASIC error (`ERROR 21 IN 10`) fails the test, unless an `@expect` line looks for `ERROR`.

## BASIC programs

A `.bas` file is the program as text, one numbered line per line, as you would type it:

```basic
' SQUARE: asks for a number and prints its square
' @type 12
' @expect text 3 20 "144."
10 INPUT "N? ";N
20 PRINT N*N
30 END
```

Blank lines and lines that start with `'` are pocket's: comments and [test lines](#test-lines). They never reach the machine. pocket checks the rest: numbers from 1 to 65279 that go up, no empty line, ASCII only.

The machine's own ROM does the work, in rt850, as on the machine:

- `pocket build` turns the text into the program as BASIC stores it, by the ROM's TEXT > Basic conversion. It writes `build/NAME.bin` (the tokenised program) and `build/NAME.txt` (the text that `deploy` sends), and prints the size and the free memory.
- `pocket test` puts that program in the memory of a machine just reset, types `RUN`, then checks the test lines.
- `pocket run` opens g800 with the program in BASIC's memory, in RUN mode: type `RUN`. When you close the window, g800 saves its memory. If you changed the program there (BASIC key, PRO mode), pocket lists it, again with the ROM, into `build/run/NAME.bas`; copy what you want to keep into your source.

**Examples.** `pocket examples list --basic` lists the kit's 17 BASIC programs, each with its test: games, puzzles, graphics, sound and mathematics, 6 of them by other authors under open licences ([the list and the credits](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/examples/basic/README.md)). `sieve.bas` and the Forth applications `sieve.fs`, `sieve-f.fs` and `sieve-b.fs` are the same program, line for line, to compare the languages and the kinds of numbers: 30.6 s in BASIC; compiled by pkforth, 17.3 s with BASIC's decimal numbers, 1.1 s with floats, 0.19 s with integers ([the measurements](../pkforth/08a-2-g850-performance.md#8a-25-the-sieve-integers-floats-basics-numbers-and-basic)).

**To the machine and back.** The PC-G850V(S) reads and writes BASIC programs as text, in its TEXT mode, over the 11-pin serial cable that `deploy` already uses. Its settings are in TEXT, S (Sio), F (Format): pocket's defaults are the machine's, 1200 baud, 8 bits, 1 stop bit, no parity, end of line CR LF, end of file 1A, line number yes, flow RS/CS.

- `pocket deploy FILE.bas --port P`. On the machine first: TEXT, S (Sio), L (Load), which shows `--- RECEIVING ---`. When the text has arrived, the machine is back in the SIO menu. Then TEXT, B (Basic), B (Basic←text) makes it the BASIC program; `BASIC DELETE OK? (Y)` means there is one already, and Y replaces it. Load replaces the TEXT area (the text editor's lines) without asking.
- `pocket receive FILE.bas --port P`. On the machine: TEXT, B (Basic), T (Text←basic) turns the program into text (Y to `TEXT DELETE OK? (Y)` replaces the TEXT area). Then TEXT, S (Sio), S (Save), once pocket waits. pocket stops at the end-of-file byte and writes FILE.bas, which it will not overwrite without `--force`.

Without `--port`, both commands only print these steps. The lines go as the machine's own Save sends them: the number, then the text, with nothing between (`10INPUT "N? ";N`), CR LF, and 1Ah at the end. A space after the number would stay in the program: Load keeps it, and the conversion keeps it as a byte of the line. What `receive` writes has a space after each number again.

How this was checked: rt850 emulates the machine's 11-pin serial port at the bit level, so pocket's tests run the ROM's own Load and Save. The text `deploy` sends becomes the same program as `build/NAME.bin`, and what Save sends gives the source back (`pocketkit/test/basic.test.mjs`). The bytes `deploy` writes to a serial port, and `receive` reads, were checked through a pseudo-terminal. On a PC-G850VS with an FTDI FT232R cable ([the cable that was tested](#the-cable-that-was-tested)) at 1200 baud, RS/CS flow: `deploy` sent `primes.bas`, which TEXT, B, B converted and `RUN` ran; Text←basic and Save then sent it back, and `receive` wrote its 9 lines. Text←basic lists the lines as the machine does, with a space before some keywords (`N- INT (N/D)`), which does not change the program.

## Talking to the machine over a cable

`pocket deploy` sends a program to a real PC-G850V(S), and `pocket receive` gets a BASIC program back from it. Both go through the machine's 11-pin serial port and a USB cable.

### The cable that was tested

Tested **on macOS only**, with a USB cable made for the PC-G850's 11-pin port. It plugged in and worked as it came. No driver was installed, and nothing was set on the cable.

| | |
|---|---|
| Cable | USB on one end, the PC-G850 series' 11-pin plug on the other |
| Chip | FTDI FT232R, with its signals already set for the machine's inverted TTL levels |
| USB device | `FT232R USB UART`, USB ID 0403:6001 (FTDI) |
| Driver | `AppleUSBFTDI`, the FTDI driver built into macOS (a DriverKit extension) |
| Port name | `/dev/cu.usbserial-A1BSDZOQ` (the suffix is the cable's serial number) |

**Where to get one.** Such cables are sold by hobbyists on eBay and similar marketplaces: search for "PC-G850 USB cable" or "Sharp pocket computer 11-pin USB". Check that the listing names the PC-G850 series and an FTDI FT232R chip. A cable for another chip, or a plain USB to TTL cable, needs a driver or wiring and setting up ([developer guide, 1.2](../g850/01-running-programs.md#12-loading-a-program)).

`pocket ports` lists the cable. On a Mac, use the `/dev/cu.…` name; `pocket ports` gives that one.

What was done with it, on a PC-G850VS, at the machine's default settings (1200 baud, 8 data bits, no parity, 1 stop bit, flow RS/CS):

- `pocket deploy primes.bas`: the program arrived in TEXT mode, TEXT B B made it a BASIC program, and `RUN` printed the primes;
- `pocket receive`: the machine's Save sent the program back, and pocket wrote it as `primes.bas` (9 lines);
- `pocket deploy` of two Forth examples, each loaded by the monitor's `R` from its Intel HEX file, then run with `G100`: mandel (7,104 bytes of HEX, `INFO:0100-0AD5`) and life (17,914 bytes, `INFO:0100-19DA`, sent in 3 min 9 s).

Linux and Windows use the same code, through the `serialport` package, but they have not been tried with a real machine. The FT232R has a built-in driver on Linux (`ftdi_sio`, port `/dev/ttyUSB0`). On Windows the FTDI driver usually installs itself through Windows Update (port `COM3` or similar).

Other cables are possible: the [developer guide, 1.2](../g850/01-running-programs.md#12-loading-a-program) covers Sharp's CE-T800/CE-T801, and wiring an FTDI cable yourself.

### How it works

**The machine has no serial chip for this port.** Its ROM reads the line bit by bit, in software, while it waits in TEXT > Sio > Load or the monitor's `R`. Nothing buffers the bytes. The machine raises its RS/CS line once, when it is ready, and never lowers it to ask the computer to wait. So the computer must send at the right pace and in the right format, or bytes are lost without a word. The machine finds out only later, from a checksum or an unknown line, and stops with `I/O DEVICE ERROR`.

**What pocket sends.**
- **A program in Forth or assembly** goes as an Intel HEX file, for the monitor's `R`. pocket sends one record (one line) at a time. After each line it waits until the line has left the cable, then 20 ms more. The reason: after each record, `R` spends 5.7 ms storing it before it reads the line again, and a byte sent during that time is lost. After the last record pocket sends the end-of-file byte 1Ah, because `R` does not end without it.
- **A BASIC program** goes as text, for TEXT > Sio > Load: each line as its number and its text with nothing in between (`10PRINT A`), CR LF, then 1Ah. Load stores each line as it comes and needs no pause.

**What pocket receives.** `pocket receive` opens the port and waits for TEXT > Sio > Save. It stops at the 1Ah that ends the text, or once the line has been quiet for a while. It writes the lines back as a `.bas` file, in the form `pocket build` reads.

All of these limits were found on the PC-G850VS, then measured in the emulator, which runs the machine's own ROM routines on the same bytes.

### Why use pocket rather than a terminal program

A general serial terminal (CoolTerm, `screen`, minicom, Tera Term) can send a file too. With it you must get all of this right by hand, every time:
- the port settings: 1200 baud, 8N1, RTS/CTS;
- for HEX, a delay after each line (most terminals have a "line delay" setting), and the 1Ah at the end;
- for BASIC, the text form the machine expects: no space after the line number, CR LF line ends, 1Ah at the end;
- the right USER range on the machine, worked out from the program's size.

`pocket` does it in one command, from the project:
- **It builds first,** and `pocket test` has already run the program on the real ROM, in the emulator. What goes over the cable is the program that passed its tests.
- **It knows the formats** above, the pauses and the end byte, for each kind of program.
- **It prints the steps for the machine,** with the USER range this program needs (`USER0CFF` for mandel), then sends.
- **It finds the port:** `pocket ports` lists the serial ports with their `/dev/cu.` names. The `serial` entry of `pocket.json` keeps the port, baud rate and flow, so the next time it is just `pocket deploy`.
- **It brings programs back:** `pocket receive` turns what the machine sends into a source file that `pocket test` can check and `pocket deploy` can send again.

## The ROM image

The PC-G850VS firmware belongs to Sharp, so it is not in this package. `pocket setup` can download it from the PockEmul project at a fixed commit, for owners of the machine: it first asks whether you own a PC-G850V or PC-G850VS, and downloads nothing unless you answer `y`. It then checks the files against known SHA-1 sums and keeps them in `~/.pocketkit/g850/roms`.

- **In a script** (no terminal to ask in), `pocket setup --own-machine` gives the answer; without it, `pocket setup` stops and says so.
- **A dump of your own machine** works too: put `base.bin` and `rom00.bin` to `rom15.bin` in `~/.pocketkit/g850/roms`, or in a folder that `POCKET_ROMS` names, and `pocket setup` uses them without asking. They must match the same sums, those of the image the guide was tested with; the kit's [roms/README.md](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/roms/README.md) says how to dump a machine.
- `POCKETKIT_HOME` moves the whole `~/.pocketkit` folder.

## The native tools

npm installs one of these packages with `@pocketkit/cli`, whichever matches your system:

| Package | System |
|---|---|
| `@pocketkit/darwin-universal` | macOS 11 or later (Apple Silicon and Intel) |
| `@pocketkit/linux-x64`, `@pocketkit/linux-arm64` | Linux with glibc, not Alpine or other musl systems; g800 needs X11 (XWayland under Wayland) |
| `@pocketkit/win32-x64` | Windows 10 or later |

Each one holds:
- `pkforth`, the Forth compiler (MIT);
- `z88dk-z80asm`, z88dk's assembler v2.5 (Artistic License 2.0);
- `rt850`, the headless emulator (MIT, with g800's Z80 core);
- `g800`, maruhiro's emulator (BSD-2-Clause), with SDL2 linked in (zlib).

Their licences are in the package's `LICENSES/` folder. `POCKET_PKFORTH`, `POCKET_Z80ASM`, `POCKET_RT850` and `POCKET_G800` override any of them, and `pocket doctor` shows which copy is used.

Serial transfer uses the `serialport` module, an optional dependency. Without it, `pocket deploy` prints the manual steps.
