# rt850: command-line PC-G850VS ROM runner

`rt850` runs the real ROM on the Z80 core of maruhiro's **g800** emulator (BSD licence). It has no display window and reads its commands from stdin, which makes it suitable for testing ROM routines from scripts.

## Build

rt850 is built on g800's Z80 core: `z80.c`, `z80.h` and `z80memory.h`, unchanged, are in `g800/` here with g800's licence (`g800/LICENSE.txt`, 2-clause BSD). They come from maruhiro's source archive `g800src_20250727.tgz` (SHA-256 `e84838e825efa0b9a7e37fec01731429276ff87b494252b575435337405616bf`) on the author's page, <http://ver0.sakura.ne.jp/pc/index.html#g800> (in Japanese). `make G800=dir` (or the environment variable `G800`) builds with another copy.

```sh
python3 rtbuild.py         # any system: rt850, then ../../build/booted.ram and user.ram
python3 rtbuild.py clean   # remove rt850 and z80fix.c
```

From the kit's folder the same is `python3 tools/rt850/rtbuild.py`. `rtbuild.py` uses the C compiler that `pkforth/build.py` finds: `$CC`, `cc`, `gcc`, `clang` or `cl`, or Visual Studio's on Windows. It rebuilds rt850 only when a source is newer, and the snapshots only when rt850 is newer than them; the ROM image must be in `../../roms` (`python3 roms/fetch.py`). On macOS and Linux the Makefile and `mkboot.sh` do the same:

```sh
make
./mkboot.sh      # cold boot, answer "MEMORY CLEAR O.K.?" with Y, save ../../build/booted.ram,
                 # then reserve 0100-1FFF like MON USER1FFF and save ../../build/user.ram
```

