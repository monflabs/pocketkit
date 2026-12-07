# rt850: command-line PC-G850VS ROM runner

`rt850` runs the real ROM on the Z80 core of maruhiro's **g800** emulator (BSD licence). It has no display window and reads its commands from stdin, which makes it suitable for testing ROM routines from scripts.

## Build

You need g800's source unpacked in `~/tools/g800/g800`; override the location with `make G800=...`. Only `z80.c` and `z80.h` are used.

g800 is maruhiro's PC-G850/G815/E200 emulator, BSD licence. The author's page is <http://ver0.sakura.ne.jp/pc/index.html#g800> (in Japanese); the source archive there is `g800src_20250727.tgz` at the time of writing (the guide was tested with test version 20250706):

```sh
mkdir -p ~/tools/g800 && cd ~/tools/g800
curl -LO http://ver0.sakura.ne.jp/pc/g800src_20250727.tgz
tar xzf g800src_20250727.tgz      # check that z80.c is now in ~/tools/g800/g800
```

The same folder builds g800 itself (`make` there, with SDL2 installed), an emulator with a window and a keyboard that runs the real ROM interactively; [Getting started](../../docs/01-getting-started.md#15-hello-world-on-g800) sets it up.

```sh
make
./mkboot.sh      # cold boot, answer "MEMORY CLEAR O.K.?" with Y, save ../../build/booted.ram,
                 # then reserve 0100-1FFF like MON USER1FFF and save ../../build/user.ram
```

### The CPI/CPD fix

g800's `z80.c` sets the flags of `cpi`, `cpd`, `cpir` and `cpdr` wrongly. It sets carry and P/V from the subtraction. A real Z80 leaves carry unchanged and sets P/V when BC is not 0 after the decrement. A loop like `cpi` / `jp pe,loop` therefore stops after one byte. Forth850's parser is such a loop: under the unpatched core, every word was cut after its first character.

The Makefile writes a corrected copy, `z80fix.c` (generated, not committed), and builds with it. The g800 sources are left unchanged. The patch matches four identical lines; if a newer g800 changes them, `make` stops with "CPI/CPD patch did not apply". The g800 emulator itself still has the bug, so Forth850 does not run correctly in g800 either.

## What it emulates

| Part | Behaviour |
|---|---|
| Memory | 32 KB RAM; bank 0 at 8000; switchable bank at C000 (ports 69h/19h); `base.bin` at 0000 |
| Keyboard | strobes on 11h/12h, matrix read on 10h |
| Interrupts | IRQ flags on 16h and mask on 17h: key (bit 0), ON (bit 1), 1 s timer (bit 2) |
| Display | SED1560-style controller on ports 40h–5Fh (column, page, start line, read-modify-write, dummy read), 166×8-page VRAM saved in snapshots. PUTCHR calls are also copied into a 24×6 text buffer (`screen`) |
| Timer | port 14h bit 0 toggles every 4,000,000 T-states (0.5 s at 8 MHz), IRQ bit 2 |
| Keyboard extras | SHIFT on port 13h bit 0, ON/BREAK on port 1Fh bit 7 |
| Not emulated | serial/UART data, printer and cassette devices, LCD contrast/inverse/on-off, power-on wake-up |

## Commands

One command per line; all numbers are hex.

| Command | Effect |
|---|---|
| `boot N` | reset and run N T-states (the cold boot halts at the MEMORY CLEAR prompt) |
| `key CODE [HOLD]` | press a BIOS key code (see the INKEY table in the discovery file), release it, run until the ROM idles |
| `load FILE` / `save FILE` | restore / save a RAM snapshot (0000–7FFF plus the bank) |
| `w ADDR BYTES` | write bytes (RAM only) |
| `reg NAME VAL` | set a register: a, f, bc, de, hl, ix, iy, sp |
| `bank N` | map bank N at C000 and set 7900h |
| `call ADDR [MAX]` | SP = 7FF2 with a sentinel return address; run until the routine returns; print registers |
| `jump ADDR [MAX]` | like `call` but without the return sentinel, for programs that leave to BASIC (BD48h) and reset SP; runs until HALT or MAX |
| `cont [MAX]` | resume where the last `call`, `jump` or `cont` stopped, without touching PC or SP: after new `keys` or `loadbin`, a program waiting in HALT continues |
| `r ADDR LEN` | dump memory |
| `regs` | print registers |
| `screen` | print the text buffer |
| `keys CODE...` | queue key presses (up to 65536) for the next `call`/`cont`; each is pressed when the CPU waits in HALT. CODE+80h = with SHIFT (port 13h), 100 = ON/BREAK (port 1Fh bit 7 and IRQ bit 1) |
| `keybusy N` | also press queued keys after N T-states without a HALT (for code that polls) |
| `brk 0/1` | hold ON/BREAK |
| `timer 0/1` | when 1, HALT waits for the 1 s timer instead of ending the call (`tick N` sets the half period, default 4000000 T-states) |
| `lcd` / `pixels` | visible LCD memory as hex rows (used by runex's OCR) / as ASCII art |
| `ports` / `clrports` | I/O write counts and last values, buzzer toggles, elapsed T-states / reset them |
| `loadbin ADDR FILE` | load a binary into RAM |
| `echo TEXT` | print TEXT |

## Example

```sh
printf "load ../../build/booted.ram\nw 7F10 0000150000000000\nw 7F18 0000225000000000\ncall BED1\nr 7F10 8\n" | ./rt850
# 7F10: 00 00 33 75 00 00 00 00   (1.5 * 2.25 = 3.375)
```

`../mathtest.py` uses this to check the BCD math entry points against Python's `Decimal`.
