---
name: g850-assembly
description: Write, test, emulate and deploy Z80 assembly programs for the Sharp PC-G850V/PC-G850VS pocket computer, calling its ROM routines (screen, graphics, keyboard, sound, BCD math, files). Use when asked to write or fix machine code for the PC-G850(V/VS), to call its ROM, or to load a program onto the machine or the g800 emulator.
---

# Z80 assembly for the PC-G850V(S)

This repository has everything needed to write a program, check it on the real ROM, and put it on a machine:
- the developer guide `../docs/g850/`, one file per chapter (`01-running-programs.md` … `10-other-bank-vectors.md`, appendices `A-errors.md` and `B-iocs-reference.md`), introduced by `00-introduction.md`;
- the include files `inc/`;
- 214 tested examples in `examples/asm/`;
- `rt850`, a headless emulator that runs the real ROM image;
- `tools/`: build, test, run in g800, send to the machine.

**Run every command from the `Sharp-PC-G850VS/` folder.** All paths below are relative to it.

## 1. One-time setup

```sh
python3 roms/fetch.py              # download and check the ROM image (Sharp's firmware, never committed)
                                   # it asks whether the user owns the machine: ask the user, never answer it
python3 tools/rt850/rtbuild.py     # build rt850 and the RAM snapshots in build/
```

- **Assembler:** z88dk's `z88dk-z80asm`, found in `$Z88DK`, else `~/tools/z88dk`, else the PATH. If it is missing, say so. Don't substitute another assembler: the syntax is z88dk's.
- **Other needs:** Python 3 and a C compiler, for rt850.
- **Check:** `python3 tools/runex.py ex_hello -v` must print `PASS ex_hello.asm`.

## 2. The workflow

1. **Write** the source, starting from the skeleton in section 3. Look up every ROM routine you call (section 5); never guess an address.
2. **Put the test in the source** as `; @…` comment lines (section 6): the keys to press and what the screen, memory or registers must hold at the end.
3. **Test on the real ROM:**
   ```sh
   python3 tools/g850test.py path/prog.asm -v     # -v: final screen and registers; -a: LCD as dots
   ```
   It assembles at 0100h, loads the program into a machine with `MON USER1FFF` done, calls it, and checks the `@expect` lines. Iterate until it prints `ok`. Read failures literally: `row 0: got 'X', want 'Y'`.
4. **Build the transfer files:**
   ```sh
   python3 tools/g850build.py path/prog.asm
   ```
   It writes `build/prog.bin`, `.hex` (Intel HEX) and `.txt` (monitor type-in listing, with checksums), in the kit's `build/` folder, which git ignores (so building never changes tracked files), and prints the `USER` end address needed. For a program assembled elsewhere than 0100h, add `--org ADDR` (hex, the same as the source's `org`); note that `g850test.py` always runs at 0100h.
5. **Run it by hand in g800**, an emulator with a window, if it is installed (../docs/g850/tools.md, g800):
   ```sh
   python3 tools/play.py path/prog.asm
   ```
   Then tell the user: if g800 asks `MEMORY CLEAR O.K.?`, press **N**; type `MON` RETURN, then `G100` RETURN. You cannot see g800's window, so only rt850 results count as tested.
6. **Deploy to a real machine** (../docs/g850/01-running-programs.md 1.2):
   - in the monitor (`MON`), reserve the area with `USER` plus the end address g850build printed;
   - load the program, by one of:
     - typing the `.txt` with `S0100`;
     - sending the `.hex` with `R` and `python3 tools/sendhex.py PORT build/prog.hex` (macOS or Linux; `--baud N` if the machine is not at 1200, `--noflow` if its flow control is off; needs a level-converting cable; never tried on hardware);
   - start it with `G100`, or `CALL &H100` from BASIC.

   Deploying needs the user's hardware. Give them the steps; don't claim it was done.

## 3. Program skeleton

```asm
; One line: what the program does.
; @expect text 0 "HELLO"
        include "g850.inc"      ; constants (ROM entry points, RAM variables, ports): always first
        include "g850mac.inc"   ; optional macros: no code until used (../docs/g850/macros.md)
        org     0100h

        CLRSCR                  ; macro: 144 spaces from 0,0
        PRINTAT 0, 0, "HELLO"   ; macro: PUTSTR on an inline string
        ret                     ; back to the monitor (G100) or BASIC (CALL &H100)
```

