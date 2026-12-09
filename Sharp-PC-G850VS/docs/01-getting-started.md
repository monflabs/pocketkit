# 1. Getting started: build, load and run a program

This page takes one program, `examples/asm/ex_hello.asm`, from the Mac to a real PC-G850V(S) and to two emulators with a screen and a keyboard: g800, which can also rehearse the serial transfer, and PockEmul. The program clears the screen, prints `HELLO, G850!` on row 0 and returns.

## What you need

| For | What |
|---|---|
| Building | [z88dk](https://z88dk.org) (`z88dk-z80asm`; the scripts look in `$Z88DK`, then `~/tools/z88dk`, then the PATH) and Python 3; for a Forth program, a C compiler too (pkforth is built on first use) |
| Testing on the computer (optional) | `tools/rt850`, built once as in the main [README](../README.md#quick-start) (a C compiler), and the ROM image ([roms/README.md](../roms/README.md)) |
| A real machine | a PC-G850V or PC-G850VS; a serial cable only for method B below |
| An emulator with a screen | g800 ([section 1.5](#15-hello-world-on-g800), recommended: it emulates the serial port) or PockEmul ([section 1.6](#16-hello-world-on-pockemul)) |

## 1.1 Build

Assemble with z88dk's assembler. Each example includes `g850.inc`, which defines every constant in this guide, and usually `g850mac.inc`, which defines helper macros ([chapter 2.7](02-basics.md#27-the-include-files-and-helper-macros)). The source starts with `org 0100h`, the start of the machine-code area.

The commands in this guide are run from the `Sharp-PC-G850VS/` folder of the repository. `tools/g850build.py` assembles a source (or compiles a Forth `.fs` file with pkforth, then assembles it) and writes every file a transfer needs into `build/`:

```sh
python3 tools/g850build.py examples/asm/ex_hello.asm
# ex_hello: 34 bytes, 0100h-0121h
# wrote build/ex_hello.bin, build/ex_hello.hex, build/ex_hello.txt
# on the machine: MON, then USER01FF (or larger), then load, then G100
```

| File | Contents | Used for |
|---|---|---|
| `NAME.bin` | the raw bytes, for address 0100h | PockEmul's "Load Binary file..." |
| `NAME.hex` | Intel HEX, CR LF line ends, ending with `:00000001FF` | the monitor's `R` command, over a serial cable or from g800's emulated serial port; PockEmul's "Load Intel HEX file..." |
| `NAME.txt` | the bytes in rows of 8, with the checksum the monitor's `D` command shows for each 16-byte block | typing the program in by hand |

The same thing by hand: `z88dk-z80asm -b -Iinc -obuild/prog.bin prog.asm` (with `~/tools/z88dk/bin` in `PATH` and `ZCCCFG=~/tools/z88dk/lib/config`), then `z88dk-appmake +hex --org 0x100 -b build/prog.bin -o build/prog.hex` for Intel HEX. appmake writes the same records as `g850build.py`, but with LF line ends instead of CR LF (compared here; whether the monitor's `R` accepts LF alone was not tried).

`g850build.py` takes `--org ADDR` (hex) for a program assembled at another address than 0100h: give the same address as the source's `org`. For a Forth file, the options after the file name go to pkforth (`--size`, `--dstack N`, …; see pkforth's [command line](../../pkforth/docs/02-command-line.md)).

## 1.2 Test it on the emulator first (optional)

`tools/rt850` runs the real ROM from the command line, and `tools/g850test.py` assembles a program, runs it on rt850 and shows the screen (setup in [tools/README.md](../tools/README.md) and the main [README](../README.md#quick-start)). The program can be anywhere:

```sh
python3 tools/g850test.py examples/asm/ex_hello.asm -v
```

The final screen is printed, with `HELLO, G850!` on row 0, then the result of the call (`returned`, the T-states and the registers) and `ok`. The program runs at 0100h in a machine with `MON USER1FFF` done. `python3 tools/runex.py ex_hello -v` does the same for the kit's own examples, by name. `rt850` has no window and no keyboard; to try a program by hand, use g800 ([section 1.5](#15-hello-world-on-g800)). A program that crashes here would crash the machine too, and on the machine a crash can cost the contents of the memory. [Chapter 2.6](02-basics.md#26-how-the-examples-are-tested) explains how to add `; @expect` lines so the run checks the result by itself.

## 1.3 Where a program can live: the USER area and its limits

| Limit | Value | Source |
|---|---|---|
| Address space for programs | RAM 0000h–7FFFh only; 8000h–FFFFh is ROM. The monitor's `R` skips data aimed at 8000h or above | [2.1](02-basics.md#21-memory-map-seen-by-a-program); HEXRECV code 0E:CFFAh |
| The machine-code (USER) area | 0100h up to the end set with the monitor command `USERxxxx`. Without it the file, TEXT and BASIC areas start at 0100h and will overwrite a loaded program | manual 10.2; chapter 6.1 |
| Largest USER area | the new end must fit in free memory, otherwise MEMORY ERROR. `USER00FF` removes the area; the files move down with it | manual 10.2; chapter 6.1 |
| What else is in RAM | 0000h–00FFh: restart vectors and the autostart area (2.1). 7700h–7FFFh: the system work area and the stack. Use neither | [2.1](02-basics.md#21-memory-map-seen-by-a-program) |
| Stack | the ROM's stack, about 7FF6h–7FF8h on entry ([2.2](02-basics.md#22-building-and-running-a-program)). Keep the program's own use modest and return with SP unchanged | tested |
| What keeps the USER area | NEW leaves it alone (tested on `rt850`: a program line typed, NEW, then `CALL &H100` still runs). Answering Y to "MEMORY CLEAR O.K.?" (after a reset) erases all memory | tested |
| Monitor access | MON is refused when a password is set | manual 10.1 |
| Serial transfer from a PC | needs about 300 bytes of free memory | manual, Appendix A |
| End of a program | `RET`, back to the monitor or to BASIC | manual 10.2 (G) |

`USER01FF` reserves 0100h–01FFh, which is enough for small programs; `g850build.py` prints the smallest page-rounded value. On `build/user.ram`, used by the tests, the area is 0100h–1FFFh (`USER1FFF`).

## 1.4 Hello world on a real PC-G850V(S)

There are three ways to get the bytes into the machine: type them in with the monitor, send them through the 11-pin serial port, or write the source on the machine and use the built-in assembler. Start with:

1. Build: `python3 tools/g850build.py examples/asm/ex_hello.asm`.
2. On the machine, in BASIC (RUN or PRO mode), type `MON` and press RETURN. The screen shows `MACHINE LANGUAGE MONITOR` and the `*` prompt.
3. Type `USER01FF` and RETURN. The machine answers `FREE:0100-01FF`.

**A. Typing it in (no cable).** Tested: this whole sequence was typed into a freshly booted ROM on `rt850`, and it printed the message.

4. Type `S0100` and RETURN. The monitor shows `0100:xx-` (the old byte).
5. Type the bytes from `build/ex_hello.txt`, each followed by RETURN: `3E`, `20`, `06`, `90`, … `30`, `21` (34 bytes). The monitor moves to the next address after each one.
6. Press BREAK to get back to the `*` prompt.
7. Optional check: `D0100` shows the first block with checksum `(DA)` under the address. Compare it with the `D0100 checksum DA` line of `ex_hello.txt`; the next block (`D0110`) should show `BA`.
8. Press CLS, then type `G100` and RETURN. The screen shows `HELLO, G850!` on row 0 and the `*` prompt below it.

Why CLS first: when the program returns, the monitor moves to a new line. If the `*` prompt was on the bottom row, that scrolls the whole screen up and row 0 (the message) disappears; only an empty screen and the prompt remain (seen on g800). CLS puts the prompt back on row 0.

The monitor's `E100` command opens a full-screen hex editor that is quicker for long programs (manual, chapter 10.2).

**B. Through the serial port, with a cable.** Not tested on hardware here: the steps come from the manual and the ROM code, and `tools/sendhex.py` was checked only by sending to a pseudo-terminal. The machine side (`R` receiving `build/ex_hello.hex`) was tested on g800's emulated serial port, and you can rehearse it there first ([section 1.5](#15-hello-world-on-g800)).

What you need:
- A level-converting cable. The 11-pin port carries **inverted TTL-level** RS-232 signals (0 V = mark, 5 V = space), so a PC's serial port or a plain USB-serial adapter cannot be connected directly. Either:
  - Sharp's CE-T800 / CE-T801 cable (RS-232 levels, null-modem wiring built in) plus a USB-to-RS-232 adapter; or
  - an FTDI FT232R USB-to-TTL cable (5 V) with RXD, TXD, RTS and CTS **inverted** once with FTDI's FT_PROG tool, wired: FTDI GND → pin 3, RXD → pin 7 (TXD), TXD → pin 6 (RXD), CTS → pin 4 (RTS), RTS → pin 9 (CTS), and a 10 kΩ resistor between pins 4 and 3 (manual, Appendix A). Pin 1 is the leftmost when looking at the left side of the machine.
- The machine's serial settings, in TEXT mode → `S` (SIO) → `F` (Format). The defaults are 1200 baud, 8 data bits, 1 stop bit, no parity, end of line CR LF, end of file 1A, flow RS/CS (tested in `exf_sioinit.asm`: SIOINIT writes 78EDh = 04h, 78EEh = 82h, 78EFh = 1Ah, 77E5h = 02h). The PC side must match.

Steps, after 1–3 above:

4. Connect the cable. On the Mac, find the adapter with `ls /dev/cu.*` (for example `/dev/cu.usbserial-A10KXYZ`).
5. On the machine, at the `*` prompt, type `R` and RETURN. It waits for data (`R` alone uses the addresses in the records; `R0100` would load at 0100h whatever the records say).
6. On the Mac: `python3 tools/sendhex.py /dev/cu.usbserial-A10KXYZ build/ex_hello.hex`. Add `--baud 9600` if you changed the machine's baud rate, `--noflow` if you set flow to none.
7. When the end record arrives the machine shows the address range it loaded (`INFO:0100-0121` for this program, seen on g800) and the `*` prompt. A checksum error gives I/O DEVICE ERROR (CLS clears it). To give up, hold BREAK until the prompt comes back.
8. Press CLS, then type `G100` and RETURN.

The monitor's `W0100,0121` sends memory back as Intel HEX the same way.

**C. On the machine's assembler.** The built-in assembler (BASIC key with SHIFT: ASMBL) assembles a source written in the TEXT editor into the USER area (manual, chapter 11). Its syntax is not z88dk's (no `include`, `defm`, macros), so the guide's sources cannot be used as they are; only the bytes or a hand translation can.

**Running it from BASIC.** Once the program is in the USER area, `CALL &H100` in RUN mode (or in a program line) runs it too: the message appears on row 0, and BASIC's `>` prompt two rows below (tested on `rt850`). The program stays until the USER area is removed or memory is cleared, so it can be run again at any time.

## 1.5 Hello world on g800

g800 is maruhiro's PC-G850/G815/E200 emulator; `tools/rt850` is built on its Z80 core. Over PockEmul it has two advantages for this guide: it has a **PC-G850VS** model, and it **emulates the serial port from a file**, so the monitor's `R` command receives `build/NAME.hex` exactly as it would over a cable. Its window shows only the LCD; the Mac keyboard is the machine's keyboard.

Tested here on macOS with g800 test version 20250706 and this project's ROM image, with the settings given on the command line (`-machine=PC-G850VS -rom_dir=… -sio_in=…`): steps 3 to 6 below were typed into the emulator, `R` reported `INFO:0100-0121`, and `G100` showed `HELLO, G850!`. The `~/.g800config` edits below set the same values; the `on f9` key change was not tried.

**Install (once).** The author's page is <http://ver0.sakura.ne.jp/pc/index.html#g800> (in Japanese); the source archive there is `g800src_20250727.tgz` at the time of writing. g800 needs SDL2.

```sh
brew install sdl2                       # SDL2 (Homebrew installs it as sdl2-compat)
mkdir -p ~/tools/g800 && cd ~/tools/g800
curl -LO http://ver0.sakura.ne.jp/pc/g800src_20250727.tgz
tar xzf g800src_20250727.tgz            # the source goes in ~/tools/g800/g800 (rt850 has its own copy of the Z80 core)
cd g800 && make                         # clang warns that it ignores -finline-limit: harmless
cp g800config.en ~/.g800config          # English keyboard layout; g800 refuses to start without a config file
```

Then edit `~/.g800config`:
- `machine` → `PC-G850VS`;
- `rom_dir` → the full path of this project's `roms` folder. g800 reads the `base.bin` and `romHH.bin` files there as they are;
- Mac keyboards have no Pause key, which is ON/BREAK in g800: change the line `on	pause` to `on	f9` (any free key).

`ram_path` (`~/.g800user.txt`) is where g800 keeps the RAM when it quits, so a loaded program survives a restart. Every option can also be given on the command line as `-option=value`, for example `-rom_dir=$PWD/roms`.

**Keys.** Letters, digits and RETURN are the Mac keys. F1 = BASIC, F2 = TEXT, Home (fn+← on a laptop) = CLS, Esc = OFF, F9 = ON/BREAK after the edit above, F4 = g800's own menu, F8 = reset. Ctrl+V types the Mac clipboard into the machine, which saves typing for long monitor or BASIC input.

**Run Hello world.**

1. Build: `python3 tools/g850build.py examples/asm/ex_hello.asm`.
2. From the project folder, start g800 with the HEX file as serial input: `~/tools/g800/g800/g800 -sio_in=build/ex_hello.hex`. The title bar shows `IN:` and the file name.
3. The first time, the machine asks `MEMORY CLEAR O.K.? (Y/N)`: press Y. It goes to BASIC (`RUN MODE`).
4. Type `MON` RETURN, then `USER01FF` RETURN: `FREE:0100-01FF`.
5. Type `R` RETURN. g800 sends the file; the monitor answers `INFO:0100-0121` and the `*` prompt.
6. Press CLS (Home), then type `G100` RETURN: `HELLO, G850!` on row 0, `*` below.
7. Optional: F1 (BASIC), CLS, then `CALL &H100` RETURN runs it from BASIC (tested on `rt850`; typing it into g800 was not completed here).

**Shortcut:** `python3 tools/play.py ex_hello` does steps 1 to 5 for you, and works for every example of the kit: see [section 1.7](#17-run-any-example-in-g800-with-playpy).

Notes:
- Give the start address only for programs that never return: `g800 build/prog.hex 100` loads the file, jumps to 0100h at once (without the ROM's start-up) and closes the window when the program returns, so Hello world flashes and disappears. Without the address (`g800 build/prog.hex`) the file is loaded and the machine boots normally, but on the first start the memory clear of step 3 erases it again. `-sio_in` and `R` avoid both problems.
- To load another file without restarting, F4 → `S` (Sio) → `I` selects the serial input file (manual of g800). This menu closed g800 here when tried, so restarting with `-sio_in` is the safer way.
- `-sio_out=FILE` records what the machine sends, for example the monitor's `W0100,0121`.
- g800 also has a pseudo-BASIC and pseudo-monitor for running without a ROM. They are not the Sharp ROM and the guide's examples need the real one: check that the screen says `MACHINE LANGUAGE MONITOR` after `MON` and that `rom_dir` is set.

## 1.6 Hello world on PockEmul

PockEmul (2.10.1 on macOS, ROM files from its `resources/G850V`, see [roms/README.md](../roms/README.md)) offers one G850 model, **Sharp PC-G850V**, which runs the same code. Its G850 does **not** emulate the serial port (the UART code is absent from `g850v.cpp`), so the monitor's `R` command can never receive anything there; use PockEmul's memory editor instead. Not tested here: the steps below come from PockEmul's source and the menu labels of the installed 2.10.1 application. If a label differs in your version, look for the same function.

1. Build: `python3 tools/g850build.py examples/asm/ex_hello.asm`.
2. Start PockEmul. Main menu → **Start a Pocket** → Sharp → **PC-G850V**. Turn it on with ON/BRK (F11 on the Mac keyboard, or right-click → Configuration → Force Turn On).
3. On the pocket, type `MON` RETURN, then `USER01FF` RETURN (`FREE:0100-01FF`). The Mac keyboard types letters, digits and RETURN directly.
4. Main menu → **Advanced Tools** → **Memory** tab (Memory Editor). Select the PC-G850V and the slot **RAM**.
5. **Action ...** → **Load Binary file...** → choose `build/ex_hello.bin`, and enter `100` as the load address. Alternatively **Load Intel HEX file...** with `build/ex_hello.hex`, which carries its own address. Refresh the view and check that 0100h holds `3E 20 06 90`.
6. Back on the pocket, at the `*` prompt press CLS and type `G100` RETURN, or from BASIC `CALL &H100`. `HELLO, G850!` appears on row 0.
7. To keep the program, turn the pocket off: PockEmul saves the RAM to `~/pockemul/sessions/g850v.pkm` and reloads it the next time.

Other ways in: Advanced Tools → **Keyboard** (Keyboard Simulator) can type pasted text into the pocket, for example monitor `S0100` input or a BASIC POKE loader; and right-click → Configuration → **Reset** restarts the CPU without clearing 0100h onward (only the 64-byte `base.bin` is reloaded at 0000h).

## 1.7 Run any example in g800 with play.py

`tools/play.py` runs one of the kit's examples in g800 without typing the program in or sending it over the emulated serial port. It builds the program, puts it in the memory of a booted machine, and starts g800 with that memory. It works for:
- the Forth applications of [`examples/forth/`](../examples/forth/README.md) (a loan table, a Mandelbrot explorer, the Game of Life and more), which it compiles with pkforth;
- the assembly examples of [`examples/asm/`](../examples/asm/README.md), which it assembles with z88dk;
- any `.fs` or `.asm` file of your own, given by its path.

**What you need:** what section 1.1 needs (Python 3, z88dk, a C compiler for rt850, the ROM image from `roms/fetch.py`), and g800 installed as in [section 1.5](#15-hello-world-on-g800). `play.py` looks for g800 at `~/tools/g800/g800/g800`; give another place with `--g800 PATH`. (`play.py` also reads the `G800` environment variable, but `tools/rt850/rtbuild.py` reads the same variable as the folder of g800's *source*, and stops with an error when it points to the program; prefer `--g800`.) It needs `g800config.en`, which is next to g800 in its build folder. You do not need to edit `~/.g800config`: `play.py` writes its own settings.

**Choose and start an example.** From the `Sharp-PC-G850VS/` folder, as every command of this guide:

```sh
python3 tools/play.py              # lists the Forth applications and asks: a number or a name
python3 tools/play.py mandel       # by name
python3 tools/play.py 5            # by its number in the list
python3 tools/play.py ex_hello     # an assembly example; the start of a name is enough if it is unique
python3 tools/play.py my/prog.fs   # your own file
python3 tools/play.py --list       # only the list
```

The script prints the program's size and address range (`mandel: 4110 bytes at 0100h-110Dh, ...`) and opens the g800 window. Click the window so that it gets the keyboard, then:

1. If the machine asks `MEMORY CLEAR O.K.? (Y/N)`, press **N**: the memory, and the program in it, is kept. Y erases it; then `G100` comes straight back to the `*` prompt, as there is nothing to run: close g800 and run `play.py` again, which writes the memory afresh. (g800 does not always ask: once, it started straight in the monitor.)
2. Type `MON` and RETURN: the monitor's `*` prompt.
3. Type `G100` and RETURN: the program runs.

When the program ends it returns to the `*` prompt; `G100` runs it again. Each Forth application's own keys are in the comment at the top of its file and in [examples/forth/README.md](../examples/forth/README.md). The g800 keys are those of section 1.5: F9 is BREAK, Home is CLS, F1 is BASIC, F4 is g800's menu. Close the window to quit.

**What the machine holds.** The memory is that of a machine after a cold boot, with `MON` `USER3FFF` done: the program is at 0100h, its stacks at the end of the USER area (3FFFh), and above 4000h BASIC keeps its free memory, which the file and `CIRCLE`/`PAINT` words need. The largest program that fits is about 15 KB.

**Options.**

| Option | What it does |
|---|---|
| `--list` | Lists the examples and stops. |
| `--g800 PATH` | Uses the g800 at PATH. The environment variable `G800_EXE` does the same. Default: `~/tools/g800/g800/g800`. |
| `--no-run` | Builds everything in `build/play/` but does not start g800. Without g800 installed it still builds the program and the memory image, but not `.g800config` (made from g800's `g800config.en`). |

**Files.** Everything goes in `build/play/` (ignored by git):
- `NAME.asm`, the output of pkforth for a Forth program;
- `g800user.txt`, the memory image, as Intel HEX: g800's RAM file (its `ram_path` setting). g800 saves the memory there again when it quits;
- `.g800config`, g800's settings: `g800config.en` with the model (PC-G850VS), this kit's `roms` folder, that RAM file and F9 as BREAK. g800 reads `./.g800config` first, and the script starts it in `build/play/`, so `~/.g800config` is neither needed nor changed.

**When something goes wrong.**
- `g800 is not at ...`: install g800 (section 1.5) or give `--g800 PATH` (or set `G800_EXE`). Note that `G800` is a different variable: `tools/rt850/rtbuild.py` reads it as the folder of g800's source.
- `'exd' could be: ...` or `no example ...`: the name is not unique, or not found; `--list` shows the Forth applications, [examples/asm/README.md](../examples/asm/README.md) the assembly ones.
- `... does not fit in the USER area`: the program is larger than 0100h-3FFFh with its stacks.
- `pkforth failed` or `assembly failed`: the compiler's or the assembler's message follows.
- Nothing happens after `G100`: many assembly examples are short tests for the guide that leave their result in memory (often at 1F00h) instead of on the screen; the comment at the top of the file says what to look for. The monitor's `D1F00` shows it.
- The program does not stop: F9 (BREAK).

**What was tested.** On macOS: `play.py` with each kind of choice (list, number, name, start of a name, an assembly example, an unknown or ambiguous name), and the memory image it writes, loaded back into `rt850`, on which pressing N, `MON` and `G100` runs the program (mandel drew its view, `Q` returned to the monitor, the program was still in memory). That g800 loads the image from its RAM file comes from g800's source (`loadRAM`, before the boot); g800 was started this way here, but its screen was not checked. Not tried on Linux or Windows.

## 1.8 The same without Python or z88dk: the pocket command

The npm package `@pocketkit/cli` ([`pocketdev/`](../../pocketdev/README.md) in this repository) is a Node.js command, `pocket`, that does this whole page in a project folder of your own. It comes with the compiler, the assembler, rt850 and g800 prebuilt for macOS, Linux and Windows. It also copies in the include files, this guide, the examples and the AI agent skills.

```sh
npm install -g @pocketkit/cli
pocket new hello --lang asm     # src/main.asm, inc/, the guide in .pocket/
cd hello
pocket setup                    # the ROM image and the emulator, once per computer
pocket test -v                  # as in section 1.2
pocket run                      # as in sections 1.5 and 1.7
pocket deploy --port PORT       # as in section 1.4, method B
```

Its programs and test lines are the kit's own: the examples run unchanged.

## Next steps

- [Chapter 2](02-basics.md): the memory map, what a program receives on entry, and how to call the ROM (directly and with far calls).
- [Chapter 3](03-display.md) onwards: the routines by topic; [examples/asm/README.md](../examples/asm/README.md) lists the example programs by topic.
