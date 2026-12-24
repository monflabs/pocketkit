# The kit's tools

These are the Python tools of the PC-G850VS kit, in the `Sharp-PC-G850VS/` folder of the [repository](https://github.com/monflabs/pocketkit/tree/main/Sharp-PC-G850VS). They build the guide's examples, test them on an emulator that runs the real ROM, and run them in emulators with a window. The guide itself ([chapter 1](01-running-programs.md) onwards) is about the machine and its ROM, whatever the tools.

For a project of your own, the [`pocket` command](../cli/README.md) does the same jobs with nothing to install but Node.js: `pocket build`, `pocket test` (the same test lines), `pocket run` (g800) and `pocket deploy` (serial). Its tools, rt850 and g800 among them, come prebuilt.

The commands below are run from the `Sharp-PC-G850VS/` folder.

## What they need

- **Python 3.**
- **z88dk's assembler** `z88dk-z80asm`, found in `$Z88DK`, else `~/tools/z88dk`, else the PATH, for assembly sources (pkforth assembles a Forth program itself).
- **A C compiler**, for rt850 and pkforth, which the tools build on first use.
- **The ROM image**, downloaded and checked once by `python3 roms/fetch.py` ([roms/README.md](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/roms/README.md)). It is Sharp's firmware, so it is never in the repository.

[tools/README.md](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/tools/README.md) lists every tool and its options.

## Building: g850build.py

`tools/g850build.py` assembles a source (or compiles a Forth `.fs` file with pkforth, then assembles it) and writes every file a transfer needs into `build/`:

```sh
python3 tools/g850build.py examples/asm/ex_hello.asm
# ex_hello: 34 bytes, 0100h-0121h
# wrote build/ex_hello.bin, build/ex_hello.hex, build/ex_hello.txt
# on the machine: MON, then USER01FF (or larger), then load, then G100
```

The three files are described in [chapter 1](01-running-programs.md), with the ways to load them on the machine.

The same thing by hand: `z88dk-z80asm -b -Iinc -obuild/prog.bin prog.asm` (with `~/tools/z88dk/bin` in `PATH` and `ZCCCFG=~/tools/z88dk/lib/config`), then `z88dk-appmake +hex --org 0x100 -b build/prog.bin -o build/prog.hex` for Intel HEX. appmake writes the same records as `g850build.py`, but with LF line ends instead of CR LF (compared here; whether the monitor's `R` accepts LF alone was not tried).

`g850build.py` takes `--org ADDR` (hex) for a program assembled at another address than 0100h: give the same address as the source's `org`. For a Forth file, the options after the file name go to pkforth (`--size`, `--dstack N`, …; see pkforth's [command line](../pkforth/02-command-line.md)).

## Testing on rt850: g850test.py and runex.py

`tools/rt850` runs the real ROM from the command line, and `tools/g850test.py` assembles a program, runs it on rt850 and shows the screen. The program can be anywhere:

```sh
python3 tools/g850test.py examples/asm/ex_hello.asm -v
```

The final screen is printed, with `HELLO, G850!` on row 0, then the result of the call (`returned`, the T-states and the registers) and `ok`. The program runs at 0100h in a machine with `MON USER1FFF` done. `rt850` has no window and no keyboard; to try a program by hand, use [g800](#g800-the-emulator-with-a-window). A program that crashes here would crash the machine too, and on the machine a crash can cost the contents of the memory.

`; @expect` lines at the top of a source make the run check the result by itself: screen text, memory, registers, pixels, ports. `; @keys` queues key presses first. The directives are listed in the docstring of `tools/runex.py`; the `pocket` command reads the same lines.

**The guide's examples.** Every example of the guide has been run on the real ROM image in `tools/rt850`, a headless emulator built on g800's Z80 core. It models the LCD, the keyboard matrix, the 1-second timer, banking, and a log of port writes. `tools/runex.py` does the rest:
1. assembles each `examples/asm/*.asm`;
2. loads it at 0100h into `build/user.ram`;
3. calls it, with queued key presses if any;
4. reads the LCD memory back as text using the ROM font;
5. checks the `; @expect` lines in the source.

```sh
python3 tools/runex.py            # all examples
python3 tools/runex.py exd -v     # the display examples, with the screen shown
```

The emulator does not model the serial port, printer, cassette or the 11-pin pins (apart from recording what is written to them); [chapter 6](06-memory-files-io.md) marks the routines that could therefore not be tested end to end.

## Sending over serial: sendhex.py

`tools/sendhex.py` sends a file to the machine through a serial adapter, while the monitor waits in `R` ([chapter 1.2](01-running-programs.md#12-loading-a-program), method B):

```sh
python3 tools/sendhex.py /dev/cu.usbserial-A10KXYZ build/ex_hello.hex
```

It sets the port to the machine's default format: 8 data bits, no parity, 1 stop bit, RTS/CTS flow control. Add `--baud 9600` if you changed the machine's baud rate, `--noflow` if you set flow to none. On a Mac, `ls /dev/cu.*` lists the adapters. It uses the standard library's `termios`, so it runs on macOS and Linux, not Windows (`pocket deploy` runs on all three).

It sends the file, then the end-of-file byte 1Ah if the file does not end with it: `R` ends only there. A `.hex` file goes a record at a time, with a 20 ms pause after each line: `R` stores each record before it reads the line again, and a record sent too soon loses its first byte ([1.2](01-running-programs.md#12-loading-a-program)). `pocket deploy` sends the same bytes the same way; with it, the HEX files of the mandel example (7,104 bytes) and the life example (17,914 bytes) loaded on a PC-G850VS through an FTDI cable at 1200 baud. `sendhex.py` itself was checked through a pseudo-terminal: the same bytes as `pocket deploy`.

## g800, the emulator with a window

g800 is maruhiro's PC-G850/G815/E200 emulator; `tools/rt850` is built on its Z80 core. Over PockEmul it has two advantages: it has a **PC-G850VS** model, and it **emulates the serial port from a file**, so the monitor's `R` command receives `build/NAME.hex` exactly as it would over a cable. Its window shows only the LCD; the Mac keyboard is the machine's keyboard.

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

1. Build: `python3 tools/g850build.py examples/asm/ex_hello.asm` ([above](#building-g850buildpy)).
2. From the project folder, start g800 with the HEX file as serial input: `~/tools/g800/g800/g800 -sio_in=build/ex_hello.hex`. The title bar shows `IN:` and the file name.
3. The first time, the machine asks `MEMORY CLEAR O.K.? (Y/N)`: press Y. It goes to BASIC (`RUN MODE`).
4. Type `MON` RETURN, then `USER01FF` RETURN: `FREE:0100-01FF`.
5. Type `R` RETURN. g800 sends the file, as a cable would ([chapter 1.2](01-running-programs.md#12-loading-a-program), method B); the monitor answers `INFO:0100-0121` and the `*` prompt.
6. Press CLS (Home), then type `G100` RETURN: `HELLO, G850!` on row 0, `*` below.
7. Optional: F1 (BASIC), CLS, then `CALL &H100` RETURN runs it from BASIC (tested on `rt850`; typing it into g800 was not completed here).

**Shortcut:** `python3 tools/play.py ex_hello` does steps 1 to 5 for you, and works for every example of the kit: see [play.py](#running-any-example-in-g800-playpy).

Notes:
- Give the start address only for programs that never return: `g800 build/prog.hex 100` loads the file, jumps to 0100h at once (without the ROM's start-up) and closes the window when the program returns, so Hello world flashes and disappears. Without the address (`g800 build/prog.hex`) the file is loaded and the machine boots normally, but on the first start the memory clear of step 3 erases it again. `-sio_in` and `R` avoid both problems.
- To load another file without restarting, F4 → `S` (Sio) → `I` selects the serial input file (manual of g800). This menu closed g800 here when tried, so restarting with `-sio_in` is the safer way.
- `-sio_out=FILE` records what the machine sends, for example the monitor's `W0100,0121`.
- g800 also has a pseudo-BASIC and pseudo-monitor for running without a ROM. They are not the Sharp ROM and the guide's examples need the real one: check that the screen says `MACHINE LANGUAGE MONITOR` after `MON` and that `rom_dir` is set.

## PockEmul

PockEmul (2.10.1 on macOS, ROM files from its `resources/G850V`, see [roms/README.md](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/roms/README.md)) offers one G850 model, **Sharp PC-G850V**, which runs the same code. Its G850 does **not** emulate the serial port (the UART code is absent from `g850v.cpp`), so the monitor's `R` command can never receive anything there; use PockEmul's memory editor instead. Not tested here: the steps below come from PockEmul's source and the menu labels of the installed 2.10.1 application. If a label differs in your version, look for the same function.

1. Build: `python3 tools/g850build.py examples/asm/ex_hello.asm` ([above](#building-g850buildpy)).
2. Start PockEmul. Main menu → **Start a Pocket** → Sharp → **PC-G850V**. Turn it on with ON/BRK (F11 on the Mac keyboard, or right-click → Configuration → Force Turn On).
3. On the pocket, type `MON` RETURN, then `USER01FF` RETURN (`FREE:0100-01FF`). The Mac keyboard types letters, digits and RETURN directly.
4. Main menu → **Advanced Tools** → **Memory** tab (Memory Editor). Select the PC-G850V and the slot **RAM**.
5. **Action ...** → **Load Binary file...** → choose `build/ex_hello.bin`, and enter `100` as the load address. Alternatively **Load Intel HEX file...** with `build/ex_hello.hex`, which carries its own address. Refresh the view and check that 0100h holds `3E 20 06 90`.
6. Back on the pocket, at the `*` prompt press CLS and type `G100` RETURN, or from BASIC `CALL &H100`. `HELLO, G850!` appears on row 0.
7. To keep the program, turn the pocket off: PockEmul saves the RAM to `~/pockemul/sessions/g850v.pkm` and reloads it the next time.

Other ways in: Advanced Tools → **Keyboard** (Keyboard Simulator) can type pasted text into the pocket, for example monitor `S0100` input or a BASIC POKE loader; and right-click → Configuration → **Reset** restarts the CPU without clearing 0100h onward (only the 64-byte `base.bin` is reloaded at 0000h).

## Running any example in g800: play.py

`tools/play.py` runs one of the kit's examples in g800 without typing the program in or sending it over the emulated serial port. It builds the program, puts it in the memory of a booted machine, and starts g800 with that memory. It works for:
- the Forth applications of [`examples/forth/`](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/examples/forth/README.md) (a loan table, a Mandelbrot explorer, the Game of Life and more), which it compiles with pkforth;
- the assembly examples of [`examples/asm/`](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/examples/asm/README.md), which it assembles with z88dk;
- any `.fs` or `.asm` file of your own, given by its path.

**What you need:** what the other tools need ([above](#what-they-need)), and g800 installed as in [its section](#g800-the-emulator-with-a-window). `play.py` looks for g800 at `~/tools/g800/g800/g800`; give another place with `--g800 PATH`. (`play.py` also reads the `G800` environment variable, but `tools/rt850/rtbuild.py` reads the same variable as the folder of g800's *source*, and stops with an error when it points to the program; prefer `--g800`.) It needs `g800config.en`, which is next to g800 in its build folder. You do not need to edit `~/.g800config`: `play.py` writes its own settings.

**Choose and start an example.** From the `Sharp-PC-G850VS/` folder:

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

When the program ends it returns to the `*` prompt; `G100` runs it again. Each Forth application's own keys are in the comment at the top of its file and in [examples/forth/README.md](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/examples/forth/README.md). The g800 keys are [those above](#g800-the-emulator-with-a-window): F9 is BREAK, Home is CLS, F1 is BASIC, F4 is g800's menu. Close the window to quit.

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
- `g800 is not at ...`: install g800 ([above](#g800-the-emulator-with-a-window)) or give `--g800 PATH` (or set `G800_EXE`). Note that `G800` is a different variable: `tools/rt850/rtbuild.py` reads it as the folder of g800's source.
- `'exd' could be: ...` or `no example ...`: the name is not unique, or not found; `--list` shows the Forth applications, [examples/asm/README.md](https://github.com/monflabs/pocketkit/blob/main/Sharp-PC-G850VS/examples/asm/README.md) the assembly ones.
- `... does not fit in the USER area`: the program is larger than 0100h-3FFFh with its stacks.
- `pkforth failed` or `assembly failed`: the compiler's or the assembler's message follows.
- Nothing happens after `G100`: many assembly examples are short tests for the guide that leave their result in memory (often at 1F00h) instead of on the screen; the comment at the top of the file says what to look for. The monitor's `D1F00` shows it.
- The program does not stop: F9 (BREAK).

**What was tested.** On macOS: `play.py` with each kind of choice (list, number, name, start of a name, an assembly example, an unknown or ambiguous name), and the memory image it writes, loaded back into `rt850`, on which pressing N, `MON` and `G100` runs the program (mandel drew its view, `Q` returned to the monitor, the program was still in memory). That g800 loads the image from its RAM file comes from g800's source (`loadRAM`, before the boot); g800 was started this way here, but its screen was not checked. Not tried on Linux or Windows.