- `include "math.inc"` (far-call stubs for the math routines, PRINTX, …) goes at the **end**, after the last `ret`.
- **The z88dk syntax:**
  - `defb`, `defw`, `defm "text"`, `equ`;
  - hex as `0BE62h`, with a leading 0 when it starts with a letter;
  - `MACRO`/`ENDM`.

## 4. Machine facts you must respect

- **CPU and timing.** Z80 at 8 MHz: 8,000,000 T-states a second. rt850 reports T-states (`states=`), so you can state run times.
- **Memory.**
  - RAM 0000h–7FFFh. Your program goes in the USER area, from 0100h to the end that `USER` set (the word at 7FFEh, minus 1).
  - The tests reserve 0100h–1FFFh (`USER1FFF`), so a tested program and its data must fit in about 7.9 KB.
  - The system work area is 7700h–7FFFh. Keep your data inside your program (`defs`), not in random RAM.
  - Bank 0 ROM is always at 8000h–BFFFh. One of 22 banks is mapped at C000h–FFFFh (port 69h, shadow byte 7900h).
- **Entry and exit.**
  - `G100` enters with HL = 0100h, A = BC = DE = 0, SP = 7FF6h and bank 3 mapped; `ret` returns to the monitor.
  - `CALL &H100` from BASIC enters with HL = DE = 0100h, A = 1 (the bank), BC = 0, SP = 7FF8h; `ret` returns to BASIC. Cy is cleared on return, so a BASIC error cannot be reported this way (../docs/g850/02-basics.md 2.2).
  - To leave to BASIC without returning: `jp BASMODE` (BD48h).
  - **Never jump to 0000h or BFF4h**: that is the restart, which offers MEMORY CLEAR.
  - Keep SP balanced, and leave 79B5h/79B6h alone (BASIC's saved IX).
- **Calling the ROM.**
  - Bank 0 routines (the IOCS table BB2Fh–BFFCh) are called directly: `call PUTCHR`.
  - Routines in other banks go through the far call, `call FARCALL / defb bank / defw addr`, or the `FAR v` / `FSTUB v` macros with the `V_xxx` vectors of g850.inc (../docs/g850/02-basics.md 2.4).
  - Assume a ROM routine destroys AF, BC, DE, HL and the alternate set unless its entry says otherwise. IX and IY are used by parsers and memory routines.
  - Errors come back as Cy = 1, with the BASIC error code in 7F34h (`ERRCODE`); `call ERRDISP` prints `ERROR nn`.
- **Interrupts.** Keep them enabled (IM 1). Key, timer and wait routines `HALT` until an interrupt. Disable them only around reading another bank's data, and keep 7900h in sync (2.4).
- **Screen.**
  - Text is 24 columns × 6 rows (PUTCHR: A = char, D = row, E = column).
  - Graphics are 144 × 48 dots: x 0–143, y 0–47, signed and clipped.
  - **Before any line or box, set the pattern:** `GINIT GM_SET`. The boot pattern 0 draws nothing.
  - PAINT and CIRCLE need 1440 free bytes after the BASIC program, and use 7C00h–7C6Fh.
- **Keyboard.**
  - `GETCHR` (or the `WAITCHAR` macro, which ignores the mode keys) waits for a character.
  - `INKEY` (BE53h) scans without waiting.
  - Mode keys (BASIC, TEXT) leave a program that waits with plain GETCHR.
- **Sound.** The `SOUND tone, cycles, count` macro (../docs/g850/04-keyboard-system.md).

## 5. Finding the right routine

1. **Find the topic** among the guide's chapters (`grep -n "^## " ../docs/g850/[0-9]*.md` lists their sections), then read the chapter:
   - 3 display and graphics;
   - 4 keyboard, time, sound, power;
   - 5 numbers (BCD), strings, BASIC variables, the evaluator;
   - 6 memory, files, 11-pin I/O;
   - 7 and 8 the system's and the interpreter's internals.

   Each routine's entry gives its inputs, outputs, kept registers and a tested example.

   For common jobs, check the macros first: `grep -n "^MACRO" inc/g850mac.inc` lists them all (`PRINTAT`, `PRINTHEX8`, `GBOX`, `GLINE`, `WAITCHAR`, `INPUTNUM`, `SOUND`, …), and ../docs/g850/macros.md describes them.
2. **Look up the entry point:** `../docs/g850/B-iocs-reference.md` covers all 258 slots, with "tested" or "read from code". `inc/g850.inc` has every name with a one-line comment: `grep -n "PUTSTR" inc/g850.inc`.
3. **Copy from a working example:** `examples/asm/README.md` lists them by topic (`exd_` display, `exk_` keys, `exn_` numbers, `exf_` files, `exm_` macros, …), and each passes `python3 tools/runex.py NAME`.
4. **Prefer routines marked tested.** If you use one that is only "read from code", say so.

## 6. Test directives (comment lines in the .asm)

| Line | Meaning |
|---|---|
| `; @expect text R "TEXT"` | screen row R (0–5) reads TEXT (trailing spaces ignored) |
| `; @expect text R C "TEXT"` | the same from column C: use it when graphics share the row |
| `; @expect mem ADDR BYTES` | memory at ADDR (hex) holds BYTES (hex), e.g. `; @expect mem 1F00 0702` |
| `; @expect reg R VAL` | register a b c d e h l bc de hl ix iy (hex), or flag cy / z (0/1) |
| `; @expect pixel X Y V` | LCD dot (X 0–143, Y 0–47) is V (0/1) |
| `; @expect out PORT` / `; @expect beeps` | the port was written / the buzzer sounded |
| `; @expect halt` | the program ends waiting in HALT instead of returning |
| `; @keys 09 28` | keys pressed one by one when the CPU HALTs; +80h = with SHIFT, 100 = BREAK |
| `; @setup keybusy 100000` | also deliver keys to code that polls (INKEY loops) |
| `; @setup CMD` | any rt850 command before the run, e.g. `; @setup w 1F00 0102` |
| `; @timer` | HALT waits for the real 1 s timer (WAITSEC, clocks) |
| `; @snapshot booted` | run on `build/booted.ram` (no USER area reserved) instead of `build/user.ram` |
| `; @max N` | T-state budget in hex: the default 4000000 is 67 million T-states, 8.4 s on the machine; raise it for slower programs |
| `; @jump` + `; @expect halt` | for programs that leave to BASIC and reset SP |

- **Syntax:** in a `.asm` file every directive starts with `; @` (`; @keys`, `; @expect`). The Forth form (`\ expect`, `\ setup keys`) does not apply here.
- **How screen text is read.** The LCD is read back cell by cell (6 dots wide, 8 high) and matched against the ROM font. Only the first 5 dot columns of a cell are compared; the 6th, the gap between characters, is ignored, so a dot there doesn't show in the text. A cell that matches no character reads `?`, and one that matches a graphic symbol of the font reads `¤`; a frame round the screen gives `?` on the left edge, `¤` along the top and bottom, and a space on the right edge. So, for text next to graphics, check from the column where the text starts (`text R C "…"`) and check the graphics with `pixel`. Run once with `-v` to see what the reader gives.
- **Key codes are not ASCII.** Always generate them: `python3 research/tools/keys.py "TEXT"` (for example A is `09`, 1 is `2C`). Append `28` for RETURN.
- **Any comment `; @word …` is read as a directive.** Don't write `@` at the start of ordinary comments.
- **Only the final screen is checked.** Check earlier results with `@expect mem`, or keep the final screen meaningful.
- **Deeper checks** (memory dumps, registers mid-run): drive rt850 directly. Its commands are in `tools/rt850/README.md`, e.g. `printf "load build/user.ram\nloadbin 0100 build/examples/prog.bin\nkeys 09\ncall 0100\nscreen\nr 1F00 10\n" | tools/rt850/rt850 roms` (numbers are hex). The `.bin` that g850test builds is in `build/examples/`.

## 7. What rt850 cannot prove

- **Not emulated:** the serial port, printer, cassette, LCD contrast and power-on wake-up. Routines using them can only be tested on their error paths.
- **Not seen:** what g800 or real hardware shows. Report these as untested.
- **What "tested" means:** state it only for what `g850test.py` actually passed, with the T-states if speed matters.

## 8. Before you report

- [ ] `python3 tools/g850test.py prog.asm` prints `ok`, and the expect lines check the program's real purpose, not just "it returned".
- [ ] `python3 tools/g850build.py prog.asm` gave the size and the `USER` command for the user.
- [ ] Every ROM call is named from g850.inc. Anything untested (hardware, g800, serial) is said plainly.
- [ ] If you added an example to `examples/asm/`: `python3 tools/runex.py` still passes all, and `python3 research/tools/mkguide.py` regenerated `examples/asm/README.md`.