The full g800 archive also builds g800 itself (`make` there, with SDL2 installed), an emulator with a window and a keyboard that runs the real ROM interactively; [The kit's tools](../../../docs/g850/tools.md#g800-the-emulator-with-a-window) sets it up.

### The CPI/CPD fix

g800's `z80.c` sets the flags of `cpi`, `cpd`, `cpir` and `cpdr` wrongly. It sets carry and P/V from the subtraction. A real Z80 leaves carry unchanged and sets P/V when BC is not 0 after the decrement. A loop like `cpi` / `jp pe,loop` therefore stops after one byte. Forth850's parser is such a loop: under the unpatched core, every word was cut after its first character.

The Makefile and `rtbuild.py` write a corrected copy, `z80fix.c` (generated, not committed), and build with it. The files in `g800/` are left unchanged. The patch matches four identical lines; if a newer g800 changes them, `make` stops with "CPI/CPD patch did not apply". The g800 emulator itself still has the bug, so Forth850 does not run correctly in g800 either.

## What it emulates

| Part | Behaviour |
|---|---|
| Memory | 32 KB RAM; bank 0 at 8000; switchable bank at C000 (ports 69h/19h); `base.bin` at 0000 |
| Keyboard | strobes on 11h/12h, matrix read on 10h |
| Interrupts | IM 1 at 0038h. IRQ flags on 16h and mask on 17h: key (bit 0), ON (bit 1), 1 s timer (bit 2). An interrupt is taken when a flag is set, its mask bit is set and the program has interrupts enabled |
| Display | SED1560-style controller on ports 40h–5Fh (column, page, start line, read-modify-write, dummy read), 166×8-page VRAM saved in snapshots. PUTCHR calls are also copied into a 24×6 text buffer (`screen`) |
| Timer | port 14h bit 0 toggles every 4,000,000 T-states (0.5 s at 8 MHz), IRQ bit 2 |
| Keyboard extras | SHIFT on port 13h bit 0, ON/BREAK on port 1Fh bit 7 |
| Serial | off until `sio` or `sioin`. The 11-pin port in its legacy mode (TEXT > Sio, guide 6.6): one bit per read of port 1Fh or write of port 18h, as g800 does, in the order the ROM samples them. The USART (ports 70h–74h, guide 6.7): 8251-type status and data, CTS always on, received bytes raise IRQ bit 7 while RTS (port 63h bit 2) is on |
| Not emulated | printer and cassette devices, LCD contrast/inverse/on-off, power-on wake-up |

## Commands

Start it as `rt850 [ROMDIR]`. ROMDIR is the folder of `base.bin` and `romNN.bin`, by default `../../roms`, relative to the current folder: from the kit's folder, type `tools/rt850/rt850 roms`. rt850 reads commands from stdin until the end of the input, and flushes its output after each one, so it can be driven through a pipe.

- One command per line. **All numbers are hex**, without `h` or `0x`.
- An empty line, or a line that starts with `#`, is ignored.
- An unknown command prints `unknown command: NAME` on stderr; rt850 goes on with the next line.

| Command | Effect | Prints |
|---|---|---|
| `rom DIR` | Load the ROM image from DIR instead (`boot` still reloads the one given on the command line). | |
| `boot N` | Reset: clear RAM 0000h–7FFFh, reload the ROM, copy `base.bin` to 0000h, PC = 0, SP = 7FFFh, IM 1, interrupts off; then run N T-states. A cold boot stops in HALT at the `MEMORY CLEAR O.K.? (Y/N)` prompt (`boot 4000000`, then `key 07` answers Y, as `mkboot.sh` does). | `boot: result=R` (0 still running, 1 HALT) and the registers |
| `load FILE` / `save FILE` | Restore / save a snapshot: RAM 0000h–7FFFh, the number of the mapped bank, the LCD memory (8 pages × 166 bytes) and the display start line. `load` also accepts an older snapshot without the LCD part, and sets IM 1. A missing or short file stops rt850 (`bad snapshot FILE`). | |
| `w ADDR BYTES` | Write bytes from ADDR: hex pairs, with or without spaces (`w 7F10 0000150000000000` or `w 7F10 00 00 15 00`). Bytes at 8000h or above are ignored. | |
| `reg NAME VAL` | Set a register: `a`, `f`, `af`, `bc`, `de`, `hl`, `ix`, `iy` or `sp`. | |
| `bank N` | Map ROM bank N at C000h and write N to 7900h (the bank shadow). | |
| `call ADDR [MAX]` | Call a routine: SP = 7FF2h holding the return address 0000h, interrupts off (the routine may enable them), PC = ADDR. Runs until the routine returns past that address, stops in HALT with nothing to wake it, or has run MAX T-states (default 4000000h, 8.4 s). | `call ADDR: returned` / `HALT` / `TIMEOUT`, `states=` (decimal) and the registers |
| `jump ADDR [MAX]` | Like `call`, but without watching for the return: for programs that leave to BASIC (BD48h) and reset SP. Runs until HALT or MAX. | `jump ADDR: …`, as `call` |
| `cont [MAX]` | Resume where the last `call`, `jump` or `cont` stopped, without touching PC or SP: after new `keys` or `loadbin`, a program waiting in HALT continues. Same end conditions as `call`. | `cont: …`, as `call` |
| `r ADDR LEN` | Dump LEN bytes of memory (ROM too). | `ADDR: XX XX …` |
| `regs` | Print the registers. | `AF= BC= DE= HL= IX= IY= SP= PC= bank= Cy= Z= iff= irq=flags/mask` |
| `screen` | Print the text buffer: every call of PUTCHR (8440h in bank 0) writes its character into a 24 × 6 copy. Output drawn another way (RPTCHR fills, graphics, direct LCD writes) is not in it, and it is never cleared, only overwritten; `lcd` shows what is really on the LCD. | 6 lines `\|…\|` |
| `key CODE [HOLD]` | Press key CODE (a key code, as `research/tools/keys.py` gives), hold it HOLD T-states (default 40000h), release it, then run until the CPU waits in HALT (at most 2000000h T-states). | `key CODE: idle` (or `busy`) and the registers |
| `keys CODE...` | Queue key presses (up to 65536) for the next `call`, `jump` or `cont`. Each is pressed when the CPU waits in HALT, held about 30000h T-states, then released. CODE+80h = with SHIFT (port 13h), 100 = ON/BREAK (port 1Fh bit 7 and IRQ bit 1). A `keys` given when the queue is empty starts a new queue. | |
| `keybusy N` | Also press the next queued key after N T-states without a HALT (for code that polls the keyboard). 0, the default, turns it off. | |
| `brk 0/1` | Release / hold ON/BREAK (port 1Fh bit 7). | |
| `timer 0/1` | When 1, a HALT with the timer interrupt enabled waits for the 1 s timer instead of ending the run. | |
| `tick N` | The timer's half period, in T-states: port 14h bit 0 toggles, and IRQ bit 2 is raised, every N. Default 3D0900h (4,000,000: 0.5 s at 8 MHz). | |
| `lcd` | The visible LCD memory, as runex's text reader uses it. | 6 lines `Ln:` + 145 bytes in hex (144 columns and the symbol column) |
| `pixels` | The 144 × 48 LCD as ASCII art. | 48 lines of `#` (dark) and `.` |
| `ports` | I/O write counts and last values, buzzer toggles, keys still queued and elapsed T-states, since the start or the last `clrports`. | `out PP: n=N last=VV` per port written, then `beeps=N keysleft=N time=N` (decimal) |
| `clrports` | Reset the counts, `beeps` and `time`. | |
| `loadbin ADDR FILE` | Load a binary file into RAM at ADDR (up to 7FFFh). A missing file stops rt850 (`no FILE`). | `loaded N bytes at ADDR` |
| `savevram FILE` / `loadvram FILE` | Save / restore the LCD memory and start line only. | |
| `echo TEXT` | Print TEXT (to mark the output of a script). | TEXT |
| `sioin FILE` | Serial on, receiving: FILE's bytes come in, on the 11-pin port when the ROM reads it (port 18h bit 0 on; BUSY and DOUT both off starts again from the first byte), or on the USART, one byte every `siogap` T-states. A missing file stops rt850 (`no FILE`). | |
| `sio 0/1` | Serial off / on, sending: what the ROM sends on either device is recorded (and port 1Fh bit 1 says the other side is ready). Clears both queues. | |
| `sioout FILE` | Write the bytes sent so far to FILE, and forget them. | `sioout: N bytes sent, N of N received` |
| `siogap N` | The USART's gap between received bytes, in T-states (hex, default 1000). | |

## Example

```sh
printf "load ../../build/booted.ram\nw 7F10 0000150000000000\nw 7F18 0000225000000000\ncall BED1\nr 7F10 8\n" | ./rt850
# 7F10: 00 00 33 75 00 00 00 00   (1.5 * 2.25 = 3.375)
```

`research/tools/mathtest.py` (from the kit's folder) uses this to check the BCD math entry points against Python's `Decimal`.
