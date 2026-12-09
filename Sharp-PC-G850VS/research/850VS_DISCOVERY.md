# Sharp PC-G850VS — ROM / RAM Discovery Notes

Status: **initial discovery** (2026-12-04). Gathered from public sources plus a first pass over
the local ROM dump in `./roms/`. Nothing here has been verified by running code on real hardware yet.

This file is a research log: later sections overrule earlier ones. Sections 9 and 10 record the tests run on the
rt850 emulator, and Appendix A is the current jump table. Where an early statement turned out wrong, it is kept
and followed by "(corrected: …)" or "(superseded: …)". The developer guide (`../docs/g850/`) and `inc/g850.inc` hold
the current, tested facts.

Confidence tags used below:

- **[R✓]** Verified by reading bytes in our local dump (`roms/rom00.bin`…`rom15.bin`, `roms/base.bin`; downloaded by `roms/fetch.py`, never committed).
- **[src]** Reported by the cited source(s), not yet verified against our dump.
- **[E220]** Originally documented for the PC-E220 and copied into later documents. It may be **wrong for the G850**.
- **[?]** The source itself marks it as uncertain, or it is our inference.

---

## 0. Sources

| Id | Source | URL / location | Notes |
|---|---|---|---|
| M | *Sharp PC-G850V(S) Users Guide* (unofficial English V3.0, translated from J. Wrabetz's German version) | <https://archive.org/download/pc-g850vs-manual-english-v1_1/PC-G850VSEng_V3_0.pdf> (item <https://archive.org/details/pc-g850vs-manual-english-v1_1>; local copy `research/PC-G850VSEng_V3_0.pdf`, not in git) | App. F (bus, p.271), App. I (memory map, p.277), App. J (ROM addresses, p.279–288). Much of App. J is copied from S9 (PC-E220). |
| S1 | MAME driver `pce220.cpp` (covers PC-E220, PC-G815 and PC-G850V) | <https://github.com/mamedev/mame/blob/master/src/mame/sharp/pce220.cpp> | I/O map, banking, IRQ bits, boot-ROM overlay, ROM CRCs |
| S2 | maruhiro, **g800** emulator source | <http://ver0.sakura.ne.jp/pc/> (`g800src_20250727.tgz`) | `iocs.c` (emulated ROM calls), `io.c` (ports), `basic.c`/`basic.h` (tokens, number format), `g800.c` (page-0 vectors) |
| S3 | maruhiro, "PC-G800系 IOCSコール" | <http://ver0.sakura.ne.jp/doc/pcg800iocs.html> | IOCS register contracts and key codes |
| S4 | maruhiro, "PC-G800系 ワークエリア" | <http://ver0.sakura.ne.jp/doc/pcg800memory.html> | Work area, BCD number format, string format |
| S5 | maruhiro, "PC-G850V UART I/Oポート" | <http://ver0.sakura.ne.jp/doc/pcg850vuart.html> | G850V UART ports 70h–74h |
| S6 | akiyan, "SHARP PC-G850 解析資料" | <https://www.akiyan.com/pc-g850_technical_data> | LCD port 40h, key matrix, BIOS, work area, BEEP, test mode |
| S7 | akiyan / Homma Y., "data file 形式 for PC-G850" (archived) | <https://web.archive.org/web/20050310133113/http://www.akiyan.com:80/pc-g850_file_format> | RAM-disk file format |
| S8 | Gadget Factory, "PC-G850の解析" (I/O and work-area pages) | <http://park19.wakwak.com/~gadget_factory/factory/pokecom/io.html> , …/workarea.html | Per-bit port layouts; dynamic-variable format |
| S9 | Achim Flammenkamp, PC-E220 pages | <https://wwwhomes.uni-bielefeld.de/achim/pc-e220.html> (+ `pc-e220/ram.txt`, `rom.txt`, `basic-e220.txt`) | **Origin of manual App. J** (PC-E220!) |
| S10 | z88dk, target `+g800` | <https://github.com/z88dk/z88dk> (`lib/target/g800/`, `libsrc/target/g800/`) | Real code calling BE53/BE56/BCC4/BCFD/BE62/BFEE/BFEB |
| S11 | R. van Engelen, Forth850 | <https://github.com/Robert-van-Engelen/Forth850/blob/main/forth850.asm> | Named syscalls, RAM buffers, how to return to BASIC |
| S12 | radovanh, PC-G850-BBS-Terminal | <https://github.com/radovanh/PC-G850-BBS-Terminal> | G850V USART ROM driver wrappers, bank-shadow usage, RAM hooks |
| S13 | Kongduino, PC-G850V | <https://github.com/Kongduino/PC-G850V> | ROM label list, external RAM via port 19h, RAM-disk dump `memmap.txt` |
| S14 | tosik, "ポケコンの場所" | <http://www.nextftp.com/toshi_home/instructions.htm> , …/workarea.htm | Token table, F5h string marker, ANS string trick |
| S15 | ashitani, "PC-G850V開発メモ" | <https://ashitani.jp/g850/docs/01_general_info.html> , …/91_bsave.html , …/10_ext_rom.html | Memory map, BSAVE format, line-reference encoding, external SRAM |
| S16 | ht_deko (Qiita), "PC-G850 の ROM を吸い出す" | <https://qiita.com/ht_deko/items/87cadc38c9693b8d9615> | ROM bank count per model, dump method |
| S17 | nazo-fjt blog (summary of Pocket Computer Journal, Apr. 1995) | <https://www.nazo-fjt.com/fjtblog/?p=2080> | Bank layout of the G8xx family |
| S18 | PockEmul | <https://github.com/matsumo/PockEmul> (`src/machine/sharp/g850v.cpp`) | Alternative emulator implementation |
| R | Our own analysis of the local dump | `roms/*.bin`, taken from PockEmul (<https://github.com/matsumo/PockEmul>, `resources/G850V`, commit f151af4; see `roms/README.md`) | Scripts in `research/tools/` |

**Not found anywhere:** a public disassembly or symbol file for the G850 BASIC interpreter, BCD math, string or file-system routines. We will have to build these ourselves.

---

## 1. Hardware overview

- **CPU:** Z80-compatible (Sharp SC7852), 8 MHz; port 67h selects 8 or 4 MHz. [S1][S8]
- **RAM:** 32 KB at 0000–7FFF. Port 1Bh bit 2 switches 0000–7FFF to external RAM on the bus (/CERAM2). [S1][S8][S15]
- **ROM:** 22 × 16 KB banks, numbered 00h–15h, on the G850V and G850VS. [S16][S1][R✓ 22 files]
  - Other models: G850 has 18 banks, G850S 19, E220 8, E200 5. [S16]
  - The G850VS keeps its system in Flash ROM. [S16]
- **Expansion bus:** 40-pin system bus on the right side (pinout in manual App. F). Signals include BNK0, BNK1, CEROM2 and CERAM2. [M p.271]

### 1.1 Memory map

```
0000-003F  RAM: restart/interrupt vectors (copied from ROM at boot; = roms/base.bin)
0040-00FF  RAM: "header"
0100-(7FFE)-1      machine-language USER area (set with MON → USER xxxx)
(7FFE,7FFF)...     RAM-disk / program files, text area, BASIC area, variables  (pointers below)
(79FC)..76FF       dynamic BASIC variables, allocated downward
7700-7FFF  system work area (stack top at 7FFx; corrected: starts at 7700h, not 77E0h as in M)
8000-BFFF  ROM bank 0 (system / IOCS). Always mapped, unless port 19h bit 6 maps the expansion ROM here.
C000-FFFF  switchable ROM bank 01h–15h, selected by port 69h
```
[M App. I p.277][S1][S15][S17]

### 1.2 Bank switching

- **Port 69h (read/write):** selects the ROM bank mapped at C000–FFFF. Values 00–15h are valid; values from 16h upward unmap the window. [S1][S2][S18]
  - In our ROM, routine `BAB2h` in bank 0 does `PUSH AF; IN A,(19h); AND 0Fh; OUT (19h),A; POP AF; OUT (69h),A; RET`. It clears port 19h's upper nibble, which returns 8000–BFFF to internal ROM, then writes the bank to 69h. [R✓]
- **RAM 7900h:** shadow copy of the current C000 bank. Code must keep it in sync whenever it switches banks. [M App. J][S12][R✓ the trampoline reads and writes it]
- **Port 19h:** bit layout (bits 0–3 mirror the 69h bank, low nibble only) [S8][S1][S2]

  | Bit | Meaning |
  |---|---|
  | 0–3 | C000 bank (mirror of port 69h) |
  | 4–5 | external expansion bank (BANK0/BANK1 pins) |
  | 6 | 1 = /CEROM2: external ROM/RAM at 8000–BFFF instead of internal bank 0 |
- **Port 1Ah:** write bit 0 = 1 to switch the boot ROM overlay off at 0000. [S1][S8]
- **Port 1Bh:** bit 2 = 1 selects external RAM at 0000–7FFF. [S1][S8][S15]
- **Interrupt safety:** disable interrupts (DI, or mask with port 17h) before switching banks. Otherwise the IM1 handler may run with the wrong bank mapped and the machine hangs. [S8][S13]

### 1.3 The far-call trampoline at 93CBh (bank 0) — main tool for calling ROM code

Our dump shows this mechanism directly. [R✓] g800 emulates the same thing at BB6Bh/93CBh/93CDh. [S2]

Calling sequence:
```
        CALL 93CBh        ; (BB6Bh is "JP 93CBh" — a public, stable alias)  [R✓]
        DB   bank
        DW   target
```

What the trampoline does, as read from the code at 93CB–93F0: [R✓]

1. Saves the current bank (7900h) on the stack.
2. Writes the new bank to 7900h and calls `BAB2h` to switch.
3. Pushes `93F1h` as the return address. The code there restores the old bank when the routine returns.
4. Jumps to `target`.

AF, BC, DE and HL are passed through unchanged. As with the jump-table entries in 1.4, the inline `CALL` is the body of a stub, so control returns to whoever called the stub. [R✓ disassembly of 93CB–93FC]

Details confirmed by the disassembly:

- **Inputs:** AF, BC, DE and HL reach the target unchanged; IX and IY are not touched.
- **Return path (93F1):** restores the bank from the stack while keeping AF (flags included) and HL. BC and DE are not touched. Results therefore come back in any register.
- **Stack layout:** the old bank number is stored in the high byte of the stub's own return slot, which the trampoline overwrites. On entry the target sees `[93F1][old bank][caller's return]` on the stack, so routines that read arguments from the stack will not work through the trampoline.
- **Bank switch (BAB2):** sets port 19h to `IN(19h) AND 0Fh`, which returns 8000–BFFF to internal ROM, then writes the bank to port 69h.
- **BFF4 (RUN) → 93BF:** sets 7900h = 1, `OUT (19h),1`, `OUT (69h),1`, then `JP FFFDh` in bank 1.

Usage pattern:
```
PSET:   CALL 0BB6Bh
        DB 0Dh
        DW 0FFD0h
; ...
        CALL PSET
```

### 1.4 The IOCS jump table (bank 0, BB2F–BFFF) [R✓]

Bank 0 ends with a 258-entry table at BB2F–BFFC (BFFD–BFFF hold the data bytes `01 09 93`). Apart from 4 plain `CALL nnnn` stubs at BCA3–BCAF, each entry is one of two kinds (the 266 count in the first draft wrongly included unparsed bytes):

- `JP nnnn`: a local routine in bank 0 (102 entries).
- `CALL 93CBh / DB bank / DW addr`: a far call (152 entries).
  - Bank counts: 01h × 41, 02h × 57, 03h × 12, 04h × 22, 06h × 1, 0Eh × 14, 0Fh × 4, 12h × 1.
  - The targets are usually `FFxx` addresses, which are themselves jump tables at the top of each bank, e.g. bank 03:FFD3 → `JP F3EDh`.

This table is the stable public API: the same BCxx–BFxx addresses work on E200, G815 and G850. [S2][S3]

The full decoded table is in **Appendix A**. Cross-check against the manual: BCFD→88C1, BE53→89BE and BE62→8440 match the parenthesised addresses in App. J exactly. [R✓][M]

### 1.5 ROM bank contents (from strings in our dump) [R✓]

| Bank | Content |
|---|---|
| 00 | System / IOCS: key table, "ALL RESET!", "ERROR IN", "BREAK IN", trampoline, IOCS jump table at BB2F–BFFF |
| 01 | BASIC: "MEMORY CLEAR O.K.?", "MACHINE LANGUAGE", keyword name table (APPEND, BSAVE, …), math constant 180/π at C283 |
| 02 | **BCD math library**: constants π (C9DC), log₁₀e (C994–C9CC), 180/π (C9BE–C9D4), … |
| 03 | Error messages (SYNTAX, MEMORY, I/O DEVICE, FILE …), RAM-file backup, SIO setup screens. The REGOUT target is in this bank (FFD3 → F3ED). |
| 04 | File manager ("FILE OVERWRITE OK?", TXT/BAS/DAT), built-in BASE-N BASIC program, menus |
| 05 | Z80 assembler / monitor ("ASSEMBLE LIST", "SYMBOL TABLE") |
| 06–07 | Self-test: "* PC-G850V **V1.02** CHECK *", RAM/ROM checks. The manual shows V1.03, so our dump is ROM version 1.02. `OUT &H69,6` from BASIC enters it [S6][M]. |
| 08 | C runtime ("C-LANGUAGE … 1995 SHARP / FIRMWARE SYSTEMS"), C error texts |
| 09 | C program runner (runs the compiled intermediate code, trace variable lookup); see guide ch. 11.3 |
| 0D | C compiler / interpreter internals; also graphics (PSET/LINE/BOX at FFD0–FFD9). |
| 10 | C library graphics functions pset, preset, line, point, gcursor, gprint, circle, paint (guide ch. 11.4) |
| 0A, 0B, 0C, 11 | C compiler (0A:FFFD = compile the TEXT-area source; 0B, 0C, 11 are near-copies) |
| 0E | Graphics (POINT, GPRINT) and G850V USART driver [S12] |
| 0F | Text editor ("*** TEXT EDITOR ***", RENUMBER, Sio, Rfile) |
| 12 | DMS code (DMS$, VDEG, calculator DMS display) and DATBOOT. The "SHELL ver 1.1 Chip Drive OS 2001/03/05" text is only factory C source data at 12:C66Ch (guide ch. 11.4) |
| 13 | Copy of the math constants table (D935–D97D) — second math library (C?) [?] (corrected: BASIC itself uses it for number parsing and the functions; vector table FF43–FFFD, section 9.3) |
| 14 | PIC assembler, disassembler and ICSP writer (P16F84 … P16F877 include files) |
| 15 | PIC menu and messages, status symbols, INSLN |

---

## 2. Page-0 vectors and interrupts

`roms/base.bin` is the 64-byte image copied to 0000–003F. [R✓][S2]

| Address | Contents | Notes |
|---|---|---|
| 0000 | `JP BFF4h` | Warm start / RUN mode. **The manual's "Jump to BFFA" is wrong.** [R✓][S2] BFF4 = `JP 93BFh`. |
| 0008–0028 | `RET` | — |
| 0030 | `JP BD03h` | RST 30h = REGOUT register dump [R✓][M] |
| 0038 | `JP BC37h` | IM 1 interrupt handler. BC37 = `JP B9B9h`. **The manual's "0038 RET" is an [E220] error.** [R✓][S2][S12] |

**Interrupt mode:** IM 1. [S2][S12]

**Port 16h (read flags / write 1 to acknowledge)** and **port 17h (mask, 1 = enabled; 7932h is *not* its copy, see section 6)**, same bit layout. [S1][S8][M]

| Bit | Source |
|---|---|
| 0 | key |
| 1 | ON/BREAK |
| 2 | 1 s timer |
| 3 | /INT1 |
| 7 | SIO |

**Timer:** port 14h is the 1 s timer latch; writing to it clears the latch. The period is set by port 68h. [S1][S8]

**BREAK:** port 1Fh bit 7 is set while ON/BREAK is held. [S1][S11]

**Shadow registers:** ROM calls such as BE53 and BCFD destroy BC'/DE'/HL'. Assume the interrupt handler does too. [S3][S11]

---

## 3. I/O ports

| Port | Function | Source |
|---|---|---|
| 10h in | key-matrix return lines | S1, S6, M |
| 11h out | key strobe 0–7 | S1, M |
| 12h out | key strobe 8–9 | S1, M |
| 13h in | bit 0 = SHIFT; bits 3–4 = ROM chip configuration [?] | S1, S8 |
| 14h r/w | 1 s timer latch; a write clears it | S1, S8 |
| 15h r/w | bit 7 Xin enable | S1, S8 |
| 16h / 17h | IRQ status / mask (section 2) | S1, S8 |
| 18h r/w | 11-pin outputs: bit 7 Xout (buzzer), bit 6 Beep pad, bits 1/0 Fo2/Fo1 | S8, S1, S11 |
| 19h r/w | ROM bank / expansion (section 1.2) | S1, S2, S8 |
| 1Ah w | boot-ROM overlay off | S1, S8 |
| 1Bh r/w | RAM chip select (bit 2) | S1, S8 |
| 1Ch w | I/O reset; bit 0 per S8, bit 1 per S15 [?] | S1, S8, S15 |
| 1Dh r / 1Eh w | battery check | S1 |
| 1Fh r | bit 7 ON/BREAK, bit 2 Xin, bit 1 IB2, bit 0 IB1 | S1, S8 |
| 40h / 41h | LCD (SED1560-type) command / data. Mirrored on even/odd ports 42h–5Fh. Reading 40h bit 7 = busy. | M, S1, S6 |
| 60h | 11-pin mode: 0 = legacy, 1 = 8-bit PIO, 2 = UART | S8, S5 |
| 61h / 62h | PIO direction / data | S8 |
| 63h | UART flow-control lines | S8, S5 |
| 64h | power-on by CD | S8 |
| 65h / 66h | M1 wait / I/O wait | S8 |
| 67h | CPU clock: 0 = 8 MHz, 1 = 4 MHz | S8 |
| 68h | timer period / LCD wait | S8 |
| 69h | ROM bank at C000 | S1, S2, S8 |
| 6Bh | UART input select (SIO / IR) | S8 |
| 6Ch–6Fh | UART on G850/G850S: mode, command, status, data | S8 |
| 70h–74h | **UART on G850V/VS**: 70h baud+IRQ, 71h mode/command (write) and status (read), 72h data, 73h reset pulse 0→1→0, 74h clock enable | S5 |

### 3.1 LCD port 40h commands [M App. J][S6][S2]

| Value | Function |
|---|---|
| 0n / 1n | column, low / high nibble (0–143; column 144 holds the status symbols, section 10) |
| 24h / 25h | LCD off / on |
| 3n | cursor blink speed / timer |
| 40h–7Fh | display start line 0–63. VRAM is 144×64, of which 48 lines are visible. |
| 80h–9Fh | contrast |
| A0/A1 | mirror off / on |
| A4/A5 | all-pixels mask off / on |
| A6/A7 | normal / inverse |
| Bn | page (8-pixel row) 0–7 |
| Cn | partial display |
| E0/EE | read-modify-write start / end |
| E2 | reset |

Port 41h: writing one byte draws an 8-pixel vertical column (bit 0 at the top) and auto-increments the column. g800 needs a dummy read before data reads.

### 3.2 G850V UART initialisation (BASIC sample) [S5]

```
OUT &H60,2: OUT &H74,1: OUT &H73,0: OUT &H73,1: OUT &H73,0
OUT &H70,&HD: OUT &H71,&H4E: OUT &H71,&H10: OUT &H63,0: OUT &H71,&H5: OUT &H63,&H14
```

Status is read from 71h: bit 1 = RX ready, bit 2 = TX ready. Data goes through 72h.

---

## 4. IOCS entry points (documented)

All addresses are in bank 0 and can be called from anywhere.

- Screen positions: D = row (0–5), E = column (0–23). [S3]
- "Destroys" lists come from S3 (maruhiro). akiyan [S6] sometimes lists more.

### 4.1 Display

| Addr | Name | Inputs | Outputs | Destroys | Src |
|---|---|---|---|---|---|
| BE62 | PUTCHR | A = char, DE = pos | — | AF BC HL (DE IX IY kept) | S3 M S10 S11 |
| BE5F | PUTCHR+symbols | as BE62; codes 10h–1Fh show symbols (■ ⇒ ↵ ² ³ x̄ ȳ Σ σ → ← ↑ ↓) | — | — | S3 |
| BFEE | RPTCHR | A = char, B = count, DE = pos | C = char, DE = last pos (corrected: never scrolls; stops after row 5 with DE = 0600h, B = count left) | AF B HL | S3 M |
| BFF1 | PUTSTR | HL = string, B = length, DE = pos (wraps and scrolls) | C = scroll count, DE = last pos, HL = last char address | AF B | S3 M S14 |
| BFD0 | GPF / WRPSTR | HL = pattern bytes, B = length, DE = pos (no wrap; 6 bytes per character cell) | HL = last pattern byte | AF B E | S3 M S11 |
| BD00 | LDPSTR | reads B pattern bytes at DE into (HL) | — | — | M S13 [?] |
| BFEB | SCROLL up | — | — | AF B HL | S3 |
| BE65 | INSLN / scroll down | DE = pos | — | AF BC DE HL | S3 M |
| BFE8 | redraw status symbols (after changing 7901h) | — | — | — | S12 |

### 4.2 Keyboard

| Addr | Name | Function | Destroys | Src |
|---|---|---|---|---|
| BE53 | INKEY | No wait. A = key code (0 = none, 52h = several keys); Cy = 1 if a key is pressed. | F B BC' DE' HL' | S3 M |
| BCFD | GETKEY | Waits; A = key code | F BC' DE' HL' | S3 M S10 |
| BFCD (BFCC) | WAITK | Waits for a single key; A = key code | — | M S2 S13 |
| BE56 | key→ASCII | A = key code → A = char (follows CAPS). On G850V it calls the RAM hook at 78FAh (corrected: 78F7h is called by INKEY, 78FDh by GETKEY). | F B | S3 S12 |
| BCC4 | GETCHR | Waits; A = ASCII. The BASIC and TEXT keys switch mode. | F BC HL BC' DE' HL' | S3 S10 S11 |
| BD09 | AOUT / hex input | Prompts for 2 hex digits → A | BC' DE' HL' | S3 M S16 |
| BD0F | HLOUT / hex input | Prompts for 4 hex digits → HL | A BC' DE' HL' | S3 M |

**Key codes** (BE53/BCFD; +80h when SHIFT is held) [S3][S6][M App. J]

| Code | Key | Code | Key | Code | Key | Code | Key |
|---|---|---|---|---|---|---|---|
| 01 | OFF | 02–08 | Q W E R T Y U | 09–0F | A S D F G H J | 10 | K |
| 11–17 | Z X C V B N M | 18 | , | 19 | BASIC | 1A | TEXT |
| 1B | CAPS | 1C | kana | 1D | TAB | 1E | SPACE |
| 1F | ↓ | 20 | ↑ | 21 | ← | 22 | → |
| 23 | ANS | 24 | 0 | 25 | . | 26 | = |
| 27 | + | 28 | RETURN | 29 | L | 2A | ; |
| 2B | CONST | 2C–2E | 1 2 3 | 2F | − | 30 | M+ |
| 31 | I | 32 | O | 33 | INS | 34–36 | 4 5 6 |
| 37 | * | 38 | R·CM | 39 | P | 3A | BS |
| 3B | π | 3C–3E | 7 8 9 | 3F | / | 40 | ) |
| 41 | nPr | 42 | →DEG | 43 | √ | 44 | x² |
| 45 | ^ | 46 | ( | 47 | 1/x | 48 | MDF |
| 49 | 2ndF | 4A | sin | 4B | cos | 4C | ln |
| 4D | log | 4E | tan | 4F | F↔E | 50 | CLS |
| 51 | ON/BREAK | 52 | several keys | | | | |

The raw key matrix (ports 11h/12h → 10h) is tabulated in manual App. J p.285 and on S6.

### 4.3 System / mode

| Addr | Function | Src |
|---|---|---|
| BD03 | REGOUT: show all registers and wait for a key (also reached by RST 30h). Far call → bank 03:FFD3 → F3ED. | M S3 [R✓] |
| BFF4 | Enter RUN mode / return to BASIC. g800 sets SP = 7FF6 and (7902) = 40h. (corrected: it is the restart entry and may ask MEMORY CLEAR; exit to BASIC with `JP BD48h`, section 10) | M S2 [R✓ target 93BF] |
| BCBE | STAT mode | M [E220?] |
| BCF1 / BCF7 | "BASIC DELETE OK?" / "TEXT DELETE OK?" (corrected: confirmed on the G850 as CLRBAS / CLRTXT; they only ask, section 10) | M [E220] |
| C110 | power off. Bank-dependent address, so unverified on G850. | M S3 [?] |
| BD2D | power off (corrected: confirmed on the G850 as PWROFF2, Appendix A) | M [E220] |
| BB6B | far-call trampoline (section 1.3) | S2 [R✓] |

### 4.4 Graphics (in banks 0D/0E, reached through the trampoline) [S2]

Our dump's jump targets are marked [R✓].

| Bank:Addr | → target | Function | Inputs |
|---|---|---|---|
| 0D:FFD0 | C707 [R✓] (g800 says C76E — different ROM version?) | PSET | HL = x, DE = y, (777Fh) = mode: 0 reset / 1 set / other XOR |
| 0D:FFD3 | C595 [R✓] | LINE | (HL,DE) to (7967h, 7969h); pattern in 777D–777E; mode in 777F |
| 0D:FFD6 | C442 [R✓] | BOX | corners (HL,DE) and (7967h, 7969h) |
| 0D:FFD9 | C4CB [R✓] | filled box | as BOX |
| 0E:FFCA | CA08 [R✓] | POINT | HL = x, DE = y → A = pixel (corrected: this is the core of LCDRDPIX, IOCS BC40; the BASIC POINT function is 02:FF52, section 10) |
| 0E:FFA3 | C92E [R✓] | GPRINT 1 column | A = pattern at (79DBh, 79DDh) |

### 4.5 Serial / 11-pin

- **G850V USART** (bank 0Eh driver) [S12]. Carry = 0 means OK; on error A holds a code: 00 BREAK, 03 timeout, 0E USART, 0F port 1Dh.

  | Addr | Function |
  |---|---|
  | BBF5 | open |
  | BBFB | close |
  | BBE9 | send A |
  | BBEF | receive |
  | BB59 | peek |

  Settings are kept in 78ED (baud, one-hot: 01 = 300 … 20 = 9600), 78EE (format) and 78EF (EOF char).
- **Manual App. J serial entries:** BCDF, BCE2, BCE5, BCE8, BCEB, BCEE, BD15, BFAF, BFB2, 871A. **[E220]** Verify them against Appendix A before using them. (corrected: all but 871A are confirmed on the G850, section 8.4)

### 4.6 BASIC-bank routines listed in manual App. J

C065 (init RAM), C0FD (clear-memory prompt), D7C3 (detokenise), F9BD (A → 2 hex digits at HL), FFF7 (decode token), 9249 (bank jump) and 84F7 (scroll).

**All [E220] (S9)**, marked "unconfirmed" in M. Do not use them until they are verified in our dump.

---

## 5. Data formats

### 5.1 Floating-point number (8 bytes, BCD) [S4][S2] — **[R✓ verified against ROM constants]**

```
byte 0 : E2 E1     exponent hundreds | tens digit  (BCD nibbles)
byte 1 : E0 S      exponent units digit | sign/flag nibble
byte 2..7 : M0M1 M2M3 ... M10M11   12 BCD mantissa digits, value = M0.M1M2... × 10^E
```

- **Exponent:** 3 BCD digits, range −99…+99. A negative exponent is stored as 1000 + exp, so −1 is stored as 999.
- **Sign nibble:** 0 = positive, 8 = negative, 4 = sexagesimal (DMS) value.
- **Mantissa:** 10 significant digits plus 2 guard digits, which are rounded off on output. [S4][S9]
- **Zero:** all 8 bytes are 00.

Verification against our dump [R✓]:

| Constant | Bytes | Location | Decoding |
|---|---|---|---|
| π | `00 00 31 41 59 26 53 59` | bank 02:C9DC | E = 000, + , 3.14159265359 |
| 180/π | `00 10 57 29 57 79 51 31` | bank 01:C283 | E = 001, + , 57.2957795131 |
| log₁₀ e | `99 90 43 42 94 48 19 03` | bank 02:C9CC | E = 999 = −1, + , 0.434294481903 |

(corrected: the locations above are those of the mantissa. The 8-byte numbers start 2 bytes earlier, at 02:C9DA, 01:C281 and 02:C9CA; checked with `tools/g850rom.py`.)

### 5.2 Strings

- **String in a fixed variable** (A$–Z$): byte 0 = F5h marker, bytes 1–7 = up to 7 characters. A and A$ share the same 8 bytes. [S4][S14][S2]
- **String pointer in an 8-byte slot:** setting 79A0h (ANS) to `00 00 00 00 D0 lo hi len` makes ANS refer to a string at `hi:lo`. This suggests a "D0h = string reference" descriptor form. [S14][?] (corrected: the D0h descriptor is confirmed, section 8.2. 79A0h is the last numeric result, which the ANS key recalls.)
- **BASIC string buffer:** 7E00–7ED5. [M][E220?]

### 5.3 Dynamic (named) variables [S8]

Variables grow downward from (79FC/79FD) toward 76FFh. Each entry:

| Offset | Content |
|---|---|
| +0 | first name character, plus type in the top 2 bits: 00h numeric, 40h string, 80h numeric array, C0h string array (corrected: the type bits are in the second name byte, and +4/+5 dimensions, +6 element size; section 10) |
| +1 | second name character (space if the name has one character) |
| +2/+3 | offset to the next entry, **big-endian** (000Bh numeric, 0013h string) |
| +4 | first dimension (arrays) |
| +5/+6 | second dimension (2-D arrays) [?] |
| +7… | data: 8-byte number, or 16-byte fixed string padded with NUL |

Array elements are stored row by row, the **last** index varying fastest: (0,0), (0,1), …, (1,0), … (corrected 2026-12-05: `DIM M(1,2)` gives +4 = 2, +5 = 1, and M(0,1) is element 1; see the guide, 5.13)

### 5.4 BASIC program lines [S2][S15][S7]

```
[line# hi][line# lo][len] <len bytes: body ... 0Dh>      next line = p + len + 3
FFh                                                       end of program
```

- Line numbers run from 1 to 65279, so the high byte is never FFh.
- **Keywords** are 2 bytes: `FEh code` (table in 5.6).
- **Line-number references** (after GOTO, GOSUB, …) are `1Fh hi lo`. [S15]
- Numbers, variable names and string literals stay as ASCII.
- Example: `10 PRINT RND 100000` = `00 0A 0B FE 60 FE A0 31 30 30 30 30 30 0D`. [S15]

### 5.5 RAM-disk files [S7][S13][M App. J]

- **Start of the file area:** the address stored in 7FFE/7FFF (= USER + 1).
  - A 25-byte volume header comes first, so the first file header is at that address + 25 (manual: "USER area + 1A").
  - FFh marks the end of the directory.
- **File header** (offsets from the type byte):

  | Offset | Content |
  |---|---|
  | +0 | type: FBh = TXT/BAS, FCh = DAT |
  | +1…+8 | name (space-padded) |
  | +9…+11 | extension |
  | +17/+18 | entry size, little-endian: data size + 34, i.e. the distance to the next header |
  | +22/+23 | data size (DAT files) |
  | +34 | data |
- **Body formats:**
  - **TXT:** text lines in the 5.4 format, as plain ASCII.
  - **BAS:** `FF 00 03 01` at +34, then tokenised lines.
  - **DAT:** records separated by 0D 0A, terminated by 1Ah.
- **Text editor area** in RAM: (7973/7974)…(7975/7976), using the 5.4 line format. [M][S11]

### 5.6 BASIC token codes (second byte after FEh) [S14][S6][S2][M p.288]

| Range | Tokens |
|---|---|
| 0x | 0F MON |
| 1x | 10 RUN, 11 NEW, 12 CONT, 13 PASS, 14 LIST, 15 LLIST, 16 BLOAD, 17 RENUM, 18 LOAD, 1A AUTO [S2], 1B DELETE, 1C FILES, 1F LCOPY |
| 2x | 20 BSAVE, 21 OPEN, 22 CLOSE, 23 SAVE, 25 RANDOMIZE, 26 DEGREE, 27 RADIAN, 28 GRAD, 29 BEEP, 2A WAIT, 2B GOTO, 2C TRON, 2D TROFF, 2E CLEAR, 2F USING |
| 3x | 30 DIM, 31 CALL, 32 POKE, 33 GPRINT, 34 PSET, 35 PRESET, 3A ERASE, 3B LFILES, 3C KILL |
| 4x | 45 OUT, 48 PIOSET, 49 PIOPUT, 4A SPOUT, 4B SPINP, 4C HDCOPY, 4D ENDIF, 4E REPEAT, 4F UNTIL |
| 5x | 50 CLS, 51 LOCATE, 52 TO, 53 STEP, 54 THEN, 55 ON, 56 IF, 57 FOR, 58 LET, 59 REM, 5A END, 5B NEXT, 5C STOP, 5D READ, 5E DATA |
| 6x | 60 PRINT, 61 INPUT, 62 GOSUB, 63 LNINPUT, 64 LPRINT, 65 RETURN, 66 RESTORE, 68 GCURSOR, 69 LINE, 6F CIRCLE |
| 7x | 70 PAINT, 71 OUTPUT, 72 APPEND, 73 AS, 76 ELSE, 7A WHILE, 7B WEND, 7C SWITCH, 7D CASE, 7E DEFAULT, 7F ENDSWITCH |
| 8x | 80 MDF, 81 REC, 82 POL, 83 (internal, 02:E5A2), 84 (internal, 02:E4E1), 85 (internal: HEXMANT 02:C15C), 86 TEN, 87 RCP, 88 SQU, 89 CUR, 8A HSN, 8B HCS, 8C HTN, 8D AHS, 8E AHC, 8F AHT |
| 9x | 90 FACT, 91 LN, 92 LOG, 93 EXP, 94 SQR, 95 SIN, 96 COS, 97 TAN, 98 INT, 99 ABS, 9A SGN, 9B DEG, 9C DMS, 9D ASN, 9E ACS, 9F ATN |
| Ax | A0 RND, A1 AND, A2 OR, A3 NOT, A4 PEEK, A5 XOR, A6 INP, A8 PIOGET, AD POINT, AE PI, AF FRE |
| Bx | B0 EOF, B2 LOF, B6 NCR, B7 NPR, BF CUB |
| Cx | C6 MOD, C7 FIX |
| Dx | D0 ASC, D1 VAL, D2 LEN, D3 VDEG |
| Ex | E9 INKEY$, EA MID$, EB LEFT$, EC RIGHT$ |
| Fx | F0 CHR$, F1 STR$, F2 HEX$, F3 DMS$ |

The keyword-name table in bank 01 (strings "APPEND", "BSAVE", "CLEAR", …, each followed by a code byte) should confirm this list. [R, to do] (done: the table's entries, from 01:D23Bh, are a length byte, the name and the token byte. Every code in the list above matches it, and the table has no other token except 00h `RESERVED`.)

### 5.7 Tape / BSAVE (11-pin PWM) [S15]

- Bit timing: "1" = 406 µs high, "0" = 162 µs high.
- Header block: type byte (01 = binary, 02 = BASIC), a 16-byte name field, 0Dh, then the size (LE).
- Each block ends with a 16-bit count of 1-bits, big-endian.

---

## 6. RAM system variables (work area)

Sources per row. **[E220]** means the item comes from the PC-E220 list (S9, via M) and has not been confirmed on the G850.

| Address | Size | Meaning | Src |
|---|---|---|---|
| 76FF | — | lower limit of the dynamic variable area | S8 |
| 777D–777E | 2 | graphics line pattern | S2 |
| 777F | 1 | graphics draw mode (0 reset, 1 set, other XOR) | S2 |
| 779C | 1 | LCD contrast (default 8Fh); apply with `OUT 40h,80h+n` (corrected: it holds the step n = 0–0Ah that CONTRAST BBCE sends as `OUT 40h,80h+n`; 00h in `build/booted.ram`) | M S6 |
| 779E–779F | 2 | USART timeout, in 14h ticks (G850V) | S12 |
| 77A2–77A4, 77A7 | — | USART ring tail/head/flags (G850V) | S12 |
| 77E0 | — | start of the system RAM area (corrected: the ROM's work area starts at 7700h; 777Dh, 779Ch, 77B9h, 77BBh… are system variables) | M |
| 77E5 | 1 | flow-control bits (G850V) | S12 |
| 7800–78CF | 26×8 | fixed variables **Z at 7800 … A at 78C8**, 8 bytes each (the manual's "7 bytes" is wrong) | S4 M |
| 78E7–78E8 | 2 | I/O buffer address (confirmed: legacy serial receive pointer into 7B00h, section 8.4) | M [E220] |
| 78EC | 1 | SIO transmission-mode bits (partly confirmed: legacy-serial flags; bit 7 = no more received data, read by RDASR BFAC (`SRXFLAGS` in g850.inc); LRDSR BD15 sets bit 4) | M [E220] |
| 78ED | 1 | baud rate, one-hot: 01 = 300 … 20 = 9600 | M S12 |
| 78EE | 1 | SIO format: CR/LF bits 0–2, stop bits bit 4, parity bits 5–6, data bits bit 7 | M S12 |
| 78EF | 1 | EOF/EOT character | M S12 |
| 78F0 | 1 | auto power-off / flags (bit 3 checked by BE56) | M S2 |
| 78F7 / 78FA / 78FD | 3 each | RAM hooks (RET at cold start) on G850V (corrected: 78F7 is called by INKEY when 78F0h bit 5 is set, 78FA by BE56, 78FD by GETKEY) | S12 R |
| 7900 | 1 | **current C000 ROM bank (shadow of port 69h)** | M S12 [R✓] |
| 7901 | 1 | locks: bit 1 (02h) CAPS, bit 2 (04h) kana, bit 3 (08h) small kana, bit 4 (10h) 2ndF; bit 0 always 1 (corrected: bit 0 is the BUSY symbol, set by SYM0ON BFCA and cleared by SYM0OFF BE44; 02h at idle, section 10) | S4 S6 |
| 7902 | 1 | mode: 08 TEXT, 10 CASL, 20 PRO, 40 RUN | S4 S2 |
| 7903 | 1 | angle: 10 RAD, 30 GRAD, 60 DEG | S4 |
| 7904 | 1 | 20 STAT, 40 PRINT | S4 |
| 790D | 1 | display start row. Low 3 bits × 8 = line (corrected: SCROLL and PUTCHR use it AND 07h). Changing it does not move the display; also `OUT 40h,40h+line`. | S4 S6 M |
| 790E | 1 | last selected RAM-disk file | M [E220] |
| 7912–7913 | 2 | first RAM-disk entry | M [E220] |
| 7920 / 7921 | 1+1 | next print column / row (the manual says 7921 = row, 7922 = column; S4 has 7920 = col, 7921 = row) | S4 S8 M |
| 7922 / 7923 | 1+1 | last print column / row | S4 S8 |
| 7932 | 1 | copy of port 13h read at cold start; bit 7 changes PUTCHR's character mapping (corrects M; written at 01:C23Dh) | R EMU |
| 7966 | 1 | INKEY1: current key (52h = several keys) | S6 M |
| 7967–796A | 2+2 | LINE start X, Y | S4 S2 |
| 7973–7974 | 2 | TEXT area start | M |
| 7975–7976 | 2 | TEXT area end | M |
| 797D | 1 | PRINT newline flag | S4 S8 |
| 79A0–79A7 | 8 | ANS (last answer) (confirmed: the ANS key recalls 79A0h; 79C8h is a second copy) | S4 S14 |
| 79B3–79B4 | 2 | BASIC execution pointer | M [E220] |
| 79B5–79B6 | 2 | current BASIC line (corrected: on the G850 BASIC `CALL` saves its text pointer IX here, section 10) | M [E220] |
| 79B9 | 1 | current token | M [E220] |
| 79C0–79C7 | 8 | password | M [E220] |
| 79D8 | 1 | wait for RETURN after PRINT (04 = wait) | S4 |
| 79DB–79DC / 79DD–79DE | 2+2 | GCURSOR / GPRINT X, Y | S4 S2 |
| 79E1–79E2 | 2 | BASIC program start | M |
| 79E3–79E4 | 2 | BASIC program end | M |
| 79E5–79E6 | 2 | WAIT value | S4 |
| 79F9 / 79FA | 1+1 | USING: integer / decimal digit counts | S2 |
| 79FC–79FD | 2 | bottom of BASIC variables (RAMTOP) | M S8 |
| 79FE–79FF | 2 | start of executable BASIC program (corrected: READ/DATA pointer; CLRRUNFL sets it to (79E1h) + 3) | M R |
| 7A60–7A77 | — | last CAL line result | M [E220] |
| 7A80–7A98 | — | last CAL result (11 digits) | M [E220] |
| 7A9C–7A9D | 2 | counter (BCD); survives power-off | S4 |
| 7AA0–7ADD | — | program / FOR / variable pointers (all marked "?") | M [E220] |
| 7B00–7B5F | — | monitor display characters [E220]. G850V USART RX ring 7B00–7BFD [S12]. Forth850 uses it as PAD [S11]. | M S12 S11 |
| 7BB0–7BC7 | — | CAL display line | M [E220] |
| 7C00–7CFF | 256 | input buffer (evaluated) | M S11 |
| 7D00– | — | tokenised input buffer (Forth850 fills it with 0Dh before returning to BASIC) | S11 |
| 7E00–7ED5 | — | BASIC string buffer; 7E00 = INKEY2 (last INKEY$ ASCII) | M S6 |
| 7EE8– | — | line of input | M [E220] |
| 7F35 | 1 | bit 5 set on BREAK (G850V USART) | S12 |
| 7F40–7F4B | 12 | LCD line scratch | M [E220] |
| ~7FF6 | — | SP on entry to machine code / RUN (g800) | S2 |
| 7FFE–7FFF | 2 | end of USER area + 1 = start of the file area | M S4 S7 |

**Registers on entry to machine code** (`CALL` from BASIC, as emulated by g800): HL = 0100h, IX = 7C05h, IY = 7C03h, SP = 7FF6h. [S2][?] Not yet verified on real hardware. (corrected: these are the MON `G` values; BASIC `CALL` enters with IX = 7D04h, IY = 7C08h, SP = 7FF8h on rt850, section 10)

**Monitor / BASIC `CALL [#bank,]addr`:** the manual says the bank is 0…7 [M p.181]. Which window it maps is not yet known.

---

## 7. Open items / work plan

1. ~~**Name the jump table.**~~ First pass done (section 8, Appendix A). Next: confirm the ~ and ? entries, especially the math entry points, on an emulator.
2. ~~**BCD math library (bank 02, also 13).**~~ Done and emulator-verified (section 9): all bank-13 vectors, every numeric BASIC function and operator, all three angle modes, the DMS literal syntax. Remaining quirk: `1E100` parses to 1 without an error.
   - The constant table at C994–C9E4 is the anchor: find the routines that load these constants.
   - Work out the "FAC" accumulator registers in RAM.
3. **BASIC interpreter (bank 01).**
   - Find the keyword table and the dispatch table.
   - Find the expression evaluator, number↔string conversion (VAL/STR$) and the string-heap handling.
4. **Verify the [E220] entries:** C065, C0FD, D7C3, F9BD, FFF7, 9249, 84F7, 871A and the BCxx serial routines. (The BCxx serial routines are confirmed, section 8.4; the others are still unverified.)
5. **Build symbol files and load the ROM into Ghidra.** One overlay per bank, with the bank-0 table and the 93CB trampoline modelled as cross-bank references.
6. ~~**Set up an emulator test bench**~~ (done: `tools/rt850`) (g800 with `emulate_iocs n`, or MAME `pcg850v`) to run calls and observe them.

---

## 8. Findings from the jump-table naming pass (2026-12-04)

All 258 entries now have a name in `research/csv/iocs_names.csv`.

- **Method:** four analysis agents disassembled each entry's final target with `research/tools/dis.py`. I spot-checked the cross-bank helpers and FSUB myself.
- **Tally:** 81 entries are verified from the code (✓), 130 are likely (~) and 47 are guesses (?). (corrected: superseded; all 258 are now tested or read from code, section 10)
- **Tag:** findings below are tagged **[R~]**: our analysis, not yet run on hardware or an emulator.

### 8.1 Three far-call trampolines [R✓]

All three use the same inline format: `CALL x / DB bank / DW addr`.

| Helper | How to call it | Registers | Notes |
|---|---|---|---|
| `93CB` | `JP` from BB6B | AF BC DE HL pass through (section 1.3) | Calls `BAB2` to switch banks |
| `BAF0` | `JP` from BB3B | as 93CB | Inlined copy that writes ports 19h/69h directly; 15 stubs in bank 0 use it |
| `B1B9` | `JP` from BC85 | All main registers kept, but overwrites AF' BC' DE' HL' (works through EX AF / EXX) | Reads the current bank from `IN (69h)`, not from 7900h |

`BB4A` (SETBANK, the `BAB2` routine) maps bank A **without updating 7900h**.

### 8.2 BCD math engine (bank 02, partly bank 13) [R~]

> **Superseded by section 9** wherever the two differ: section 9 records the emulator tests. In particular the 7F31 signs apply only to the core arithmetic, not to every routine.

**Work registers.** Each is 8 bytes in the section 5.1 format.

| Register | Address | Notes |
|---|---|---|
| X | `7F10–7F17` | main accumulator |
| Y | `7F18–7F1F` | second operand; `7F18/7F19` also hold 16-bit integer results |
| Z | `7F20` | |
| W | `7F28` | |

**Flag and scratch bytes**

| Address | Meaning |
|---|---|
| `7F21…` | multiply/divide scratch |
| `7F31` | unpacked signs: bit 0 X, bit 1 Y, bit 2 Z, bit 3 W |
| `7F32` | low nibble = integer range mode for conversions |
| `7F33` | parse flags: bit 1 line-number mode, bit 2 string, bit 4 string variable |
| `7F34` | **error code**; routines return Cy = 1 on error |
| `7F35` | bit 5 = BREAK |
| `7F3A` | current program-line pointer |
| `7F38` | text pointer save |

**Low-level helpers** live in bank 0 at `8010–8170`: `8010`, `801A` and `8024` clear Y, Z and X; `80CD` copies X→Y; `8145` swaps X and Y.

**String operand marker.** When byte 4 of a register is `D0h`, the register holds a string descriptor: pointer at +5/+6 and length at +7. See `7F14`/`7F1C`, CHKSTR (BF0D) and section 5.2.

**Operand order.** Y is the left operand.

| Entry | Name | Operation | Conf. |
|---|---|---|---|
| BEDD | FADD | X = X + Y | ~ |
| BED7 | FSUB | X = Y − X: negates X, then falls into FADD at C4DA | ✓ by spot-check |
| BED1 | BCDMUL | X = X × Y | ~ |
| BECB | BCDDIV | X = Y / X | ~ |
| BEB9 | BCDSQR2 | X = X² | ~ |
| BEBF | BCDSQRT | X = √X | ~ |
| BEC5 | BCDPOW | power function (guess) | ? |

(superseded: the names are now FMUL, FDIV, FSQR and FSQRT, all tested in section 9. BEC5 is not a power function: it is FINT, INT of packed X, section 9.1.)

**Integers ↔ BCD**

- BBB0 (I2F): signed 16-bit integer → X.
- BD5A, BF31, BF37, BF55, BEFB and BF7F: X → integer in `7F18`, each with a range mode in `7F32`. The modes are 01 line number, 04 1..255, 0C 0..255, 08 0..65535, plus signed variants.
- BBB6 (EVALINT): evaluates an expression and converts the result to an integer. (corrected: renamed FTOSINT; it only converts X to a signed 16-bit integer and evaluates nothing, section 10)

**Text ↔ number**

- BF91 (STR2NUM): parses a number literal at IX, through bank 13:FFA9.
- BD42 (HEXVAL): parses `&H` digits.
- BF85 (PRTVAL) and BE17 (ROUNDX): format a number for display.

**Trig and other functions** reach bank 13 through 02:FE55; the angle mode is read from 7903h. Bank 13 has its own vector table at `FFA0+`. (corrected: the table runs FF43–FFFD, section 9.3)

### 8.3 BASIC interpreter helpers [R~]

| Area | Entries |
|---|---|
| Expression evaluator | EVAL BFBB. Number stack at `7Axx`, 8 bytes per slot, level in 79F5 starting at 10h. Operator stack level in 79D6 starting at 50h. Related: FSTKLVL BEF5, OPPOP BE4D (renamed NUMLIT, section 10). |
| Tokens | TOKENIZE BEE3; TOKTXT BEE9 (keyword table at 01:D03B; the name entries themselves start at 01:D23B, section 5.6); LISTLINE BD6F, LN2BUF BBC8 (detokenise) |
| Program lines | LINEFIND BF5B, FINDLINE BE6E, GOTOLINE BF67, NEXTLINE BD7B, PREVLINE BC67, SKIPSTMT BF2B, SKIPLINE BF79 |
| Variables | VARNAME BF19, VARFIND BF13, VARADDR BE9B (fixed A–Z), ARRADDR BEEF, CLRVARS BE95 |
| Memory | MEMINS BD3C and MEMDEL BDC9 move the RAM areas and fix every boundary pointer (7FFE, 7973, 7975, 79E1, 79E3, 77B9). Use these instead of moving memory yourself. |

### 8.4 Files, serial, printer, tape [R~]

| Area | Entries |
|---|---|
| RAM disk (bank 04) | FOPEN BC13, FGETC BC19, FPUTC BC1F, FCLOSE BC25, FEOF BC2B. File number in B (#2 = 40h, #3 = 80h); control blocks at `77BB` (#2) and `77D0` (#3) (corrected, section 10); open flags in `78E5`. Also FILESAVE BDCF, FILEKILL BDBD, directory listing BDD5/BDB1/BDB7. |
| Legacy 11-pin serial | the E220-documented BCDF/BCE2/BCE5/BCE8/BCEB/BCEE/BD15/BFAF/BFB2 are **confirmed on the G850** (✓). The receive buffer is at `7B00` with its pointer in `78E7`. |
| Intel HEX transfer | HEXSEND BE0B (DE = start, HL = end), HEXRECV BE11 |
| Printer (bit-banged on port 18h) | PRTBYTE BCB2, LPTSTR BF25, LPTCRLF BF1F, HDCOPY BBA4 |
| Cassette | CSAVE BD27, CLOAD BD1B, TXTCSAVE BD8D, TXTCLOAD BD93 (the BSAVE/BLOAD statements are 01:FFB8/FFAF) |
| Power | POWEROFF BC79 (halt loop), PWROFF2 BD2D (power off with resume), BATTEST BC70 |

### 8.5 Corrections to earlier sections [R~]

- **7901h bit 0** is not "always 1": BFCA sets it and BE44 clears it, each followed by a redraw of the status symbols. Its meaning is unknown. (now known: the BUSY symbol, section 10)
- **7903h** holds more than the angle mode: bit 0 = low battery, bit 1 = mode keys locked, bit 3 = checked by the direct-calculation handler.
- **78E5h** holds the I/O open flags: bits 1–3 legacy SIO, bit 5 UART, bits 6/7 files #2/#3.
- **Unused jump-table slots:** BC82, BC88, BCA0 and BCA6 are `JP 0000h`.
- **Bank 15h** also holds LCD routines: INSLN (insert line) and the status-symbol drawing.
- **Bank 13h** is a second math library used by BASIC itself (number parsing and trig functions), not only by C.

## 9. Emulator verification of the math routines (2026-12-04) [EMU]

**Test set-up**

- `tools/rt850/rt850` runs the **real ROM** on the Z80 core of the g800 emulator. It has no display window and reads commands from stdin; see `tools/rt850/README.md`.
- `tools/rt850/mkboot.sh` cold-boots the ROM. The ROM shows **"MEMORY CLEAR O.K.? (Y/N)"**, the script answers Y, and the ROM ends idle in RUN mode with 7901–7904 = `02 40 60 00` (CAPS, RUN, DEG). The script saves that RAM to `build/booted.ram`. (Now `tools/rt850/rtbuild.py`, run by `check.py`, does the same on any system.)
- `research/tools/mathtest.py` loads the snapshot and calls each entry point. It compares the core arithmetic with Python `Decimal` on 300+ random cases per operation, with a relative error of at most 1e-11, plus 52 fixed regression cases. **All pass.** (Now: by default `mathtest.py` runs 200 random and 5 fixed cases per operation, `mathtest.py N` for N random ones, with a tolerance of 1e-9; `REL=1e-11` tightens it. Both pass, with the 52 fixed regression cases, on 2026-12-08.)
- Results are tagged **✓✓** (`emulator`) in `research/csv/iocs_names.csv` and Appendix A.
- Typing `+2` RETURN at the RUN prompt displays `2.` and leaves ANS (79A0h) = `00 00 20 00 00 00 00 00` (79A0h is the last numeric result, which the ANS key recalls), so the whole interpreter path works in the emulator.

### 9.1 Two calling conventions

**(a) Core arithmetic in bank 02 works on "unpacked" registers.** X (7F10) and Y (7F18) hold **magnitudes**, with the sign nibble at 0. The signs are kept in **7F31h: bit 0 = X, bit 1 = Y**. The result is in X, with its sign in 7F31 bit 0. Y is overwritten.

| Entry | Name | Operation |
|---|---|---|
| BEDD | FADD | X = X + Y |
| BED7 | FSUB | X = **Y − X** |
| BED1 | FMUL | X = X × Y |
| BECB | FDIV | X = **Y / X** |
| BEB9 | FSQR | X = X² |
| BEBF | FSQRT | X = √X |

**(b) Everything else takes "packed" values** (sign nibble in byte 1, as stored in variables):

- FINT BEC5, FCOS BBAA, FADDP BE7A, the bank-13 functions, I2F BBB0, the integer conversions, STR2NUM, HEXVAL and PRTVAL.
- These routines unpack and repack internally.

**Converting between the two** (bank 0, call directly):

| Address | Operation |
|---|---|
| `818A` | unpack X: sign nibble → 7F31 bit 0 |
| `81AC` | pack X: 7F31 bit 0 → sign nibble |

`81BB` is not an unpack: it rounds unpacked X from 12 to 10 digits, as BASIC does (✓✓, section 10). 818A overwrites all of 7F31h; 819E packs Y, then X.

**Errors:** Cy = 1, with **A = (7F34h) = the BASIC error number in BCD**.

| Code | Meaning | Example |
|---|---|---|
| 20h | overflow | 9e99 × 9e99 |
| 21h | divide by zero | |
| 22h | illegal operation | √−4, ln(−0.3), FACT(0.5) |
| 33h | out of range | integer conversions |

Underflow returns 0 without an error.

### 9.2 Integer ↔ number, text ↔ number (packed)

| Entry | Name | Behaviour |
|---|---|---|
| BBB0 | I2F | signed 16-bit integer **at 7F18/7F19** (not HL) → X. 12345 → `00 40 12 34 50 00 00 00`; −12345 → `00 48 12 34 50 …` |
| BF37 | FTOUINT | X → unsigned 16-bit in 7F18 (also HL/DE); 123450 → error 33h |
| BEFB | FTOBYTE | X → 0..255 in 7F18 (also HL); 256 → error 33h |
| BF55 | FTOBYTENZ | X → 1..255; 0 → error 33h |
| BD5A | NUM2INT | converts, but with a 0..255 range check (mode 0Ch) |
| BF91 | STR2NUM | parses a decimal literal. **IX must point one byte before the first character** (the parser pre-increments) and is left after the number. A leading "-" is not part of the literal. "1E100" gave 1 with no error (quirk). |
| BD42 | HEXVAL | up to 10 hex digits as **signed 40-bit**, with the same IX = text−1 convention. "FFFF" = 65535; "FFFFFFFFFF" = −1. |
| BF85 | PRTVAL | formats X as text at 7A80h, 25 characters with the decimal point aligned at 7A8Bh. −31.4159265359 → `-31.41592653`. |
| BDE7 | XSWAPM | exchanges X with 79C8h–79CFh |

### 9.3 Bank-13 vector table FF43–FFFD

The full list, with confidence and callers, is in **`research/csv/bank13_vectors.csv`**.

**How the vectors were identified**

- Calling each vector on the emulator with X = 0.5, 2, −0.3 (and X = 5, Y = 3 for two-operand vectors).
- BASIC's **function dispatch table at 02:E5DC**: one word per token from 80h (MDF), so the entry for token t is at E5DC + 2·(t − 80h). Each entry points to a 9-byte wrapper at 02:C0xx, which far-calls 13:FFxx.
- A scan of every far-call site into bank 13.

**How to call them:** use a far-call stub such as `FN: CALL 0BB6Bh / DB 13h / DW 0FFxxh`, then `CALL FN`. All values are packed. Trig functions use the angle unit in 7903h (10h = RAD, 30h = GRAD, 60h = DEG, the boot default; all three ✓✓, e.g. sin 0.5 rad = 0.479425538612, asin 0.5 = 33.3333333333 grad). Errors set Cy = 1 and put the code in 7F34h; **A is undefined** for the bank-13 vectors (only the bank-0 core routines also return it in A).

**Single-argument functions (packed X)** — all ✓✓

| Vector | Function | Vector | Function |
|---|---|---|---|
| FF5E | CUR (∛x) | FF79 | TAN |
| FF61 | SQU (x²) | FF7C | COS (also IOCS BBAA) |
| FF64 | RCP (1/x) | FF7F | SIN |
| FF67 | TEN (10^x) | FF82 | SQR |
| FF6A | hyperbolic family, chosen by **token in 7F0Ah**: 8A sinh, 8B cosh, 8C tanh, 8D asinh, 8E acosh, 8F atanh | FF85 | MDF: rounds X to the PRINT USING format (79FAh − 1 decimal places; no-op without USING) |
| FF6D | FACT (x!; error 22 if not an integer) | FF88 | CUB (x³) |
| FF70 | ATN | FF8B | EXP |
| FF73 | ACS | FF8E | LOG (log₁₀) |
| FF76 | ASN | FF91 | LN |

**Two-operand functions** — all ✓✓

| Vector | Operation |
|---|---|
| FF9D | X = Y − X |
| FFA0 | X = X + Y (also IOCS BE7A) |
| FFA3 | X = Y op X, where op is the character `+ - * /` in **796Dh** (used by CONST calculation) |
| FF94 / FF97 / FF9A | X = (stack top) ^ X, / X, × X. The left operand is the **evaluator stack** top slot at `7A00h + (79F5h) − 8` (79F5h = 10h when empty, so one pushed value is at 7A10h with 79F5h = 18h). The slot is popped. |

**Number parsers** (all ✓✓). IX must point one byte before the text; IX is left on the last character consumed. `&H` is not handled here (use IOCS BD42). Each entry sets two independent switches:

| Vector | Target | 7F33h bit 1 | DMS literals (773Eh) |
|---|---|---|---|
| FF52 | 13:C890 | cleared (full number) | on (773Eh = 1) |
| FF58 | 13:C895 | kept from caller | on |
| FF55 | 13:C89C | cleared | off (773Eh = 0): stops at ° |
| FF5B | 13:C8A1 | kept from caller | off |
| FFA9 | — | dispatcher used by IOCS BF91 | |

- 7F33h bit 1 = 1 is line-number/integer mode: parsing stops at `.` (`123.5` → 123).
- **DMS literal syntax:** `d°m′s″` with ° = **DFh**, ′ = **27h**, ″ = **F8h** (the G850 character, *not* ASCII `"` 22h — that is why `12°30'15"` gave error 10). Seconds may have a fraction (`12°30'15.5″`). Minutes/seconds > 59 give error 33. The result is decimal degrees with flag nibble 4: `1°30'36″` → 1.51, `12°30'` → 12.5. This matches the manual's VDEG example.

**Internal helpers** (✓ from the code unless noted)

| Vector | Function |
|---|---|
| FF46 / FF49 | pack / unpack X (the bank-0 helpers 81AC and 818A delegate here) |
| FF4C / FF4F | pack / unpack Y |
| FF43 | Cy = 1 if \|X\| ≥ 9999.99999862 (✓✓; purpose unknown) |
| FFAC / FFAF | copy X↔W (7F28) |
| FFB2 | copy X→Y |
| FFC4 | copy Y→Z (7F20) |
| FFB5–FFE2 | save/restore the flag nibbles kept in 7740h/7741h |

**Not math**

| Vector | Function |
|---|---|
| FFA6 | calculator DMS answer: DMSCHK + DMSNORM (12:FFE8/FFEB), read from code |
| FFE5–FFF7 | editor/mode state helpers (guess) |
| FFFA / FFFD | require PRO mode (✓ from the code) |

**Other BASIC functions in bank 02** — all ✓✓; full list in **`research/csv/bank02_functions.csv`**. Call with bank 02 selected (far call `DB 02h / DW addr`); values packed.

| Token | Function | Address | Notes |
|---|---|---|---|
| 81 | REC | 02:C17E | needs **79F2h = 2** (argument count); r on the evaluator stack (7A10h, 79F5h = 18h), θ in X. Result: X and variable Y (7808h) = x, variable Z (7800h) = y. REC(12,30) → 10.39230485, 6 |
| 82 | POL | 02:C197 | same setup; X and Y (7808h) = r, Z (7800h) = θ in the current angle unit. POL(8,6) → 10, 36.86989765 |
| 98 | INT | 02:CABE | = IOCS BEC5 |
| 99 | ABS | 02:CAF1 | |
| 9A | SGN | 02:D674 | −1 / 0 / 1 |
| 9B | DEG | 02:C0F9 | dd.mmssrr → decimal degrees (30.5230 → 30.875) |
| 9C | DMS | 02:C11B | only sets flag nibble 4; the value stays decimal degrees and the display formats it as d°m′s″ |
| A0 | RND | 02:C14A | X < 1: 0 < r < 1; integer n: 1…n; the seed advances on each call |
| A3 | NOT | 02:D5FE | NOT 5 = −6 |

**Binary operators** (left operand on the evaluator stack, right in X, result in X; dispatched by character at 02:E5A0) — all ✓✓

| Char/token | Operator | Address |
|---|---|---|
| `*` / `/` / `^` | multiply / divide / power | 13:FF9A / FF97 / FF94 |
| `\` (5Ch) | integer division (÷0 → error 21) | 02:FBD7 |
| MOD (C6h) | remainder, sign of the dividend (−17 MOD 5 = −2) | 02:FC16 |
| AND (A1h) | bitwise AND (−1 AND 255 = 255) | 02:D61D |
| OR (A2h) | bitwise OR | 02:D614 |
| XOR (default branch) | bitwise XOR (12 XOR 10 = 6) | 02:D66B |

## 10. Findings from the developer-guide pass (2026-12-04) [EMU]

The developer guide (`../docs/g850/`, starting at `00-introduction.md`; until 2026-12-05 it was also merged into one `DEVELOPER_GUIDE.md`) was written with 73 example programs, each run on rt850 (193 by 2026-12-08). 124 IOCS entries are now marked "emulator" in `research/csv/iocs_names.csv`. The rt850 harness gained:
- LCD memory, read back as text through the ROM font;
- the 1 s timer;
- queued keys, including SHIFT and BREAK;
- a log of port writes;
- the `build/user.ram` snapshot (USER area 0100–1FFF).

The corrections to earlier sections of this file:

| Topic | Finding | Guide |
|---|---|---|
| Error convention | Cy = 1 and 7F34h = code are reliable. A = code only for bank-0 core routines (FDIV, FTOBYTE…); bank-13 vectors leave A undefined | 2.5 |
| BB6B / BC85 | both return the target's registers unchanged; BC85 only additionally destroys the alternate set | 2.4 |
| BFF4 ("RUN") | it is the restart entry: warm start only if the power-off marker is in 7F20h–7F27h, otherwise "MEMORY CLEAR O.K.?". Safe exit to BASIC: `JP BD48h` | 2.2, 4.10 |
| BASIC `CALL` | entry: HL = DE = address, A = bank, BC = 0, IX = 7D04h, IY = 7C08h, SP = 7FF8h; IX saved in 79B5h; Cy cleared on return. MON `G`: HL = address, IX = 7C05h, IY = 7C03h, SP = 7FF6h | 4.10 |
| CLS BDAB | BASIC statement handler: needs IX on the byte before 0Dh or `:`, otherwise error 10h. Clear the screen with RPTCHR (A = 20h, B = 90h, DE = 0) | 3.2 |
| RPTCHR | never scrolls; stops after row 5 with DE = 0600h, B = characters left | 3.2 |
| 7901h bit 0 | BUSY symbol (SYM0ON BFCA / SYM0OFF BE44); SYMDISP BC7C takes HL = 4-byte symbol flag block | 3.6 |
| 790Dh | LCD page shown as screen row 0 (hardware scroll); column 144 holds the status symbols | 3.1 |
| Statement dispatch | bank 0 `B039h + 3·token`: flags + bank, then address. LINE 0D:C308, CIRCLE 0D:C8C5, PAINT 0D:D614, PSET/PRESET/GPRINT/GCURSOR 0E:C9B6/C9E7/C889/C9FB, LOCATE 02:E930, PRINT 01:CC33. Handlers accept IX = ASCII arguments − 1 | 3.9 |
| Graphics | mode 777Fh (0 reset, 1 set, 2 XOR); line pattern 777Dh (boot value 0 draws nothing); point/line/box 0D:FFD0–FFD9, circle block 0D:FFC4, PAINT 0D:FFC7 (needs 1440 free bytes) | 3.8 |
| BEEP | far call 0E:FF9A: A = tone, BC = cycles, DE = beeps; port 18h C0h/00h; ≈1017 + 136·A T-states per cycle | 4.7 |
| BCDC / BE32 | BCDC arms key auto-repeat (not APO start); BE32 is the auto power-off path. GETKEY returns 7Eh when APO expires | 4.6 |
| WAITSEC | Cy = 1 in both outcomes; test B (0 = full time) | 4.6 |
| Line input | INPROMPT, then EDGETKEY → EDKEY until 0Dh; text at 7C00h | 4.4 |
| KEY2ASC | 3 columns per key at 8AC5h (plain, SHIFT/2ndF, CAPS); keyword keys return FEh + token in B; SHIFT = port 13h bit 0 adds 80h | 4.1 |
| EVAL | `IX = text − 1, IY = 7D00h − 1, CALL TOKENIZE; IX = 7D00h − 1, CALL EVAL` evaluates typed text | 5, part 3 |
| String functions | dispatch word with bit 15 clear = string argument (real address has bit 15 set); LEFT$/RIGHT$/MID$ dispatched from 02:DFBC with arguments on the evaluator stack; concatenation needs adjacent strings in 7E00h; no INSTR | 5, part 2 |
| Variables (corrects 5.3) | type bits in the second name byte (+40h string, +80h array; 20h = one-letter string array); +4/+5 dimensions, +6 element size, data from +7; table grows down from 7700h | 5, part 3 |
| TOKENIZE | converts a GOTO/GOSUB line number to `1F hi lo` when `:` or 0Dh follows it (earlier notes said it never did) | 6.2 |
| BASIC ↔ TEXT, loaders | BAS2TXT BDA5 / TXT2BAS BD9F replace the target area (TXT2BAS empties the program first); FLOADTXT BC01 imports a **DAT** file into TEXT; FILELOADS BDDB loads a BAS file; both take (790Eh) = 1-based file number. FILELOADS with (790Eh) = 0 crashes (unbalanced stack); a number past the end of the list loads stale data with Cy = 0 | 6.3, 6.4 |
| CLRBAS / CLRTXT | A = screen row; ask "DELETE OK? (Y)", return Cy = 1 for Y; delete nothing | 6.3 |
| ISFNCHR | Cy = 0 for `0-9 A-Z a-z # $ % & ' ( ) - @ ^ _ { }` and A1h–DFh; backquote is not valid | 6.4 |
| POINT | 02:FF52 (function token ADh): x on the evaluator stack, y in X, 79F2h = 2; X = 1 / 0 / −1 (off screen). Works outside a running program | 3.10 |
| Banks 0Dh/0Eh vectors | 0D:FFDC–FFFD are line-editor key actions (insert, BS, DEL, TAB, INS, cursor moves); 0E:FF8E–FFFD are statement handlers (PASS, POKE, PIOSET/PIOPUT, IF/ELSE/ENDIF, FOR/NEXT, WHILE, REPEAT, SWITCH…). Full table: `research/csv/bank0d0e_vectors.csv` | 3.10 |
| IOCS names (2026-12-05) | All 258 entries are now tested (215) or read from code (43) (216 and 42 by 2026-12-08). 19 renamed because the old names were wrong: EVALINT→FTOSINT, OPPOP→NUMLIT, EVALINIT→USINGSET, RUNPROG→PRTVALP, EXECSTMT→PRTVALNU, SAVEPTRS→USINGSAVE, RESTPTR→USINGREST, CLRCONT→USINGEND, BASRUN→RUNLOOP, TSTFLAG→PWCHECK, CALCLINE→SHOWANS, CALCANS→CONSTCALC, KEYDISP→MODEKEY, PRNHAND→BATTCHK2 (= BATTCHK), KANAKEY→EDGETKEYD, UNKNOWN BDF9→FILESMENU, BSAVE/BLOAD/BLOADV→TXTCSAVE/TXTCLOAD/TXTCLOADV (cassette ASCII TEXT lines, not machine code). Old names stay as aliases in g850.inc | 8, 9 |
| No "run BASIC" entry | No IOCS entry executes a BASIC statement or runs the program; RUNLOOP (BFB8) is the RUN-mode prompt loop. (A subroutine can still be run from a CALLed routine: see "Running BASIC from machine code" below) | 9 |
| BASIC CALL arguments | the CALL handler reloads IX from 79B5h after RET: `CALL 259,(x,y)` works with GET2INT (BC3A) and storing IX back to 79B5h | 9.1 |
| Statement table flags | bank = flags AND 3Fh; bit 7 = allowed in a program, bit 6 = allowed in direct mode. AUTO (flags 53h) is a bank-13h statement (13:FFFA) | 3.9 |
| ROM bugs | SELFTEST (BCA9) overwrites RAM; RDPEEK (BFA9) steps the pointer back even at end of data; DIRFIRST writes the size one byte too far; LPRSTR (BD4B) ignores HL/B and prints 7F10h; PRTFLUSH returns Cy = 0 even on failure; LCDON does not undo LCDOFF (use LCDINIT); FSIZESTR (0F:FFD0) repeats its last digit; FILELOADS with (790Eh) = 0 returns to a wrong address | 6, 8, 10 |
| Banks 01h/03h/0Fh vectors | all identified: bank 01h OPEN/CLOSE/NEW handlers, calculator keys, editor row table, line-number and detokenise helpers; bank 03h file/TEXT menus, message display, mode keys, MON; bank 0Fh TEXT editor menus, USING/LCOPY/SPOUT/SPINP/HDCOPY handlers, search/replace hooks. Bank-0 helpers 94A1h–94D4h map a bank and call its FFxx vector directly | 10 |
| STR$ exponent flag | 79DFh bit 0 is set by STR$ when it chooses exponent form and is cleared only by the PRINT path (02:EF25h, `AND 0FCh`). Calling STR$ (02:F4BC) repeatedly from machine code needs the bits cleared first, or later numbers come out as `-5.E-01` | 5, part 1; 7.8 |
| USING | 79F8h flags (08h exponent, 20h comma), 79F9h integer places (sign included), 79FAh decimals + 1. PRTVAL truncates; STR$ truncates | 5, part 1 |
| FTOINTM | range classes in 7F32h low nibble: 0 = 0..65535, 1 = 1..65279, 4/5 = 0..255, 6 ≤ 80, 7 ≤ 22, bit 3 allows 0, 0Ah = −32768..32767 | 5, part 1 |
| RAM layout | (7FFEh) → 19h-byte volume header → TXT/BAS files → (77B9h) DAT files → (7973h) TEXT → (79E1h) BASIC → (79E3h) free → (79FCh) variables → 76FFh | 6.1 |
| Files | FCBs #2 = 77BBh, #3 = 77D0h; FOPEN takes HL = 11-byte name (8+3), opens existing DAT files only (create with FINIT); 77ABh bit 0 selects DAT vs TXT/BAS name search; MEMINS/MEMDEL close open files | 6.4 |
| SIOINIT BFC4 | cold-start system defaults, not only serial (resets RAM hooks, 0038h, IRQ mask, port 70h) | 6.7 |
| Other banks' vectors (2026-12-05) | every JP vector at the top of every bank is now identified (guide ch. 11): bank 01h FFA6–FFFD and FF0E–FF2F (LIST, RENUM, DELETE, DIM, TRON/TROFF, LPRINT, LLIST, BLOAD/BSAVE, KEYHALT, LPRTEXT, cold start), bank 02h FEE3–FFFD (DMS2DEG/DEG2DMS, APPLYOP, ASSIGN, LET, angle/WAIT/RANDOMIZE/OUT/RESTORE statements, program-control statements, 8 `JP 0000h`), banks 04h–0Ah (ROMAKANA, FILES/LOAD/LFILES, ASMMENU, TESTMODE, C heap malloc/free, C runner/compiler links), bank 10h C-library graphics, bank 12h DMS helpers, banks 14h/15h PIC tools. Banks 07h, 0Bh, 0Ch, 11h have no table | 11 |
| Hidden BASIC form | `CALL #R,addr` (00:9555h) runs code with the expansion ROM mapped over 8000–BFFF (port 19h bit 6), via 02:FEFB | 11.2 |
| More ROM quirks | LPRINT/LLIST/LFILES with no printer skip silently (Cy = 0); ROMAKANA uses REG_Y (7F18h) as scratch; LOAD returns A = old ERRCODE on success; KEYHALT returns with interrupts disabled; PRTVALF swaps IX with (7F38h) only at the end; MANTRND writes into Y; C gprint (10:FFF7) only works with B = 0 | 11 |
| Array layout (2026-12-05) | entry +4 = last dimension, +5 = first dimension of a 2-D array (0 for 1-D); elements row by row, last index fastest. 5.3 and the guide's 5.13 had the order reversed | 5.13, 7.10 |
| Running BASIC from machine code (2026-12-05) | possible from a routine CALLed by a running program: jump into the statement loop at 00:A3FEh with IX on a tokenised `:GOSUB ref:CALL resume`; RETURN comes back to that text. Errors make the loop RETURN (A3B7h) to whoever entered it, so a return target is needed (the BGOSUB macro unwinds to the CALL statement's frame, return address A35Ah). GOSUB stack: 2-byte pointers at 79xxh, index 79F4h (50h–64h) | 7.10, 9 |
| ERASE | `ERASE R` deletes one array (0E:FFDCh, token 3Ah, allowed in direct mode) | 7.10 |

## Appendix A — IOCS jump table, bank 0, BB2F–BFFC [R✓ decoding; names R~]

Generated with `python3 research/tools/jumptable.py --md` from `research/csv/iocs_names.csv`, which also holds the inputs, outputs and evidence for each entry.

- "→ Bank:Final" is where the entry ends up after following JP chains and far calls. A final address below C000 is bank-0 code.
- Conf.: ✓✓ tested on the emulator (section 9), ✓ verified from the code, ~ likely, ? guess.

| Entry | Kind | → Bank:Final | Name | Conf. | Description |
|---|---|---|---|---|---|
| BB2F | FAR | 0E:CEA0 | SIOPWROFF | ✓✓ | Serial shutdown before power-off: CLOSSR (port 15h, 18h = 0) and USART reset pulse (74h = 1, 73h 0/1/0, 74h = 0) |
| BB35 | FAR | 12:CE6C | DATBOOT | ✓ | Unused (no callers): finds the first DAT file of size field 0822h (capacity 800h), sets its used size to 0800h, copies 2 KB from 12:C66Ch (factory 'SHELL ver 1.1 Chip Drive OS' C source) into it; if the USER area is exactly 0100h-08FFh also copies it to 0100h; jumps into the file data if its first byte is 37h. Not for custom code |
| BB3B | JP | 00:BAF0 | FARCALL2 | ✓ | Alternate far-call trampoline (BAF0): like 93CB, maps bank (masks port 19h, OUT 69h, 7900h shadow), jumps to addr; return goes via 93F1 bank restore |
| BB3E | FAR | 01:E452 | DELLINES | ✓✓ | Delete a range of BASIC lines; moves the rest of the program down, then CLRRUNFL (BE26) and IORESET (closes files #2/#3). Tested: exf_dellines |
| BB44 | FAR | 01:FDFE | COMISOPEN | ✓✓ | COM channel open for the current 11-pin mode? port 60h AND 3: 0 needs 78E5h AND 0Eh, 2 needs 78E5h bit 5, 1/3 -> Cy = 1 |
| BB4A | JP | 00:BAB2 | SETBANK | ✓ | Map ROM bank A at C000-FFFF: clears high nibble of port 19h then OUT 69h,A. Does NOT update shadow 7900h |
| BB4D | FAR | 02:D771 | OPEQ | ✓✓ | BASIC '=' operator (02:D771). Both strings (byte4=D0h) -> byte compare of length+bytes, else numeric compare. Siblings in bank 02: < D6C3, > D760, >= D6AA, <= D68F, <> D7DF (internal op codes 3C,3E,61,62,63) |
| BB53 | FAR | 01:EA80 | SIOERR | ✓✓ | Driver code -> BASIC error via table 01:EA97: 01->80 02->82 03->81 04->60 05/06->41 07->87 08->95 09->96 0A->85 0B->12 0C->77 0D->22 0E->72 0F->99. Note A=0 returns Cy=0 |
| BB59 | FAR | 0E:CCC3 | SIOPEEK | ✓ | G850V USART: peek RX ring without consuming (handles EOF char 78EFh->1Ah, CR/LF) |
| BB5F | FAR | 04:F440 | FPEEKC | ✓✓ | Peek next byte of an open RAM-disk file; destroys BC DE HL, keeps IX IY |
| BB65 | FAR | 0E:CD2C | SIOPEEKW | ✓✓ | Wait until the USART buffer has a byte, peek it |
| BB6B | JP | 00:93CB | FARCALL | ✓ | JP 93CBh far-call trampoline (agrees with CSV) |
| BB6E | JP | 00:A7E6 | ERRLINE | ✓✓ | Print message on NEXTROW row (scrolls); sets 7903h bit1 (mode-key lock), clears 7901h bit0 (BUSY), redraws symbols, updates 79DAh/7965h |
| BB71 | JP | 00:A963 | INPSTART | ✓✓ | INPROMPT with the prompt '<' (00:A963 loads 3Ch and joins INPROMPT at A969) |
| BB74 | FAR | 01:B282 | EDUPDOWN | ✓ | ROM line editor up/down handler (bank 1 mapped): in the RUN/PRO main loop recalls the previous/next program line into the edit line (79E1h/79E3h, 7F3Ah), or moves inside a multi-row line; depends on 79DAh/79D9h/7F35h state. Not for custom code |
| BB7A | FAR | 01:B326 | EDCTRLKEY | ✓ | ROM editor handler for left/right and edit-mode switch of a program line (79DAh bit 2/5); falls into EDKEY core B626h. Main-loop state only. Not for custom code |
| BB80 | FAR | 01:B391 | EDENTER | ✓ | ROM RETURN handler: tokenises 7C00h (A620h/A678h), stores a numbered line (9EFBh) or executes it; main-loop state. Not for custom code |
| BB86 | FAR | 01:B626 | EDPUTCH | ✓✓ | EDKEY core (00:B626h) through a far call: same effect as EDKEY BFDFh but the caller's bank is restored (EDKEY leaves bank 1 mapped) |
| BB8C | FAR | 01:C9A4 | CLRBELOW | ✓✓ | Fill rows (7923h)+1..5 with spaces (all rows if 7923h=FFh) |
| BB92 | FAR | 01:B490 | EDGETKEY | ✓✓ | Line editor key input (far 01:B490): waits, converts with locks, clears 2ndF after a key. Lock keys come back as 10h/11h/13h/14h (not applied). Arrows 1Ch-1Fh, BS 08h, INS 12h, CLS 0Ch, RETURN 0Dh. Destroys BC HL and alternate set |
| BB98 | FAR | 01:E053 | RENUM | ✓✓ | RENUM command. Errors (program unchanged): 41h >65279/bad number, 43h new<=previous line, 40h old missing, 10h syntax. Ends with CLRRUNFL |
| BB9E | FAR | 01:C8D8 | LISTCMD | ✓✓ | PRO-mode LIST command; sets 79DAh bit2, clears bit5 (editor state). Above last line -> Cy, 40h; trailing text -> 10h |
| BBA4 | FAR | 0F:C061 | HDCOPY | ✓✓ | Screen hard copy to a serial dot printer (ESC sequences 0F:C32Dh, bit-banged like PRTBYTE). Only if port 60h mode 0, 78E5h AND 3Eh = 0 and IN 1Fh = 05h; else returns at once (tested: Cy = 0, nothing sent) |
| BBAA | FAR | 02:C093 | FCOS | ✓✓ | COS of packed X in current angle mode (7903h); far call 13:FF7C |
| BBB0 | FAR | 02:E160 | I2F | ✓✓ | Signed 16-bit integer at 7F18/7F19 -> packed X |
| BBB6 | FAR | 02:ED8C | FTOSINT | ✓✓ | X -> signed 16-bit integer (FTOINTM mode 0Ah). Does NOT evaluate text despite the name; proposed name FTOSINT. Used by graphics statements for coordinates |
| BBBC | FAR | 01:D693 | EDSCROLL | ✓ | Program-line editor: scroll the edit window to the previous (FFh, via PREVLINE) / next (01h) program line and redraw; other A clears 7965h bit 1. Editor state only |
| BBC2 | FAR | 01:D5D3 | EDSHOWLN | ✓ | Load program line (7F3Ah) into the editor: sets 796Eh bit 0 (continuation indent), detokenises it with its number into 7C00h, cursor at the end, row table for 22-column continuation rows, 7926h = FFh, prints it |
| BBC8 | FAR | 01:D898 | LN2BUF | ✓✓ | LISTLINE variant with space instead of ':' (editor form); no space in TEXT mode (7902h bit3) |
| BBCE | JP | 00:9AC8 | CONTRAST | ✓✓ | LCD contrast screen: SP = 7FF8h, '*** LCD CONTRAST ***'; up adds 1 to 779Ch (max 0Ah, BB2Eh), down subtracts 1 (min 00h, BB2Dh), each sent as OUT 40h,80h+n; CLS leaves through BASMODE |
| BBD1 | FAR | 02:EBC3 | CMD_IF | ✓✓ | One-line IF statement handler. Not for custom code: hands control to the statement loop via 7F36h/7F3Ah |
| BBD7 | FAR | 02:EC11 | SKIPEOL | ✓✓ | Same code as SKIPLINE BF79 (both JP 02:EC11) |
| BBDD | FAR | 01:FE57 | COMEOF | ✓✓ | EOF(COM): 77A8h = 1; legacy input (78E5h bit 1) -> RDPEEK, UART -> SIOPEEKW; errors 85h not open, 80h legacy data exhausted |
| BBE3 | FAR | 0E:D065 | UARTEOF | ✓✓ | USART EOF test via SIOPEEK; errors through SIOERR |
| BBE9 | FAR | 0E:CBCB | SIOPUT | ✓✓ | G850V USART send; waits for CTS (port 63h bit 3) when 77E5h bit 1; tested error paths only (no USART in emulator) |
| BBEF | FAR | 0E:CD7F | SIOGET | ✓ | G850V USART: receive byte (blocking with timeout, BREAK), clears peek flag 77A7h bit1 |
| BBF5 | FAR | 0E:CD94 | SIOOPEN | ✓✓ | Open G850V USART: 0038h=JP BC37h, ports 63h=0, 60h=2, 74h=1, 73h reset pulse, 70h=08h+n (n=0 300 .. 5 9600 bps from one-hot 78EDh), 71h mode 4Eh(+parity) then 10h,05h; does NOT set 78E5h bit 5. Tested: exf_uart |
| BBFB | FAR | 0E:CDD7 | SIOCLOSE | ✓✓ | Close G850V USART: send EOF char (78EFh), XOFF if flow control, wait TX empty, shut down (60h=0, 74h=0). Tested error path: exf_uart |
| BC01 | FAR | 04:F7D1 | FLOADTXT | ✓✓ | Import a DAT file as TEXT lines (CR, LF or CRLF separated, empty lines skipped, stops at 1Ah/used size), numbered by the step at 78E3h (10). Sets then clears 77ABh bit 0. Bad index not reported (7F34h=94h, Cy=0) |
| BC07 | FAR | 04:F1C4 | FINIT | ✓✓ | Create a DAT (FCh) file at the end of the DAT list: header 22h bytes, +11h=22h+BC, +16h=1, data=1Ah. If it exists asks FILE INITIALIZE OK? (Y) on row 4: Y resizes/empties, other key Cy=0 unchanged. Closes open files (MEMINS). Tested: exf_fwrite, exf_finitq |
| BC0D | FAR | 04:F6EC | FSAVETXT | ✓✓ | Write the TEXT area into an EXISTING DAT file as lines without numbers + 0Dh 0Ah, then 1Ah; asks 'FILE OVERWRITE OK? (Y)' on row 4 if not empty (other key: Cy = 0, A = key). Reverse of FLOADTXT |
| BC13 | FAR | 04:F2EC | FOPEN | ✓✓ | Open an existing DAT file; FCB #2 at 77BBh, #3 at 77D0h (20 bytes: name, +0Bh mode, +0Ch header, +0Fh last byte, +12h position); sets 78E5h bit 6/7 and header +19h=mode. Copies name to 7E00h. Tested: exf_fread, exf_fround, exf_ferrors |
| BC19 | FAR | 04:F42C | FGETC | ✓✓ | Read next byte of open file; destroys BC DE HL |
| BC1F | FAR | 04:F54F | FPUTC | ✓✓ | Write byte; a file of capacity N takes N-1 bytes (last is the 1Ah); destroys BC DE HL |
| BC25 | FAR | 04:F5DF | FCLOSE | ✓✓ | Close: output/append writes 1Ah at position and stores used size (incl. 1Ah) at header+16h; clears header+19h, FCB, 78E5h bit |
| BC2B | FAR | 04:F696 | FEOF | ✓✓ | EOF test for an input file |
| BC31 | FAR | 04:F917 | FLOF | ✓✓ | Tested on input (4) and output (8 -> 1 after 7 bytes) |
| BC37 | JP | 00:B9B9 | IRQ | ✓ | IM1 interrupt handler (agrees with CSV) |
| BC3A | FAR | 02:F627 | GET2INT | ✓✓ | Parse '(expr,expr)' (graphics (x,y)): EVAL + EVALINT on each; 2nd must end with ')' (7F37h bit5). Destroys IY, X, Y, eval stacks. Use after BASIC CALL: CALL 259,(x,y), then store IX in 79B5h |
| BC40 | FAR | 0E:CA08 | LCDRDPIX | ✓✓ | Read the LCD byte containing pixel (x,y) (0E:CA08) |
| BC46 | FAR | 0E:CA38 | LCDWRBYT | ✓✓ | Write B to column x of the page holding y; ignored off screen (0E:CA38) |
| BC4C | JP | 00:87C1 | LCDOFF | ✓✓ | LCD power-down: commands AEh, A5h, 24h (busy-wait before each), OUT 1Ch,0. Undo with LCDINIT (BFD6h), not LCDON |
| BC4F | JP | 00:B860 | BUF2XY | ✓ | Line-start table 7913h+ (start index of each screen row, FFh unused) -> row B; C = A - start; row 0 adds (792Bh) (start column) and wraps at 24; later rows add 2 when 796Eh bit 0 (program-line indent). Only AF, BC, HL |
| BC52 | JP | 00:B8E6 | EDCURON | ✓ | Show the editor cursor: screen position (7920h) from 7929h/792Ch/7928h; at the end of the line draw '_' and store 7922h, else set 7965h bits 2+4 (blinking block); the character under the cursor is kept in 79E8h |
| BC55 | JP | 00:B7BF | EDCURPOS | ✓ | Recompute the cursor row/column for index (7924h) with BUF2XY and scroll the edit window (7928h, 792Ch) so the cursor row is visible, redrawing the line |
| BC58 | JP | 00:B93A | EDCHKEND | ✓ | After the line grew: extend the line-start table 7913h+ for the rows the text now covers; with 796Eh bit 0 open a new screen row (B97Fh) |
| BC5B | JP | 00:B99A | EDCUROFF | ✓ | Remove the cursor: print a space at (7920h) if the old index was the end of the line, else reprint the saved character 79E8h when 7965h bits 2 and 4 are set |
| BC5E | JP | 15:C1CE | INSLN2 | ✓✓ | Same routine as BE65 (JP 868Bh -> 15:C1CE) |
| BC61 | FAR | 01:D7FD | EDREDRAW | ✓✓ | List the program lines that follow line (7F3Ah) on rows D+1..5 (number, space unless TEXT mode, detokenised text), blank the rows after the last line. Destroys all registers, 7C00h/7D00h |
| BC67 | FAR | 02:F30F | PREVLINE | ✓✓ | Pass (7F3Ah)-1 to get the line before the current one |
| BC6D | JP | 00:8E9E | BATTCHK | ✓✓ | If 7903h bit0 (low-battery flag) clear: BATTEST with A=0Fh; if low set 7903h bit0 and redraw symbols |
| BC70 | JP | 00:8ED1 | BATTEST | ✓✓ | OUT 1Eh,1 (test load), delay, read port 1Dh bit0 (twice), OUT 1Eh,3. Returns A=03h; BC DE HL kept |
| BC73 | FAR | 06:C002 | TESTMODE | ✓ | Factory diagnostic menu '* PC-G850V V1.02 CHECK *' (RAM/ROM/11PIN/LCD/KEY/SHOCK/AGING/L.B,ESD/CURRENT) |
| BC79 | JP | 00:8E4F | POWEROFF | ✓✓ | LCD off, serial off, OUT 1Eh=2, 17h=0Fh, 70h=2, DI, 18h/11h=0, 12h=40h, HALT loop (port 1Ch cleared each time). Wake-up = restart via 0000h |
| BC7C | JP | 15:C02B | SYMDISP | ✓✓ | Draw status symbols in LCD column 144 from the block at HL (15:C02B); HL=8521h (zeros) blanks them |
| BC7F | JP | 00:9614 | CASLMODE | ✓✓ | Enter CASL: bank 3 JP FFE5h -> D610h (7902h bit 4), shows '*** CASL ***' menu |
| BC82 | JP | 00:93BF | UNUSED | ✓ | Unused slot: JP 0000h (RAM restart vector, normally JP BFF4h -> 93BFh = start BASIC bank 1 at FFFDh) |
| BC85 | JP | 00:B1B9 | FARCALL3 | ✓ | Alternate far-call trampoline: CALL BC85h / DB bank / DW addr. Uses EXX/EX AF to preserve all main registers (the alternate set is overwritten), saves bank read from port 69h, sets 7900h, switches via BAB2h, restores bank on return |
| BC88 | JP | 00:93BF | UNUSED | ✓ | Unused slot: JP 0000h (RAM restart vector) |
| BC8B | FAR | 03:C509 | WAITSEC | ✓✓ | Wait B timer ticks (port 14h bit0); first waits until no key is down. Destroys BC' DE' HL'. Busy loop (no HALT) |
| BC91 | FAR | 02:FB8C | PINSET | ✓✓ | A bit2 -> port 18h bit0, bit1 -> bit1, bit0 -> bit7; other bits kept (bit7 also drives the buzzer). Only AF changed |
| BC97 | FAR | 02:FB63 | PINGET | ✓✓ | Enable input (port 15h bit7), wait, read port 1Fh: A bit2=1Fh bit2, bit1=1Fh bit0, bit0=1Fh bit1; port 15h restored. Only AF changed |
| BC9D | JP | 00:9608 | CMODE | ✓✓ | Enter C: IORESET (01:FF43h), then bank 8 C000h; shows '*** C ***' menu |
| BCA0 | JP | 00:93BF | UNUSED | ✓ | Unused slot: JP 0000h (RAM restart vector) |
| BCA3 | CALL | 00:A218 | BASEN | ✓✓ | Start BASE-N: 04:C743h loads the built-in BASE-N BASIC program (asks BASIC DELETE OK? if a program exists; refusal returns to the main loop), RUN mode, types 'G.100'+RETURN. Replaces the user's BASIC program. A RAM file BASE_N.BAS, if present, is loaded instead of the built-in program (04:FFD1 BASENLOAD, ch. 11.3). |
| BCA6 | JP | 00:93BF | UNUSED | ✓ | Unused slot: JP 0000h (also tail of BCA3 stub) |
| BCA9 | CALL | 00:9602 | SELFTEST | ✓✓ | Factory self-test (bank 7 C000h): DESTRUCTIVE RAM test from ((7930h)+1)*100h to 77FFh, ROM checksum, loops; on error waits for a key (BREAK repeats). On rt850 it shows 'ROM ERROR 000000' |
| BCAC | CALL | 00:9AC0 | ASMMENU | ✓ | Enter assembler menu: bank 5 FFFDh -> FF00h ('*** ASSEMBLER ***' Assembler/Casl/Pic), then back to BASIC (BD48); mode key code F0h |
| BCAF | CALL | 00:A210 | BASENKEY | ✓ | BASE-N key: if 79DAh bit 1 (program/INPUT running) continue the main loop (9668h), else BASEN |
| BCB2 | FAR | 02:F98D | PRTBYTE | ✓✓ | Bank-02 raw printer output: 8 bits MSB first on 18h bit 1 clocked by bit 7, strobe on bit 0; waits while IB2 (1Fh bit 1) high; the 87h timeout path is unreachable (DEC D / JR NC); BREAK returns Cy=0 NZ A=80h (read from code). 27 port-18h writes and ~232000 T-states per byte |
| BCB8 | JP | 00:95F0 | EDKEY4 | ✓✓ | Map bank 1, EDKEY core B626h, return with bank 4 mapped (7900h = 4). For bank-4 callers |
| BCBB | JP | 00:95FA | EDRST4 | ✓ | Map bank 1, run 9D59h (clear 7903h bit 1 + symbols, 79EAh = (7F38h), arm key repeat, EDLDISP), return with bank 4 mapped |
| BCBE | FAR | 04:E82F | STAT | ✓✓ | Enter STAT (04:E82Fh): to BASIC if 7904h bit 5 already set, IORESET, STAT menu (1/2 keys) |
| BCC4 | FAR | 03:C468 | GETCHR | ✓✓ | WAITK + KEY2ASC; applies 2ndF/CAPS/DRG (LOCKKEY) and waits again; kana is ignored; P<->NP (07h) -> PNPTOGGLE then waits again; mode keys BASIC/TEXT/C/STAT/ASMBL/BASE-N/contrast jump to the mode (never return) unless 7903h bit1 set (then ignored); OFF -> PWROFF2 (power off, restart in BASIC); TAB returns 20h. Destroys BC HL and alternate set |
| BCCA | FAR | 03:C44E | GETCHRC | ✓✓ | Like GETCHR but reads the key through the line-editor key input (BE2F -> B490h): lock keys handled, arrows give 1Ch-1Fh. Destroys BC HL |
| BCD0 | FAR | 04:D29C | BRKPT | ✓ | Monitor breakpoints (4 at 7934h/7936h/7A22h/7A24h, saved bytes 79BEh/79BFh/7A20h/7A21h, flags 7933h): F0h = parse the G address at IX (hex + 0Dh, else Cy = 1) and plant F7h (RST 30h) at each set breakpoint; F1h = restore the bytes still F7h; F2h = hit check (REGOUT); F3h = clear one; 'B' = B command |
| BCD6 | JP | 00:8E55 | PWRHALT | ✓ | Low-level power-down: OUT 1Eh=2, IRQ mask 17h=0Fh, UART 70h=2, DI, clear 18h/11h, 12h=40h, I=R=FFh, HALT loop resetting 1Ch (wake = reset) |
| BCD9 | JP | 00:A67F | CONSTCALC | ✓✓ | CONST step of a direct calculation via CALCOP 13:FFA3; prints if 7904h bit6 |
| BCDC | JP | 00:9D8D | KEYREPEAT | ✓✓ | Arm GETKEY auto-repeat: 797Eh = (78F1h), 7965h bit 1; GETKEY returns the held key again after 78F1h passes, then every 78F2h. Releasing or another key disarms it |
| BCDF | JP | 00:927D | RDBSR0 | ✓✓ | Legacy serial read with timeout |
| BCE2 | JP | 00:910C | RDBSR1 | ✓ | Serial: OUT 18h=3 (raise Fo1/Fo2) then read byte waiting indefinitely (falls into RDBSR2) |
| BCE5 | JP | 00:9110 | RDBSR2 | ✓ | Serial: read byte from 11-pin SIO waiting indefinitely for start bit, format from 78EC-78EEh |
| BCE8 | JP | 00:8F0C | OPENSR | ✓✓ | Legacy 11-pin open: OUT 18h 0 then 2 (with delay), port 15h bit 7 set, bit 0 cleared. Tested exf_sio11 |
| BCEB | JP | 00:8F2A | CLOSSR | ✓✓ | Port 15h AND 7Eh, port 18h=0 |
| BCEE | JP | 00:9377 | ADCRLF | ✓✓ | 78EEh bit 2 -> CR; else bit 0 -> LF; else CR LF |
| BCF1 | FAR | 03:D309 | CLRBAS | ✓✓ | Clear row A, print 'BASIC DELETE OK? (Y)', wait for a key. Deletes nothing. BASIC/TEXT mode keys leave to that mode (unless 7903h bit 1) |
| BCF7 | FAR | 03:D2F3 | CLRTXT | ✓✓ | Clear row A, print 'TEXT DELETE OK? (Y)', wait for a key. Deletes nothing. BASIC/TEXT mode keys leave to that mode (unless 7903h bit 1) |
| BCFD | JP | 00:88C1 | GETKEY | ✓✓ | Wait for a key press (HALT between scans). Calls RAM hook 78FDh first. Returns once per press unless auto-repeat is armed (7965h bit1, see BCDC). Keeps BC DE HL IX IY; destroys BC' DE' HL' |
| BD00 | JP | 00:86FA | LDPSTR | ✓✓ | Read B raw LCD bytes (dummy read first) |
| BD03 | FAR | 03:F3ED | REGOUT | ✓✓ | Show PC (return address) SP IX IY AF BC DE HL on rows 0-3 and wait for a key. RST 30h jumps here |
| BD09 | FAR | 03:F4A8 | AOUT | ✓✓ | Clear screen, show 'A=xx' on row 0, let the user type 2 hex digits; RETURN alone keeps A. Keeps BC DE HL IX IY |
| BD0F | FAR | 03:F4B7 | HLOUT | ✓✓ | Same as AOUT with 'HL=xxxx' (4 digits). Keeps BC DE IX IY |
| BD15 | JP | 00:8FF1 | LRDSR | ✓ | Serial: read line into (HL) until EOL/EOF/error, using RDBSR2 |
| BD18 | JP | 00:8F36 | SRBINIT | ✓✓ | 7B00h=0, 78ECh=0, (78E7h)=7B00h |
| BD1B | FAR | 01:E90B | CLOAD | ✓✓ | Cassette: read header (EC16h), check free memory, load the image into (79E1h)+1.. Used by the TEXT CMT menu (RAM-FILE-BACKUP restore) |
| BD21 | FAR | 01:E971 | CLOADV | ✓✓ | Cassette verify: size must equal (79E3h)-(79E1h) (else error), compare data |
| BD27 | FAR | 01:EAED | CSAVE | ✓✓ | Cassette: write header block 7C80h then the area (79E1h)+1..(79E3h) and a trailer (FFh,00h,(7A6Eh),00h, 8 bytes of 7F20h) as Xout tones; empty area: nothing. About 211,000,000 T-states for a 23-byte program on rt850 |
| BD2D | FAR | 01:9502 | PWROFF2 | ✓✓ | OFF key: fill 7F20h-7F27h with A5h, 7F20h=5Ah (resume marker), IORESET, PINRESET, POWEROFF. rt850 ends in HALT at 8E76h |
| BD33 | JP | 00:94F2 | MODEUNLK | ✓✓ | Clear 7903h bit1 (mode-key lock set by ERRLINE/errors) and redraw symbols |
| BD36 | JP | 00:8E78 | KEYTST0 | ✓✓ | Is the OFF key (strobe 0, bit 0 = key code 01h) down? OUT 11h,1, read port 10h bit 0 twice with a short delay, OUT 11h,0. Used by power-on |
| BD39 | JP | 00:9403 | CURBLINK | ✓✓ | Toggle 7965h bit4 and draw cursor (char 87h, or triangle 8806h if 779Ah bit0) or the saved char; if 7964h bit7 and (7FFDh)=0 blinks the ALL RESET screen instead |
| BD3C | FAR | 04:C1A8 | MEMINS | ✓✓ | Open a gap; pointers >= HL (7FFEh 7973h 7975h 79E1h 79E3h, 77B9h unless 77ABh bit 0) += BC. Keeps BC DE HL IX IY. Closes files #2/#3 first. Gap not cleared. Tested exf_memins, exf_user |
| BD42 | FAR | 02:E0F0 | HEXVAL | ✓✓ | Parse up to 10 hex digits at IX+1 (IX = text-1) as signed 40-bit -> packed X (FFFFFFFFFF = -1) |
| BD48 | JP | 00:9AA0 | BASMODE | ✓✓ | Enter BASIC (bank 1 FFCDh): screen cleared, 'RUN MODE' (or PRO per 7902h) and '>' prompt; resets SP. Safe way to leave machine code without RET |
| BD4B | FAR | 01:E6BC | LPRSTR | ✓✓ | PRTLINE with codes 10h-1Fh translated through table 01:E6E2h. Was 'HL/B count' (wrong: 01:E6F2h reloads HL = 7F10h, B = 24) |
| BD51 | FAR | 01:F9DA | IORESET | ✓✓ | Close everything: FCLOSE #2/#3, close the COM device by 78E5h (PIO: OUT 62h,0; UART: SIOCLOSE; legacy output: send EOF), OUT 18h,0, OUT 60h,0, 78E5h AND C0h, CLOSSR, USART reset pulse |
| BD57 | JP | 00:8D4E | KEY2AS2 | ✓✓ | Like KEY2ASC but letter keys (codes <18h and 29h-3Fh) ignore CAPS/kana: always upper case; only the SHIFT bit selects the symbol column (2ndF lock ignored for them). Destroys BC |
| BD5A | FAR | 02:ED84 | NUM2INT | ✓✓ | Packed X -> 0..255 (mode 0Ch); same as FTOBYTE BEFB without the DE=7F18 epilogue |
| BD60 | FAR | 04:C008 | ISFNCHR | ✓✓ | File-name character test: valid 0-9 A-Z a-z # $ % & ' ( ) - @ ^ _ { } and A1h-DFh; ` \| ~ space and other punctuation invalid (all 256 codes tested) |
| BD66 | JP | 00:AE17 | USINGCLR | ✓✓ | Clear the PRINT USING format (flags, # count, decimals+1, 79FBh) |
| BD69 | FAR | 03:CD09 | RFINITQ | ✓✓ | Ask ' ARE YOU SURE? (Y)' on row A; Y: FILEALLDEL; else A = 0 |
| BD6F | FAR | 01:D860 | LISTLINE | ✓✓ | Detokenise one line; ':' omitted in TEXT mode |
| BD75 | FAR | 01:E5E5 | LPRLINE | ✓✓ | Print 7C00h in 24-character chunks via PRTLINE, continuation chunks indented 2 spaces; BREAK between chunks stops |
| BD7B | FAR | 01:E5C8 | NEXTLINE | ✓✓ | Destroys DE |
| BD81 | FAR | 01:E8B2 | LPRWAIT | ✓✓ | Wait while printer busy (1Fh bit 1 high) |
| BD87 | FAR | 01:E86B | PINRESET | ✓✓ | Port 15h &= 40h, port 18h &= 7Ch (outputs low) |
| BD8D | FAR | 01:EC5B | TXTCSAVE | ✓ | Cassette save of TEXT-area lines as ASCII (line number + text + 0Ah), header type 04h, 7C98h = 1. Called only by the TEXT CMT menu (03:CA8E). Was BSAVE (machine code: wrong) |
| BD93 | FAR | 01:ED08 | TXTCLOAD | ✓ | Cassette load of ASCII lines (type 04h) into the TEXT area (7A6Ch = 0). Was BLOAD |
| BD99 | FAR | 01:ED04 | TXTCLOADV | ✓ | Verify variant of TXTCLOAD (7A6Ch = 1). Was BLOADV |
| BD9F | FAR | 01:DDB8 | TXT2BAS | ✓✓ | TEXT area -> BASIC program: empties the program, then per TEXT line: TAB->space, copy to 7C00h, TOKENIZE to 7D00h (GOTO 10 -> 1F 00 0A), append. Memory short: asks 'TEXT DELETE OK? (Y)' on row 5; Y deletes converted TEXT lines and finally the whole TEXT area |
| BDA5 | FAR | 01:DE54 | BAS2TXT | ✓✓ | BASIC program -> TEXT area (old TEXT replaced, program kept): detokenise each line (1F refs -> ASCII) as [hi][lo][len][ASCII 0Dh]; inside OPENGAP/CLOSEGAP (closes files). Memory short: 'BASIC DELETE OK? (Y)' on row 5; Y deletes converted lines and finally the program |
| BDAB | FAR | 02:E987 | CLS | ✓✓ | Clear 24x6 text screen (90h spaces from 0,0), home print cursor 7920/7921=0, 7923=FFh, sets 797D bit0 (next PRINT starts at 0,0). The BASIC CLS statement handler: from machine code use RPTCHR (A=20h, B=90h, DE=0) |
| BDB1 | FAR | 04:C14F | DIRPREV | ✓✓ | File menu: select the previous file (790Eh, row 790Fh) |
| BDB7 | FAR | 04:C179 | DIRNEXT | ✓✓ | File menu: select the next file (790Eh, row 790Fh max 5) |
| BDBD | FAR | 04:C4CB | FILEKILL | ✓✓ | Delete file by name from the TXT/BAS list, or the DAT list when 77ABh bit 0 is set (bank 03 file menu sets it). Asks only in TEXT mode. Keeps BC DE HL; IORESET. Tested exf_fkill. Also the KILL statement handler (token 3Ch). |
| BDC3 | FAR | 04:C53C | FILEALLDEL | ✓✓ | Delete all files of one list (raw test: DAT list emptied, BAS file kept) |
| BDC9 | FAR | 04:C233 | MEMDEL | ✓✓ | Delete bytes; pointers >= HL -= BC; keeps BC DE HL IX IY; closes files |
| BDCF | FAR | 04:C28B | FILESAVE | ✓✓ | Save BASIC program as FBh file at (77B9h) (end of TXT/BAS list): header + FF 00 03 01 + lines (no FFh); replaces an existing file without asking outside TEXT mode; does nothing for an empty program. Tested exf_fsave. Also the SAVE statement handler (token 23h). |
| BDD5 | FAR | 04:C07B | DIRFIRST | ✓✓ | File menu first page. Outside TEXT mode with (7911h) bit 0 set it starts at the LAST file (FILES 'B' option): clear 7911h first |
| BDDB | FAR | 04:C562 | FILELOADS | ✓✓ | Load the selected BAS file into the BASIC area (TXT into the TEXT area when 7902h bit 3). BUG: (790Eh)=0 returns to the address in HL (unbalanced stack); bad index loads from stale (7911h) with Cy=0 |
| BDE1 | FAR | 01:E6AA | PRTLINE | ✓✓ | CE-126P style printer line output (bank 01) |
| BDE7 | JP | 00:A909 | XSWAPM | ✓✓ | Exchange X with the 8-byte save slot 79C8h-79CFh |
| BDEA | JP | 00:A91C | PRTVALNU | ✓✓ | PRTVAL with USING suspended: SAVEPTRS, 7F33h=2, 79E7h=0, 79DFh bit1 during the call, PRTVAL, RESTPTR. Executes nothing. Proposed name PRTVALNU |
| BDED | JP | 00:AF4C | EDLREDRAW | ✓ | Redisplay the edit line: detokenise 7D00h -> 7C00h (needs bank 1), PUTSTR it at (792Bh/792Ch), blank what remains of the previous, longer line (old end 7922h) |
| BDF0 | JP | 00:94D9 | SETED1 | ✓ | 7965h = (7965h AND E0h) OR 01h: disarms key repeat and cursor blink (bits 1-4) and sets bit 0, GETKEY's 'key already reported' flag |
| BDF3 | JP | 00:A943 | USINGREST | ✓✓ | Restore the USING format saved by SAVEPTRS. Proposed name USINGREST |
| BDF6 | JP | 00:AE3A | EDLDISP | ✓ | Start editing the tokenised line 7D00h on the next screen row (scrolls at row 6): detokenise into 7C00h, set cursor/end/limit 7924h-7927h, row table, print it with the cursor |
| BDF9 | FAR | 03:CC4A | FILESMENU | ✓✓ | BASIC FILES browser (03:CC4Ah): DIRFIRST page, up/down DIRPREV/DIRNEXT with a marker at column 5, BREAK/CLS return A = 0; LOAD key (SHIFT+M, token 18h) runs FILELOADS on the selection and returns; RETURN ignored; no files: returns at once. Was UNKNOWN |
| BDFF | FAR | 01:E644 | PRTLIST | ✓✓ | Detokenise 7D00h -> 7C00h, print without indent (LLIST of one line) |
| BE05 | JP | 00:AFFC | PRTFLUSH | ✓✓ | Print and clear the LPRINT buffer (padded to 24, PRTLINE); buffer cleared and Cy = 0 even if printing failed; 797Dh AND F8h; length 0: nothing |
| BE08 | JP | 00:A7CE | ERRDISP | ✓✓ | Build 'ERROR nn' in 7F10 (24 chars) and show it via ERRLINE; stores IX in 7F38h |
| BE0B | FAR | 0E:CEA7 | HEXSEND | ✓✓ | Builds each Intel HEX record at 7B00h (e.g. :06010000010203040506E4 CR LF) and sends it with WSTSR (legacy 11-pin); raw test only (waits for IB2) |
| BE11 | FAR | 0E:CF7A | HEXRECV | ✓ | Receive Intel HEX over serial and store into memory; tracks lowest/highest address 7C98/7C9A |
| BE17 | FAR | 02:AAB8 | ROUNDX | ✓✓ | Round X to the USING decimals (-2.675 -> -2.68 with 2 decimals). With 79FA=0 (no USING) the result is wrong (-2.96 -> -0), so only call it with USING set |
| BE1D | FAR | 0F:C5FC | TEXTLOOP | ✓✓ | TEXT editor ('TEXT EDITOR' title, '<' line input) main key loop (0F:C5FCh); handles ASMBL/BASE-N/contrast keys |
| BE23 | JP | 00:95D6 | KEYB86B3 | ✓✓ | Map bank 1, EDKEY core B626h, return with bank 3 mapped (no callers in the ROM) |
| BE26 | JP | 00:ADC6 | CLRRUNFL | ✓✓ | Reset the run state (RENUM, DELLINES, file load, MODERESET) |
| BE29 | JP | 00:B01C | PRTCLRBUF | ✓ | Clear LPRINT line buffer 7938 (24 spaces), 796B=0, clear 797D bits0-2 |
| BE2C | JP | 00:9A83 | MODEKEY | ✓✓ | Mode-key dispatcher: returns at once if 79DAh bit 1; 01h toggles RUN/PRO (7902h bits 5/6), clears the screen and RETURNS; 02h TEXT menu, 03h IORESET + C, F0h ASMBL menu, F2h CONTRAST, anything else (04h, F1h) STAT. Was KEYDISP |
| BE2F | JP | 00:95E0 | KEYB92B3 | ✓ | Map bank 1, EDGETKEY core B490h, return with bank 3 mapped. Used by GETCHRC |
| BE32 | FAR | 01:94FB | APOFF | ✓✓ | Auto power-off: 7F20h-7F27h = A5h, IORESET, PINRESET, POWEROFF (via WAITK on 7Eh) |
| BE38 | JP | 00:A967 | INPROMPT | ✓✓ | Start a line input: clear 7C00h-7CFFh to 0Dh, reset editor vars 7913h-7929h, print '>' at column 0 of the next row (erased when typing starts). Use with EDGETKEY/EDKEY. Destroys BC DE HL |
| BE3B | FAR | 02:EF25 | PRTVALP | ✓✓ | PRTVAL for PRINT: clears 79DFh bits0-1 (sticky exponent flags), sets/clears 7964h bit6, then PRTVAL (02:EF33). Runs no program. Proposed name PRTVALP |
| BE41 | JP | 00:94E4 | CLRTOKBUF | ✓✓ | Fill the tokenised-line buffer 7D00h-7DFFh with 0Dh (7E00h untouched) |
| BE44 | JP | 00:949A | SYM0OFF | ✓✓ | Clear 7901h bit0 (BUSY symbol off) and redraw symbol row 5 |
| BE47 | JP | 00:A8C5 | SAVEANS | ✓✓ | Store the result: 79A0h (recalled by the ANS key) and 79C8h |
| BE4A | JP | 00:A8A1 | NEXTROW | ✓✓ | D=(7923h)+1; if 6, SCROLL and D=5. Does not store 7923h |
| BE4D | FAR | 02:E078 | NUMLIT | ✓✓ | Number-literal parser = STR2NUM entered after its 'res 1,(7F33h)' (far call 13:FFA9 dispatcher). Not an operator-stack pop (that is the code after it, 02:E082). Proposed name NUMLIT |
| BE53 | JP | 00:89BE | INKEY | ✓✓ | No-wait keyboard scan, debounced (KEYSCAN twice, must match). Keeps C, DE, HL, IX, IY; B = key code if a key is down; destroys BC' DE' HL'. 78F0h bit4/5: serial key echo/input (78F7h hook) |
| BE56 | JP | 00:8D70 | KEY2ASC | ✓✓ | Key code to character via 6-byte entries at 8AC5h (columns plain / SHIFT-or-2ndF / CAPS); calls RAM hook 78FAh with A=code (hook may change A); 78F0h bit3 = return code unchanged. Destroys BC; keeps DE HL |
| BE59 | JP | 00:B490 | EDGETKEYD | ✓ | EDGETKEY core B490h by direct JP (BB92h is the far-call version): kana/romaji handling when 7901h bit 2; keyword keys need bank 1 mapped (it calls FFF7h). No callers in the ROM. Was KANAKEY |
| BE5C | JP | 00:9AD0 | LOCKKEY | ✓✓ | Toggle lock flags in 7901h (bit4 2ndF, bit2 kana, bit3 small kana, bit1 CAPS) or cycle angle DEG->RAD->GRAD in 7903h. Does not redraw symbols (call SYMREDRAW BFE8h). Destroys A B HL |
| BE5F | JP | 00:843A | PUTCHRS | ✓✓ | As PUTCHR but codes 10h-1Fh draw their symbol glyphs (10h = solid 5x7 block) |
| BE62 | JP | 00:8440 | PUTCHR | ✓✓ | Print one character (bank 4 font, 6-column cell incl. gap); codes <20h and >=F9h shown blank; page = (790D+row)&7; 7932h bit7 (port 13h copy) remaps 5Ch/A0-DF/F1+ |
| BE65 | JP | 15:C1CE | INSLN | ✓✓ | Insert 24 blank cells at (D,E): rows D..4 move down (row 5 lost); E=0 is a plain insert-line; uses 7F40-7F87 scratch (far 15:C1CE) |
| BE68 | JP | 00:A9D1 | SHOWANS | ✓✓ | Display a result like the RUN-mode calculator (integers end with '.'); LPRINT too if 7904h bit6; rounds to USING if 7964h bit0; strings use 79CDh/79CFh and IX (read from code) |
| BE6B | JP | 00:B889 | PUTWRAP | ✓✓ | Editor helper: print buffer range with wrap, optional 2-space indent of continuation rows; no scroll, stops at row 5 |
| BE6E | FAR | 02:EABE | FINDLINE | ✓✓ | Find GOTO target by number or label (*label/"label" at line start). Number search from start if 7F36h bit1 (direct mode), else from the line after (7F38h). Not found: Cy, 40h |
| BE74 | FAR | 01:A1E6 | PNPTOGGLE | ✓✓ | P<->NP key: PRTOPEN; if 7904h bit 6 set clear it, else set it only when 79BDh bit 2 (printer answered); redraw symbols |
| BE7A | FAR | 02:C005 | FADDP | ✓✓ | Packed X=X+Y (bank 13 FFA0); signs in nibbles |
| BE80 | FAR | 0E:C6E7 | NEXTSTMT | ✓✓ | Store pointer to the byte before the next statement (FOR/GOSUB return point) |
| BE86 | FAR | 01:C47C | USINGEND | ✓✓ | End a direct-mode USING (7964h bit0). Proposed name USINGEND |
| BE8C | FAR | 0E:D241 | PWCHECK | ✓✓ | Password guard used by POKE etc. (error 93h). Proposed name PWCHECK |
| BE92 | JP | 00:8E1E | KEYTBL | ✓✓ | Fixed table 8CE7h (upper case, no SHIFT/locks); codes >=53h -> 0. Only AF changed |
| BE95 | FAR | 02:EEC2 | CLRVARS | ✓✓ | BASIC CLEAR: zero 7800-78CF, 79FC=7700 (empties dynamic variable table) |
| BE9B | FAR | 02:E1C6 | VARADDR | ✓✓ | VARADDRP (BEA1) without parsing: find/create variable whose name is already in 7F0Ah/7F0Bh. IX kept (swapped via 7F38h). Errors 10h (bit6), 60h (memory) |
| BEA1 | FAR | 02:E1C2 | VARADDRP | ✓✓ | Parse a variable name (BF19) and locate it: fixed A-Z (78C8-8*(c-'A')), or dynamic table entry (found or created, 8 or 16 zero bytes). Does not load X |
| BEA7 | FAR | 0F:C3C3 | USINGSET | ✓✓ | USING format-string parser (not an evaluator init). Bad format -> Cy, 71h. Proposed name USINGSET |
| BEAD | FAR | 01:E671 | PRTINIT | ✓✓ | Printer handshake (device-select bytes, IB2 acknowledges), 79BDh bit 2 on success; PRTOPEN without the 11-pin checks |
| BEB3 | FAR | 01:E658 | PRTOPEN | ✓✓ | Check 11-pin free (78E5h, port 60h) then PRTINIT handshake |
| BEB9 | FAR | 02:C54E | FSQR | ✓✓ | X=X*X unpacked: magnitudes in X=7F10/Y=7F18 (sign nibble 0), signs in 7F31 bit0 X / bit1 Y; result X + sign 7F31 bit0 |
| BEBF | FAR | 02:C658 | FSQRT | ✓✓ | X=sqrt(X) unpacked: magnitudes in X=7F10/Y=7F18 (sign nibble 0), signs in 7F31 bit0 X / bit1 Y; result X + sign 7F31 bit0; negative -> Cy=1 A=7F34=22h |
| BEC5 | FAR | 02:CABE | FINT | ✓✓ | INT (floor) of packed X: -2.5->-3, 2.7->2, -0.25->-1 |
| BECB | FAR | 02:C5CB | FDIV | ✓✓ | X=Y/X unpacked: magnitudes in X=7F10/Y=7F18 (sign nibble 0), signs in 7F31 bit0 X / bit1 Y; result X + sign 7F31 bit0; X=0 -> Cy=1 A=7F34=21h |
| BED1 | FAR | 02:C551 | FMUL | ✓✓ | X=X*Y unpacked: magnitudes in X=7F10/Y=7F18 (sign nibble 0), signs in 7F31 bit0 X / bit1 Y; result X + sign 7F31 bit0; overflow -> Cy=1 A=7F34=20h; underflow -> 0 |
| BED7 | FAR | 02:C4D7 | FSUB | ✓✓ | X=Y-X unpacked: magnitudes in X=7F10/Y=7F18 (sign nibble 0), signs in 7F31 bit0 X / bit1 Y; result X + sign 7F31 bit0 |
| BEDD | FAR | 02:C4DA | FADD | ✓✓ | X=X+Y unpacked: magnitudes in X=7F10/Y=7F18 (sign nibble 0), signs in 7F31 bit0 X / bit1 Y; result X + sign 7F31 bit0 |
| BEE3 | FAR | 01:D8FB | TOKENIZE | ✓✓ | BASIC line cruncher (01:D8FB). 'SQR 2*3+A' -> FE 94 32 2A 33 2B 41 0D. Keywords -> FEh xx, spaces after keywords dropped. A GOTO/GOSUB line number becomes 1F hi lo when ':' or 0Dh follows it. Tested exf_addline |
| BEE9 | FAR | 01:CFE1 | TOKTXT | ✓✓ | Tested exf_toktxt |
| BEEF | FAR | 02:E3E0 | ARRADDR | ✓✓ | Locate an array element |
| BEF5 | FAR | 02:DB58 | FSTKLVL | ✓✓ | Read the evaluator stack index |
| BEFB | FAR | 02:E3B4 | FTOBYTE | ✓✓ | Packed X -> 0..255 at 7F18 (HL); 256 -> Cy=1 7F34=33h |
| BF01 | FAR | 02:DEA1 | EVALVAR | ✓✓ | Evaluator operand handler for a variable; arrays push the name on the operator stack (read from code) |
| BF07 | FAR | 02:DC37 | BCDSHR | ✓✓ | 10 12 34 56 -> 01 01 23 45 |
| BF0D | FAR | 02:DDC3 | CHKSTR | ✓✓ | Type test of X |
| BF13 | FAR | 02:E37A | VARFIND | ✓✓ | Search the dynamic variable table from (79FC) up to 76FFh |
| BF19 | FAR | 02:E2DC | VARNAME | ✓✓ | Parse a BASIC variable name |
| BF1F | FAR | 02:FA04 | LPTCRLF | ✓✓ | Send 0Dh, 0Ah with PRTBYTE (bit-bang port 18h) |
| BF25 | FAR | 02:F973 | LPTSTR | ✓✓ | Send B bytes with PRTBYTE |
| BF2B | FAR | 02:E9F1 | SKIPSTMT | ✓✓ | Skip to the end of the current statement: ':' inside quotes ignored, FEh xx and 1Fh hi lo skipped whole |
| BF31 | FAR | 02:ED9A | FTOINTM | ✓✓ | Convert X to a 16-bit integer with a caller-set range mode |
| BF37 | FAR | 02:ED90 | FTOUINT | ✓✓ | Packed X -> unsigned 16-bit at 7F18 (also HL/DE); out of range -> Cy=1 7F34=33h |
| BF3D | FAR | 02:E3CA | ZEROALLOC | ✓✓ | Zero-fill a new variable body (DIM/VARADDR internals). Not for custom code |
| BF43 | FAR | 02:E3A1 | VARHDR | ✓✓ | Start a new variable entry (DIM/VARADDR internals); no memory check, no length bytes. Not for custom code: use VARADDR |
| BF49 | FAR | 02:E3BE | MEMCHK | ✓✓ | Bank 02:E3BE |
| BF4F | FAR | 02:E443 | MUL16 | ✓✓ | 16-bit unsigned multiply. 300*200 = 60000 |
| BF55 | FAR | 02:ED88 | FTOBYTENZ | ✓✓ | Packed X -> 1..255; 0 -> Cy=1 7F34=33h |
| BF5B | FAR | 02:EAD2 | LINEFIND | ✓✓ | Tested exf_list |
| BF61 | FAR | 02:EAD6 | LINEFNDHL | ✓✓ | Search starting at HL |
| BF67 | FAR | 02:EBA5 | GOTOLINE | ✓✓ | GOTO/GOSUB target lookup: (7F38h)=IX, FINDLINE, restore IX, pointer to byte before first statement |
| BF6D | FAR | 02:E6E7 | PARSELNUM | ✓✓ | Numeric half of PARSELREF (no labels); other chars -> Cy, 10h |
| BF73 | FAR | 02:E6DC | PARSELREF | ✓✓ | Parse a line reference (GOTO/GOSUB/RESTORE/RENUM/LIST argument) |
| BF79 | FAR | 02:EC11 | SKIPLINE | ✓✓ | Skip to the end of the tokenised line (only 0Dh ends it), FEh xx and 1Fh hi lo skipped whole. Same code as SKIPEOL BBD7 |
| BF7F | FAR | 02:ED7D | FTOLINE | ✓✓ | X -> line number (FTOINTM mode 01h), no string check |
| BF85 | FAR | 02:EF33 | PRTVAL | ✓✓ | Without USING: all 10 digits + point + trailing zeros, e.g. 12345 -> '12345.000000000'. With USING: decimals per 79FA, truncated (not rounded: call MDF 13:FF85 first); integer places per 79F9 include the sign; value too wide -> blank field. Comma flag (79F8 bit5) not applied here |
| BF8B | FAR | 0F:C3B7 | USINGSAVE | ✓✓ | Save the USING format and switch USING off (used by STR$). Proposed name USINGSAVE |
| BF91 | FAR | 02:E073 | STR2NUM | ✓✓ | Parse decimal literal at IX+1 (IX = text-1) -> packed X; IX left after number; no leading sign (unary minus is an operator) |
| BF97 | FAR | 03:C8BA | OPENGAP | ✓✓ | MEMINS all free memory at (79E1h). Tested exf_gap |
| BF9D | FAR | 03:C8A7 | CLOSEGAP | ✓✓ | MEMDEL (7975h)+1..(79E1h)-1 |
| BFA3 | JP | 00:8FE1 | RDSKIP | ✓✓ | Read and drop the next legacy-serial buffer byte (refills from the line if empty and 78ECh bit 7 clear) |
| BFA6 | JP | 00:8E9E | BATTCHK2 | ✓✓ | Same code as BATTCHK BC6Dh (00:8E9Eh): battery test unless 7903h bit 0 set. Was PRNHAND (wrong) |
| BFA9 | JP | 00:8FC9 | RDPEEK | ✓✓ | Peek the next legacy-serial buffer byte. ROM bug: at the end (Cy = 1) the pointer still moves back by one |
| BFAC | JP | 00:8FA3 | RDASR | ✓✓ | Read from legacy serial receive buffer, refilling it |
| BFAF | JP | 00:90F2 | WRASR | ✓✓ | Legacy serial send; waits for IB2 (1Fh bit 1) or BREAK first, TXD on port 18h bit 7 |
| BFB2 | JP | 00:8FE7 | WSTSR | ✓✓ | Send string via WRASR |
| BFB5 | JP | 00:8E91 | BRKCHK | ✓✓ | Reads port 1Fh bit7 twice with debounce delay. Only AF changed |
| BFB8 | JP | 00:961A | RUNLOOP | ✓✓ | RUN-mode command loop entry: MODERESET, (7F3Ah)=first line, 'RUN MODE' + '>' prompt, key loop. Does not run the program and does not reset SP (BASMODE BD48 sets SP=7FFEh then jumps here). Proposed name RUNLOOP |
| BFBB | FAR | 02:DA7C | EVAL | ✓✓ | BASIC expression evaluator; reads fixed and dynamic variables |
| BFC1 | JP | 00:882F | HWINIT | ✓✓ | System defaults (second half of SIOINIT): hooks 78F7h/78FAh/78FDh = C9h, 78F1h = 50h, 78F2h = 08h, 78F3h = 0Ah, 78F4h = 069Eh, 78E3h = 000Ah, 0038h = JP BC37h, 7965h = 78F0h = 7798h = 0, OUT 17h,07h, OUT 70h,02h |
| BFC4 | JP | 00:880C | SIOINIT | ✓✓ | System defaults, not only serial: 78ED-78EF=04 82 1A, 779Eh=02D0h, 77E5h=02, RAM hooks 78F7/78FA/78FD=RET, 0038h=JP BC37h, 78F0h/7965h/7798h=0, port 17h=07h, port 70h=02h. Tested exf_sioinit |
| BFC7 | JP | 00:882F | HWINIT2 | ✓✓ | Same code as HWINIT (00:882Fh) |
| BFCA | JP | 00:9491 | SYM0ON | ✓✓ | Set 7901h bit0 = BUSY symbol and redraw symbol row 5 only (15:C07A) |
| BFCD | JP | 00:8873 | WAITK | ✓✓ | GETKEY loop that filters pseudo codes: 7Eh -> power off (BE32, unless 78F0h bit1), 7Dh/7Fh -> returns 01h (OFF), 52h-7Bh ignored, SHIFT+0/SHIFT+1 (A4h/ACh) -> HDCOPY. Keeps BC DE HL |
| BFD0 | JP | 00:8728 | GPF | ✓✓ | Write raw LCD column bytes (bit0 top) at a text position; no wrap, can run into symbol column 144 |
| BFD3 | JP | 00:87AA | LCDON | ✓✓ | OUT 40h, 40h+8*(790Dh) (start line) then AFh (display on). Does not undo LCDOFF's A5h/24h/port 1Ch; LCDINIT falls into it |
| BFD6 | JP | 00:8753 | LCDINIT | ✓✓ | Init controller (A8 CF 80+c 25 ED AE), OUT 1Ch=1, clear screen, 790Dh=0, blank symbols, then LCDON |
| BFD9 | JP | 00:95E8 | EDLNENTR | ✓ | Map bank 1, run 9D59h: clear 7903h bit 1 (mode keys unlocked) and redraw symbols, 79EAh = (7F38h), arm key repeat, EDLDISP (BDF6h); return with bank 3 mapped |
| BFDC | JP | 00:AB96 | EDCLRLN | ✓✓ | Clear the editable part of the input line: 7C00h+(7927h)..(7925h) = 0Dh, cursor and end = (7927h), row table rebuilt, old text blanked, cursor redrawn; with 7927h = 0 prints the INPUT '?' prompt at the line start |
| BFDF | JP | 00:B626 | EDKEY | ✓✓ | Line editor: apply the key in 7906h to the input buffer 7C00h at cursor 7924h and echo it (insert/overwrite, BS, DEL, INS, left/right). Up/down recall program lines |
| BFE2 | JP | 00:A950 | CLSPROMPT | ✓✓ | Clear screen, fill 7C00-7CFF with 0Dh, reset editor vars, 7923h=0, 7920/7921=0, print '>' at row 0 |
| BFE5 | JP | 00:AF9E | CURSOROFF | ✓✓ | Remove cursor: only if (79DAh xor 20h) and 23h = 0; prints space if 7965h bit2=0, else saved char 79E8h if 7965h bit4 |
| BFE8 | JP | 00:8550 | SYMREDRAW | ✓✓ | LD HL,7901h then SYMDISP |
| BFEB | JP | 00:84EB | SCROLL | ✓✓ | Hardware scroll up one text row: blank symbols, 790Dh+1, start line 40h+8*790Dh, redraw symbols, clear new row 5 |
| BFEE | JP | 00:8738 | RPTCHR | ✓✓ | Repeat char B times with wrap; never scrolls, stops after row 5 (C is the char, not a scroll count) |
| BFF1 | JP | 00:84BF | PUTSTR | ✓✓ | Print B chars via PUTCHR; wraps at col 24, scrolls (SCROLL) past row 5 and continues at row 5 |
| BFF4 | JP | 00:93BF | RESTART | ✓✓ | Restart entry (0000h jumps here): if 7F20h-7F27h hold the power-off marker (5Ah or A5h then A5h...) warm start into the current mode (RUN), else asks 'MEMORY CLEAR O.K.? (Y/N)'. Not a safe exit from machine code |
| BFF7 | JP | 00:AD88 | MODERESET | ✓✓ | Reset the BASIC state; returns |
| BFFA | JP | 00:89E8 | KEYSCAN | ✓✓ | Raw single scan of the matrix (OUT 11h/12h, IN 10h; SHIFT = port 13h bit0 adds 80h; ON = port 1Fh bit7 -> 51h). No debounce. Main BC/DE/HL kept, alternate set destroyed |
