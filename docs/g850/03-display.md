# 3. Text display and graphics

This chapter shows how custom code writes text and graphics on the 144×48-dot LCD through the ROM:
- the screen layout, the LCD controller and the hardware scroll (3.1);
- text output: PUTCHR, PUTSTR, RPTCHR, scrolling, line insertion, error lines (3.2–3.3);
- the print position variables that BASIC PRINT and LOCATE use (3.4);
- the cursor and the status symbols (3.5–3.6);
- raw dot patterns: user-defined characters, inverse video, pixel read/write (3.7);
- the BASIC graphics engine in banks 0Dh and 0Eh: points, lines, boxes, circles, PAINT, GPRINT (3.8–3.9);
- the POINT function and the rest of the bank 0Dh/0Eh vector tables: line-editor pieces, POKE, PIOSET/PIOPUT, PASS and the structured BASIC statements (3.10);
- direct access to the LCD ports (3.11).

All addresses are hex. The status of each routine (tested, read from code, …) is explained in [2.6](02-basics.md#26-how-far-each-statement-is-verified). The names used below (GMODE, GLINEX, V_LINE, …) are defined in `inc/g850.inc`; the macros GINIT, GLINE, GBOX, … in `inc/g850mac.inc` wrap the graphics calls (chapter 2.7).

## Summary

| Address | Name | Purpose | Status |
|---|---|---|---|
| BE62 | PUTCHR | one character at row D, column E | tested |
| BE5F | PUTCHRS | as PUTCHR, codes 10h–1Fh show symbols | tested |
| BFF1 | PUTSTR | B characters from HL; wraps and scrolls | tested |
| BFEE | RPTCHR | character A repeated B times; wraps, never scrolls | tested |
| BFEB | SCROLL | scroll the text screen up one row (hardware scroll) | tested |
| BE65 / BC5E | INSLN | open a blank line at row D (from column E) | tested |
| BE4A | NEXTROW | D = row after LASTROW (7923h), scrolling if needed | tested |
| BB8C | CLRBELOW | clear all rows below LASTROW | tested |
| BE6B | PUTWRAP | print a buffer range with wrap and optional indent (editor helper) | tested |
| BFE2 | CLSPROMPT | clear screen, clear input buffer, show the `>` prompt | tested |
| BDAB | CLS | BASIC CLS: clear the screen and home the print position (3.4) | tested |
| BE08 | ERRDISP | show `ERROR nn` for the code in 7F34h | tested |
| BB6E | ERRLINE | show a 24-character message on the next row | tested |
| BD39 | CURBLINK | toggle the blinking cursor at 7920h/7921h | tested |
| BFE5 | CURSOROFF | remove the cursor (restore the character under it) | tested |
| BFE8 | SYMREDRAW | redraw the status symbols from 7901h–7904h | tested |
| BC7C | SYMDISP | draw the status symbols from a 4-byte block at HL | tested |
| BFCA / BE44 | SYM0ON / SYM0OFF | BUSY symbol on / off (7901h bit 0) | tested |
| BD33 | MODEUNLK | clear 7903h bit 1 (mode-key lock) and redraw symbols | tested |
| BFD0 | GPF | write B raw LCD bytes at a text position | tested |
| BD00 | LDPSTR | read B raw LCD bytes from a text position | tested |
| BC40 | LCDRDPIX | read the LCD byte holding pixel (x,y) and its bit mask | tested |
| BC46 | LCDWRBYT | write the LCD byte holding pixel (x,y) | tested |
| BFD6 | LCDINIT | initialise the controller, clear the screen, LCDTOP = 0 | tested (`exs_lcd`, chapter 7.1) |
| BFD3 | LCDON | set the start line from LCDTOP and switch the display on (does not undo LCDOFF: use LCDINIT) | tested, port writes (chapter 7.1) |
| BC4C | LCDOFF | switch the controller to power-down | tested, port writes (chapter 7.1) |
| 0D:FFD0 | (PSET) | plot one point; mode and dash pattern in RAM | tested |
| 0D:FFD3 | (LINE) | line from (HL,DE) to (7967h,7969h) | tested |
| 0D:FFD6 | (BOX) | rectangle outline | tested |
| 0D:FFD9 | (BOXF) | filled rectangle | tested |
| 0D:FFC4 | (CIRCBLK) | circle/arc/ellipse from a 32-byte parameter block | tested |
| 0D:FFC7 | (PAINT) | flood fill with pattern A | tested |
| 0E:FFA3 | (GPRCOL) | GPRINT one 8-dot column at (79DBh,79DDh) | tested |
| 0D:FFCA, 0D:FFCD, 0D:FFE2, 0E:FFBE… | statement handlers | CIRCLE, PAINT, LINE, PSET, LOCATE… with an ASCII argument text | tested |
| 02:FF52 | (POINT) | BASIC POINT(x,y): X = 1 / 0 / −1 (off screen) | tested |
| 0D:FFDC–FFFD | (editor pieces) | line-editor insert, BS, DEL, TAB, INS, cursor moves (used by EDKEY) | tested, except FFE5 (read from code) |
| 0E:FF91, FFBB, FFB8, FF8E | statement handlers | POKE, PIOSET, PIOPUT, PASS with an ASCII argument text | POKE, PIOSET tested; PIOPUT, PASS error paths |
| 0E:FFD3–FFFD | statement handlers | FOR, NEXT, ERASE, IF, ELSE, ENDIF, WHILE … ENDSWITCH (need a running program) | read from code |

Examples (all tested): `exd_putchr`, `exd_putstr`, `exd_rptchr`, `exd_println`, `exd_insln`, `exd_inscell`, `exd_putwrap`, `exd_clsprompt`, `exd_errdisp`, `exd_cursor`, `exd_cursoroff`, `exd_symbols`, `exd_busy`, `exd_udc`, `exd_inverse`, `exd_pixel`, `exd_pset`, `exd_line`, `exd_circle`, `exd_paint`, `exd_gprint`, `exd_stmts`, `exd_lcdport`; with `python3 tools/runex.py exg`: `exg_point`, `exg_edit`, `exg_edupdown`, `exg_poke`. Register effects ("Preserved", "Destroyed") marked tested were checked on rt850 by loading test values into all registers before the call.

Related entries documented in other chapters:
- the macros CLRSCR, PRINTAT, PUTCAT (text) and GINIT, GPSET, GLINE, GBOX, GBOXF, GPAINT, GPOINT, GSTMT (graphics): [macros: text](macros.md#text) and [macros: graphics](macros.md#graphics);
- the line editor's own display helpers (EDCURON, EDCUROFF, EDCURPOS, EDCHKEND, BUF2XY, EDREDRAW, EDLREDRAW, EDLDISP, EDCLRLN): [chapter 7.4](07-system-internals.md#74-line-editor-internals);
- CONTRAST (BBCEh, the contrast screen), LCDOFF and LCDON in detail: [chapter 7.1](07-system-internals.md#71-modes-and-machine-control); HDCOPY (BBA4h, screen hard copy to a printer): [chapter 7.3](07-system-internals.md#73-io-streams-printer-and-cassette);
- WAIT (02:FF49, the BASIC WAIT statement, which sets GWAIT 79E5h): [chapter 10.2](10-other-bank-vectors.md#102-bank-02h-math-functions-strings); the C library's point, gcursor and gprint (10:FFF1–FFF7): [chapter 10.4](10-other-bank-vectors.md#104-banks-10h15h-c-graphics-dms-pic-tools).

## 3.1 Screen layout and the LCD controller

- The screen is 144×48 dots. Text uses 24 columns × 6 rows of 6×8-dot cells: 5 font columns plus one blank column, 7 font rows plus one blank row. Text position **D = row (0–5), E = column (0–23)**; pixel column = 6·E, top pixel row = 8·D.
- The controller (SED1560 type) holds 8 **pages** of 8 dot rows × 166 columns. Each byte is a vertical strip of 8 dots, **bit 0 at the top**. Columns 0–143 are the screen; **column 144 holds the status symbols** (one byte per screen row, see 3.6); columns 145–165 are not visible.
- Only 6 of the 8 pages are shown. **LCDTOP (790Dh)** is the page shown as screen row 0, so screen row R is page `(LCDTOP + R) AND 7`. Every ROM routine that addresses the LCD adds LCDTOP.
- **Hardware scroll.** SCROLL increments LCDTOP (mod 8), sends `40h + 8·LCDTOP` (display start line) to port 40h, redraws the symbols in their new place and clears the new row 5. No screen data is copied, so scrolling is fast. Do not assume LCDTOP = 0: after any scroll it is not.
- Ports: 40h = command (write) / status (read; bit 7 = busy), 41h = data. The command set is in the discovery file, section 3.1. The ROM waits for "not busy" before each access (routine 852Bh).
- The font is in bank 04; the word at 04:FFD4h points to it, 5 bytes per character from code 10h. PUTCHR maps bank 04 itself and restores the previous bank.

## 3.2 Text output

### PUTCHR — BE62

| | |
|---|---|
| How to call | direct `CALL 0BE62h` (JP 8440h) |
| Inputs | A = character, D = row 0–5, E = column 0–23 |
| Outputs | — |
| Preserved | DE (tested; the example relies on it), IX, IY |
| Destroyed | AF, BC, HL (HL ends inside the font) |
| RAM used | reads LCDTOP (790Dh) and 7932h |
| Notes | Codes below 20h and from F9h up are shown as a blank (tested with 1Fh, F9h, FFh; F8h has a glyph). Writes 6 columns (5 font bytes + a 0 byte), so it erases the gap column too. No range check on D/E: E ≥ 24 writes into the symbol column and beyond. Read from code: if 7932h bit 7 is set (7932h is a copy of port 13h read at cold start; probably a model/region flag), code 5Ch is shown with the glyph of EFh and codes A0h–DFh and F1h+ are blank. |
| Example | `examples/asm/exd_putchr.asm` |

### PUTCHRS — BE5F

As PUTCHR, but codes 10h–1Fh show their glyphs (■, ⇒, ↵, ², ³, x̄, ȳ, Σ, σ, arrows…) instead of a blank. Code 10h is a solid 5×7 block. Same registers. Tested in `exd_putchr.asm`.

### PUTSTR — BFF1

| | |
|---|---|
| How to call | direct (JP 84BFh) |
| Inputs | HL = text, B = number of characters (B = 0 means 256), DE = start position |
| Outputs | C = number of scrolls done, DE = position of the last character, HL = address of the last character, B = 0 |
| Destroyed | AF, and BC, DE, HL as outputs; IX, IY kept (tested) |
| Notes | Calls PUTCHR for each byte, so control codes print as blanks. At column 24 it continues on the next row; past row 5 it calls SCROLL and continues at row 5, column 0. It does not touch the print-position variables (3.4). |
| Example | `examples/asm/exd_putstr.asm` (30 characters from row 5: one scroll, C = 1, DE = 0505h, LCDTOP = 1) |

### RPTCHR — BFEE

| | |
|---|---|
| How to call | direct (JP 8738h) |
| Inputs | A = character, B = count, DE = start position |
| Outputs | C = the character; normally B = 0 and DE = position of the last character |
| Destroyed | AF, HL; IX, IY kept (tested) |
| Notes | Wraps to the next row like PUTSTR but **never scrolls**: when it passes the end of row 5 it stops and returns with DE = 0600h and B = the count not printed (tested: B = 30 from row 5 printed 24, returned B = 6). The discovery file's "C = scroll count" is wrong. `A=' ', B=144, DE=0` clears the screen; it does not reset LCDTOP or the print position. |
| Example | `examples/asm/exd_rptchr.asm` (the stop at the end of row 5); used in most examples to clear the screen |

### SCROLL — BFEB

| | |
|---|---|
| How to call | direct (JP 84EBh) |
| Inputs | — |
| Outputs | LCDTOP (790Dh) + 1 (mod 8); screen moved up one row; new row 5 cleared (144 columns) |
| Destroyed | AF, B, HL; C, DE, IX, IY kept (tested) |
| Notes | Clears the symbol column, changes the start line, waits a short delay, then redraws the symbols from 7901h–7904h. Pixel graphics scroll with the text because the whole page moves. |
| Example | `exd_putstr.asm`, `exd_println.asm`, `exd_lcdport.asm` |

### INSLN — BE65 (also BC5E)

| | |
|---|---|
| How to call | direct; both slots `JP 868Bh`, a far call to 15:C1CEh |
| Inputs | D = row, E = column |
| Outputs | DE = last position cleared |
| Destroyed | AF, BC, DE, HL; IX, IY kept (tested) |
| RAM used | 7F40h–7F87h as a 72-byte scratch line (read back from the LCD) |
| Notes | With E = 0: rows D…4 move down one row, the old row 5 is lost, row D is cleared (an "insert line"). With E > 0 it inserts **24 blank cells at (D,E)** in the text flow: row D is cleared from column E, row D+1 gets blanks in columns 0…E−1 and the old tail of row D in columns E…23 (tested with E = 4). This is what the line editor needs when a logical line grows. D = 5 just clears row 5 from column E. It reads the LCD, so it also moves graphics. |
| Example | `examples/asm/exd_insln.asm` (E = 0), `examples/asm/exd_inscell.asm` (E = 4) |

### NEXTROW — BE4A

| | |
|---|---|
| How to call | direct (JP A8A1h) |
| Inputs | LASTROW (7923h) |
| Outputs | D = LASTROW + 1, or D = 5 after scrolling once if that would be 6 |
| Destroyed | AF; also B, HL when it scrolls (tested); C, E, IX, IY kept |
| Notes | Does not store the new row; the caller writes LASTCOL/LASTROW after printing. LASTROW = FFh gives D = 0. This is how BASIC PRINT, ERRDISP and the prompt choose their row. |
| Example | `examples/asm/exd_println.asm` (8 lines, two scrolls) |

### CLRBELOW — BB8C

| | |
|---|---|
| How to call | direct (far call to 01:C9A4h) |
| Inputs | LASTROW (7923h) |
| Outputs | rows LASTROW+1 … 5 filled with spaces (nothing if LASTROW = 5; all rows if LASTROW = FFh) |
| Destroyed | AF, BC, DE, HL; IX, IY kept (tested) |
| Example | `examples/asm/exd_insln.asm` |

### PUTWRAP — BE6B

| | |
|---|---|
| How to call | direct (JP B889h). Line-editor helper. |
| Inputs | HL = first character; L is also the offset in its 256-byte page, so the buffer must not cross a page boundary. (7F13h) = offset of the **last** character to print. DE = start position. 796Eh bit 0 = indent continuation rows by 2 (filled with spaces). |
| Outputs | DE and LASTCOL/LASTROW (7922h/7923h) = last position; HL = address of the last character printed |
| Destroyed | AF, BC; IX, IY kept (tested) |
| Notes | Wraps at column 24, does **not** scroll: on row 5 it prints what fits and stops (tested: 48 characters from (5,5) printed 19, LCDTOP unchanged). |
| Example | `examples/asm/exd_putwrap.asm` (30 characters from column 10, without and with the indent) |

### CLSPROMPT — BFE2

| | |
|---|---|
| How to call | direct (JP A950h) |
| Effect | clears the screen (RPTCHR), fills the input buffer 7C00h–7CFFh with 0Dh, resets the editor variables (7913h…, 7924h–7929h), sets LASTROW = 0 and PRTCOL/PRTROW = (0,0), and prints `>` at row 0 (tested). |
| Destroyed | AF, BC, DE, HL; IX, IY kept (tested) |
| Notes | Use it only when you want to give the screen back to BASIC in its "ready" state; it destroys anything you kept in 7C00h. |
| Example | `examples/asm/exd_clsprompt.asm` |

### ERRDISP — BE08 and ERRLINE — BB6E

| | |
|---|---|
| How to call | direct (JP A7CEh / JP A7E6h) |
| Inputs | ERRDISP: error code (BCD) in 7F34h. ERRLINE: HL = 24 characters. |
| Outputs | The line is printed on the row from NEXTROW (scrolling if needed); LASTROW = that row, LASTCOL = 17h. |
| Side effects | 7903h bit 1 set (mode keys locked, as after a BASIC error), 7901h bit 0 (BUSY) cleared, status symbols redrawn, 79DAh/7965h state bits changed. ERRDISP also stores IX in 7F38h and builds `ERROR nn` in 7F10h–7F27h (the math registers X/Y/Z are overwritten). A leading zero digit is shown as a space (`ERROR  1`). |
| Destroyed | AF, BC, DE, HL; IX, IY kept (tested with ERRDISP) |
| Undo | MODEUNLK (BD33h) clears the mode-key lock and redraws the symbols; it keeps BC, DE, IX, IY and leaves HL = 7901h. |
| Example | `examples/asm/exd_errdisp.asm` |

## 3.3 Characters, cells and user-defined glyphs

There are no character attributes (no inverse, underline or blink per character) and no RAM character generator. The ways to show your own glyphs or effects are:
- **GPF (BFD0h)** — write raw column bytes at a text position (below);
- **LDPSTR + CPL + GPF** — inverse video for any cells (`exd_inverse.asm`);
- **GPRINT column (0E:FFA3h)** — write 8-dot columns at any pixel position (3.9).
The controller's whole-screen inverse (command A7h, normal A6h) also exists; the ROM does not use it and the emulator does not model it (untested).

### GPF — BFD0

| | |
|---|---|
| How to call | direct (JP 8728h) |
| Inputs | HL = pattern bytes, B = count (0 = 256), D = row 0–5, E = **text column** (pixel column = 6·E) |
| Outputs | HL = address of the last byte, E = pixel column after the last byte, B = 0, A = last byte; C, D, IX, IY kept (tested) |
| Notes | Each byte is one 8-dot column, bit 0 at the top. Use 6 bytes per character cell to stay on the text grid. No wrap: bytes beyond column 143 go to the symbol column 144 and the invisible columns 145+. Pixel x positions that are not multiples of 6 need GPRINT (3.9) or the LCD ports. |
| Example | `examples/asm/exd_udc.asm` (a heart glyph at row 0, column 1) |

### LDPSTR — BD00

| | |
|---|---|
| How to call | direct (JP 86FAh) |
| Inputs | HL = destination, B = count, D = row, E = text column (E = 24 reads the symbol column) |
| Outputs | (HL…) = B LCD bytes; HL = address of the last byte stored; E = next pixel column; B = 0; A destroyed; C, D, IX, IY kept (tested) |
| Notes | Does the controller's dummy read first, then B real reads. |
| Example | `examples/asm/exd_udc.asm`, `exd_inverse.asm`, `exd_symbols.asm` |

Inverse video: read 6·n bytes with LDPSTR, complement them, write them back with GPF (`examples/asm/exd_inverse.asm`). Doing it twice restores the text.

## 3.4 Print position variables

These are the variables BASIC uses; custom code can use them too, e.g. to leave the screen in a state BASIC continues correctly.

| Address | Name (g850.inc) | Meaning |
|---|---|---|
| 7920h | PRTCOL | Column (0–23) where the next PRINT starts when 797Dh bit 0 is set; also the cursor column for CURBLINK/CURSOROFF. LOCATE stores its first argument here. |
| 7921h | PRTROW | Row (0–5) for the same purpose. LOCATE's second argument. |
| 7922h | LASTCOL | Column of the last character written by PRINT (ERRLINE writes 17h). |
| 7923h | LASTROW | Row of the last line written. NEXTROW uses it; CLS sets it to FFh ("no line yet"). |
| 797Dh | PRTFLAGS | bit 0 = next PRINT continues at PRTCOL/PRTROW (set by LOCATE and by PRINT ending with `;`); bit 2 = trailing `;` seen. CLS sets bit 0, with PRTCOL = PRTROW = 0. |
| 790Dh | LCDTOP | page shown as screen row 0 (3.1) |
| 79E8h | CURCHAR | character under the cursor, drawn by CURBLINK and CURSOROFF (3.5) |
| 7901h–7904h | STATFLAGS | the status flags drawn as symbols (3.6); 7901h is also LOCKFLAGS, 7903h SYSFLAGS |
| 779Ch | CONTRASTV | LCD contrast 0–0Ah, used by LCDINIT (3.11) |

g850.inc also defines the screen sizes: SCRCOLS = 24, SCRROWS = 6, SCRCELLS = 144 (the RPTCHR count that fills the screen), SCRW = 144 and SCRH = 48 pixels.

Read from code (01:CC33h, the PRINT handler, and 02:E930h, LOCATE): PRINT formats its output into 7D00h. If PRTFLAGS bit 0 is set it prints at (PRTCOL,PRTROW), scrolling first if PRTROW ≥ 6; otherwise it prints at column 0 of the NEXTROW row. Then it stores LASTCOL/LASTROW. With a trailing `;` it keeps bit 0 set and moves PRTCOL/PRTROW one cell past the text; without it, bit 0 is cleared. CLS (02:E987h, IOCS BDABh) is RPTCHR of 144 spaces, PRTCOL = PRTROW = 0, LASTROW = FFh and PRTFLAGS bit 0 **set**, so the next PRINT starts at (0,0) (tested: BDABh with IX on the byte before a 0Dh).

A program that prints line by line the way PRINT does: NEXTROW, then PUTSTR at (D,0), then store DE into 7922h (`examples/asm/exd_println.asm`).

## 3.5 The cursor

### CURBLINK — BD39

| | |
|---|---|
| How to call | direct (JP 9403h) |
| Inputs | PRTCOL/PRTROW (7920h/7921h) = cursor cell, 79E8h = character under the cursor, 7965h bit 4 = current phase |
| Effect | toggles 7965h bit 4. New phase on: draws the cursor (character 87h, a solid 5×7 block; if 779Ah bit 0 is set, the 6-byte triangle pattern at 8806h through GPF). New phase off: draws the character from 79E8h. |
| Destroyed | AF, BC, DE, HL (DE = the cursor cell on return); IX, IY kept (tested) |
| Pitfall | If 7964h bit 7 is set and the word at 7FFDh is 0, CURBLINK instead blinks the full-screen "ALL RESET" message (9428h). That is the state of the cold-boot snapshot; the example clears the bit for the duration. |
| Example | `examples/asm/exd_cursor.asm` |

### CURSOROFF — BFE5

Removes the cursor (JP AF9Eh). It only acts when `(79DAh XOR 20h) AND 23h` is 0, i.e. 79DAh (DISPFLG) bit 5 set and bits 0–1 clear (editor waiting for input). Then:
- 7965h (KEYSTATE) bit 2 = 0: it prints a space at (PRTCOL,PRTROW);
- bit 2 = 1 and bit 4 (cursor shown) = 1: it prints the saved character 79E8h (CURCHAR);
- bit 2 = 1 and bit 4 = 0: nothing.

When it prints, AF, BC, DE, HL are destroyed (DE = the cursor cell); otherwise only AF and HL. IX and IY are kept. Tested, all four cases: `examples/asm/exd_cursoroff.asm`.

## 3.6 Status symbols

The annunciators are the bytes of LCD column 144, one per screen row. They are drawn from four flag bytes (7901h–7904h) by bank 15h code at C02Bh.

### SYMREDRAW — BFE8 and SYMDISP — BC7C

| | |
|---|---|
| How to call | direct. SYMREDRAW = `LD HL,7901h` then SYMDISP (8550h → 8553h → far 15:C02Bh). |
| Inputs | SYMDISP: HL = 4 flag bytes laid out like 7901h–7904h. SYMREDRAW: none. |
| Preserved | BC, DE, IX, IY; SYMDISP also keeps HL (tested) |
| Destroyed | AF; SYMREDRAW returns HL = 7901h |
| Notes | SYMDISP lets you light any combination without changing the system flags; SCROLL and LCDINIT use it with a zero block (8521h) to blank the symbols. The next SYMREDRAW (any scroll, mode change, error) restores the real state. |
| Example | `examples/asm/exd_symbols.asm` (block FF FF FF FF gives column bytes 4A 08 A1 84 52 D5) |

Bit map (read from code, checked with the example; names inferred from the flag meanings):

| Screen row | bit: symbol ← flag |
|---|---|
| 0 | 1: RUN ← 7902h b6; 3: PRO ← 7902h b5; 6: TEXT ← 7902h b3 |
| 1 | 3: CASL ← 7902h b4 |
| 2 | 0: STAT ← 7904h b5; 5: 2ndF ← 7901h b4; 7: ? ← 7903h b2 |
| 3 | 2: CAPS ← 7901h b1; 7: kana ← 7901h b2 |
| 4 | 1: small kana ← 7901h b3; 4: "DE" ← 7903h b6; 6: "G" ← 7903h b5 |
| 5 | 0: "RAD" ← 7903h b4; 2: ? ← 7903h b3; 4: PRINT ← 7904h b6; 6: BUSY ← 7901h b0; 7: BATT ← 7903h b0 |

The angle symbol is built from segments: DEG (7903h = 60h) lights "DE"+"G", GRAD (30h) lights "G"+"RAD", RAD (10h) lights "RAD". **7901h bit 0 is the BUSY symbol**: SYM0ON (BFCAh) sets it and SYM0OFF (BE44h) clears it, each redrawing only row 5 (15:C07Ah); HDCOPY uses them while printing. They keep BC, DE, IX, IY and return HL = 7901h. Tested: after BFCAh the row-5 symbol byte is 40h, after BE44h it is 0 (`examples/asm/exd_busy.asm`).

## 3.7 Reading and writing pixels

### LCDRDPIX — BC40

| | |
|---|---|
| How to call | direct (far call to 0E:CA08h) |
| Inputs | HL = x, DE = y (16-bit; on screen only if H = D = 0, L < 144, E < 48) |
| Outputs | C = the LCD byte holding the pixel, A = bit mask `1 << (y AND 7)`, Cy = 0. Off screen: Cy = 1, A = 0. |
| Preserved | HL, DE, IX, IY; off screen also BC (tested) |
| Destroyed | AF, B, C (B = 0 on screen) |
| Example | `examples/asm/exd_pixel.asm` (point and plot built on it) |

### LCDWRBYT — BC46

| | |
|---|---|
| How to call | direct (far call to 0E:CA38h) |
| Inputs | HL = x, DE = y, B = byte |
| Effect | writes B to column x of the page holding y (the low 3 bits of y are ignored); does nothing off screen |
| Preserved | BC, DE, HL, IX, IY; AF destroyed (tested) |
| Example | `examples/asm/exd_pixel.asm` |

Plot = `LCDRDPIX`, `OR C`, `LD B,A`, `LCDWRBYT`. Point = `LCDRDPIX`, `AND C`. The BASIC function POINT (02:F5D8h, vector 02:FF52h) does exactly this and returns **−1** for a point off the screen; it can be called from machine code (3.10).

## 3.8 The graphics engine (bank 0Dh)

BASIC's PSET/PRESET, LINE, CIRCLE and PAINT end in a small set of routines in bank 0Dh. They are reached through the vector table at 0D:FFC4h–FFFDh (3.10) and must be called with a far-call stub:

```asm
line:   call    FARCALL         ; BB6Bh
        defb    0Dh
        defw    0FFD3h          ; V_LINE in g850.inc
```

**Shared state** (all 16-bit coordinates are signed; everything is clipped to 0–143 × 0–47):

| Address | Name | Meaning |
|---|---|---|
| 777Fh | GMODE | 0 = reset (clear dots), 1 = set, 2 or more = XOR. The LINE statement sets it from `R`/`S`/`X`. |
| 777Dh | GPATTERN | 16-bit dash pattern. Each plotted point rotates it left by one; the point is drawn only if the bit rotated out (bit 15) was 1. **Set it to FFFFh** for solid drawing — the cold-boot value is 0000h, which draws nothing. The LINE statement stores its pattern argument here (byte-swapped from the integer) and FFFFh by default. |
| 7967h / 7969h | GLINEX / GLINEY | end point of LINE/BOX; BASIC also uses them as the "last point" for `LINE -(x,y)` |
| 777Ch | — | LINE statement's shape: 4Eh line, 00h box (B), 4Fh filled box (BF) |
| 79DBh / 79DDh | GCURX / GCURY | GPRINT position (3.9) |
| 79E5h | GWAIT | BASIC `WAIT` value; BOX and filled BOX pause by it (0 = no delay) |

g850.inc names the GMODE values GM_RESET (0), GM_SET (1) and GM_XOR (2).

### 0D:FFD0 — plot a point (C707h)

| | |
|---|---|
| Inputs | HL = x, DE = y, GMODE, GPATTERN |
| Preserved | HL, DE, IX, IY (tested) |
| Destroyed | AF, BC |
| Notes | Uses LCDRDPIX/LCDWRBYT. Off-screen points are skipped but still rotate the pattern. |
| Example | `examples/asm/exd_pset.asm` |

### 0D:FFD3 — line (C595h)

| | |
|---|---|
| Inputs | HL, DE = start; GLINEX, GLINEY = end; GMODE; GPATTERN |
| Outputs | HL, DE = start point again; GLINEX/GLINEY unchanged (tested) |
| Destroyed | AF, BC; IX, IY kept (tested) |
| Notes | Bresenham. Lines entirely off one side of the screen only advance the pattern; partly visible lines are drawn point by point and clipped (tested with (100,47)–(300,−100)). |
| Example | `examples/asm/exd_line.asm` |

### 0D:FFD6 — rectangle and 0D:FFD9 — filled rectangle (C442h / C4CBh)

Corners (HL,DE) and (GLINEX,GLINEY), any order. Same mode and pattern rules; the filled version draws one line per row, so it is slow (all the drawing in `exd_line.asm`, two filled boxes included, takes about 3.6 million T-states, roughly 0.45 s at 8 MHz). GLINEX/GLINEY are restored on return (tested). Both destroy AF, BC, DE, HL and keep IX, IY (tested). Both end through C79Ah, which honours the BASIC `WAIT` value in 79E5h (0 = no delay). Example: `examples/asm/exd_line.asm` (outline, filled box, XOR hole).

### 0D:FFC4 — circle from a parameter block (C8BAh)

| | |
|---|---|
| Inputs | HL = 32-byte block, copied to 7C00h: +0 x, +2 y, +4 radius (words); +6 start angle, +0Eh end angle, +16h ratio (8-byte BCD numbers, degrees; angles 0–360 as absolute values); +1Eh mode (0 R, 1 S, 2 X); +1Fh fill pattern (0 = none, 1–6 as PAINT). g850.inc names the offsets CB_X, CB_Y, CB_R, CB_START, CB_END, CB_RATIO, CB_MODE, CB_FILL and the size CB_SIZE. Also clear the two bytes CB_RADS (7C6Dh/7C6Eh): these flags (set by a negative start/end angle in BASIC) draw the radius line at that end. |
| Defaults | start 0 = `00 00 00 00 00 00 00 00`, end 360 = `00 20 36 00 00 00 00 00`, ratio 1 = `00 00 10 00 00 00 00 00` |
| Outputs | Cy = 1 and A = (7F34h) = 60h if there is not enough memory |
| Destroyed | all main registers; IX is decremented by one; IY kept (tested) |
| RAM used | 7C00h–7C6Fh (the input buffer) and **1440 bytes after the BASIC program** ((79E3h)+1 …, must stay below (79FCh)) as a screen copy and work queue |
| Notes | The ratio < 1 squeezes vertically (as in BASIC). Uses the BCD math library, so it is slow: r = 15 takes about 6 million T-states (0.8 s). |
| Example | `examples/asm/exd_circle.asm` |

### 0D:FFC7 — PAINT (D607h)

| | |
|---|---|
| Inputs | HL = x, DE = y, A = pattern 1–6 (not range-checked here) |
| Patterns | 8×8 tiles at 0D:C88Ah, aligned to the screen: 1 horizontal lines (55h), 2 vertical lines, 3 and 4 diagonals, 5 checkerboard, 6 solid |
| Outputs | Cy = 0 when done (also when the start point is off screen: nothing happens). Cy = 1, A = 7F34h = 60h if fewer than 1440 bytes are free after the program (tested). |
| Destroyed | all main registers; IX decremented by one on success; IY kept (tested) |
| RAM used | as CIRCLE (7C1Fh, 7C35h–7C6Eh, 1440-byte work area) |
| Example | `examples/asm/exd_paint.asm` |

## 3.9 GPRINT columns and the statement handlers

### 0E:FFA3 — one GPRINT column (C92Eh)

| | |
|---|---|
| Inputs | A = 8-dot pattern (bit 0 = top); GCURX (79DBh) = x; GCURY (79DDh) = y of the **lowest** dot; GMODE: 0 = replace the 8 dots, 1 = OR, 2 = XOR |
| Outputs | GCURX + 1 (tested) |
| Destroyed | AF, BC, DE, HL; IX, IY kept (tested) |
| Notes | Works at any x and y (the 8 dots may straddle two LCD pages; both are updated). Clipped at the screen edges. The GPRINT statement sets GMODE = 0 first, and (read from code) resets GCURX to 0 at the end unless the statement ends with `;`. GCURSOR (0E:C9FBh) just stores its two arguments in GCURX/GCURY. |
| Example | `examples/asm/exd_gprint.asm` (the manual's arrow `16;40;18;253;18;40;16` at (30,20)) |

### Calling a BASIC statement handler with an argument text

Every graphics statement can also be run from machine code by calling its handler with **IX pointing at the byte before the arguments**. The arguments are plain ASCII (numbers, `&H` hex, the letters S/R/X/B/BF) ended by 0Dh; no tokenising is needed for numeric constants. On error the handler returns Cy = 1 with the BASIC error code in 7F34h (e.g. 10h syntax, 33h out of range, 60h out of memory). The handlers evaluate expressions, so IY and the evaluator stack are used, and IX is left after the parsed text.

```asm
        ld      ix, args - 1
        call    circle          ; circle: call FARCALL / defb 0Dh / defw 0FFCAh
        ...
args:   defm    "(100,23),20,,,0.5,,2"   ; ellipse, filled with pattern 2
        defb    0Dh
```

Statement table (bank 0, 3 bytes per token at `0B039h + 3·token`: flags byte (bank = flags AND 3Fh; bit 7 = allowed in a program, bit 6 = allowed in direct mode), then the address; the token is the byte after FEh). For example CLS and LOCATE have flags 82h, so they work only in a program: typed in RUN mode they give ERROR 12 (tested on rt850); the CLS key clears the screen instead:

| Token | Statement | Vector | Handler | Notes |
|---|---|---|---|---|
| 33h | GPRINT | 0E:FFC7 | C889 | |
| 34h | PSET | 0E:FFBE | C9B6 | `,X` → GMODE 2, else 1 |
| 35h | PRESET | 0E:FFC1 | C9E7 | |
| 50h | CLS | 02:FF5E | E987 | also IOCS BDABh. No arguments: IX must point at the byte before 0Dh or `:` (spaces skipped), else error 10h (tested with 0Dh and with `A`); see 3.4 |
| 51h | LOCATE | 02:FF61 | E930 | V_LOCATEST in g850.inc; sets PRTCOL/PRTROW and PRTFLAGS bit 0 (tested: `3,2`) |
| 60h | PRINT | 01:FFD9 | CC33 | needs the interpreter state (PRINT wait, USING) |
| 68h | GCURSOR | 0E:FFC4 | C9FB | |
| 69h | LINE | 0D:FFE2 | C308 | tested: `(0,0)-(20,10),&HF0F0,B` and `-(40,0),X` (from the last point; GLINEX/GLINEY then hold (40,0)) |
| 6Fh | CIRCLE | 0D:FFCA | C8C5 | tested (`exd_circle.asm`) |
| 70h | PAINT | 0D:FFCD | D614 | pattern must be 1–6: 7 gives Cy = 1, error 33h (tested) |

LINE, LOCATE, CLS and the PAINT error are tested in `examples/asm/exd_stmts.asm`. The PSET, PRESET, GCURSOR, GPRINT and PAINT handlers were also tested this way, through the GSTMT macro (`examples/asm/exm_gstmt.asm`, [macros: graphics](macros.md#graphics)). The GPRINT handler leaves GMODE = 0, so set GMODE again before drawing with the primitives.

## 3.10 POINT and the other vectors of banks 0Dh and 0Eh

Banks 0Dh and 0Eh hold more than graphics. Their vector tables also lead to the line-editor key actions (bank 0Dh) and to the handlers of POKE, PIOSET/PIOPUT, PASS and the structured BASIC statements (bank 0Eh). POINT itself is in bank 02h. Everything here must be far-called (`FAR v` or an `FSTUB v` stub, chapter 2.7). `g850.inc` names the POINT, editor, POKE, PIOSET, PIOPUT and PASS vectors (V_POINT, V_EDINSCH … V_EDDOWN, V_POKEST, V_PIOSETST, V_PIOPUTST, V_PASSST); the structured-statement vectors have no names.

### 02:FF52 — POINT function (F5D8h)

| | |
|---|---|
| Inputs | x on the evaluator stack (push it with PUSHX from `math.inc`), y in X (7F10h), both packed BCD numbers; EVALARGC (79F2h) = 2, as for REC/POL (chapter 5) |
| Outputs | X = 1 (dot set), 0 (dot clear) or **−1** (point off the screen); the stack entry is popped. Cy = 0. |
| Errors | Cy = 1, ERRCODE = 10h if EVALARGC ≠ 2 (tested); 90h if an argument is a string; 33h for a coordinate the 16-bit conversion (02:ED8Ch) rejects (read from code) |
| Destroyed | AF, BC, DE, HL, **IX** (left pointing at the popped stack slot, 7A10h); REG_Y (7F18h) is overwritten |
| Notes | The coordinates are converted to 16-bit integers (negative values wrap), then LCDRDPIX is called with HL = x, DE = y. So (−1,0), (144,0) and (5,100) all return −1 without an error, as in BASIC. The manual's "0 off screen" is wrong. LCDRDPIX + `AND C` (3.7) is much faster when you already have integer coordinates. |
| Example | `examples/asm/exg_point.asm` (set, clear, three off-screen cases, argument-count error) — tested |

The GPOINT and GPOINTHL macros ([macros: graphics](macros.md#graphics)) wrap this: x through I2F onto the evaluator stack, y through I2F into X, EVALARGC = 2, `FAR V_POINT`, then X is turned into A = 1 / 0 / FFh. `point` in `exg_point.asm` does the same with PUSHX.

Related RUN-time resets (read from code): the RUN statement (02:E768h, statement token 10h) calls 02:F611h, which sets GCURX = 0, GCURY = 7 (the GCURSOR default), and 02:F61Dh, which sets GLINEX = GLINEY = 0 (the LINE "last point").

### 0D:FFDC–FFFD — line-editor key actions

EDKEY (BFDFh, chapter 4) dispatches every editing key to one of these vectors (bank-0 far calls at B63Bh–B7B8h: key 08h → FFE8, 09h → FFEB, 0Ah → FFEE, 12h → FFF1, 1Ch–1Fh → FFF4/FFF7/FFFA/FFFD; printable characters → FFDC, keyword keys → FFDF). They work on the input line in INBUF (7C00h) that INPROMPT (BE38h) starts, and redraw the line and the cursor themselves.

Editor state: **7924h** (EDCURIX) cursor index in INBUF, **7925h** end index (where the 0Dh is), **7926h** limit (FFh), **7927h** first editable index, **779Ah bit 0** (EDINSMODE) insert mode, **7905h** TAB width (7 after boot), **7F12h** old cursor index (set by the movers before they call FFE5), **7906h** (EDKEYCHR) the key EDKEY applies.

| Vector | Target | Action | Status |
|---|---|---|---|
| 0D:FFDC | D8E3 | A = character. In insert mode, with the cursor before the end and room left: inserts A at the cursor, cursor right, **Cy = 1**. Otherwise **Cy = 0** and nothing is changed: the caller (EDKEY) then overwrites the character at the cursor. A is returned unchanged (also stored in 779Bh). With a full line in insert mode: Cy = 1 and the character is dropped. | tested |
| 0D:FFDF | D90E | HL = text, BC = count (B = 0): the same for a string (EDKEY uses it for keyword keys such as `PRINT `). Inserts as many bytes as fit. Cy as FFDC. | tested |
| 0D:FFE5 | C1C5 | Move the displayed cursor from index (7F12h) to (7924h): remove the old cursor, recompute the column/row (7929h–792Ah, BUF2XY), scroll the edit window if needed, draw the cursor. All cursor movers end here. | read from code |
| 0D:FFE8 | C000 | BS (08h): delete the character left of the cursor; nothing at the first editable position | tested |
| 0D:FFEB | C01D | DEL (09h, SHIFT+INS): delete the character at the cursor; nothing at the end | tested |
| 0D:FFEE | D947 | TAB (0Ah): cursor to the next multiple of (7905h). In insert mode spaces are inserted; past the end the line is padded with spaces. | tested (overwrite mode) |
| 0D:FFF1 | D8CC | INS (12h): toggle 779Ah bit 0 (insert mode; CURBLINK then shows the triangle cursor) | tested |
| 0D:FFF4 | C0D9 | cursor right (1Ch), stops at the end | tested |
| 0D:FFF7 | C103 | cursor left (1Dh), stops at 7927h | tested |
| 0D:FFFA | C118 | cursor up one screen row (1Eh) inside a line longer than one row; clamped to the start | tested |
| 0D:FFFD | C165 | cursor down one screen row (1Fh); clamped to the end | tested |

Inputs other than A / HL, BC: the editor RAM above. Outputs: the updated INBUF, 7924h/7925h and screen. Destroyed: assume all registers (the BS/DEL redraw path also loads IX when a program line is being edited, 79DAh bit 2). Examples: `examples/asm/exg_edit.asm` (insert, insert string, BS, DEL, INS on/off, left, right, TAB) and `examples/asm/exg_edupdown.asm` (up and down in a 30-character line, both clamps). For ordinary line input use INPUTLINE / EDKEY (chapter 4); call these pieces only to build your own key handling on the ROM editor.

### 0E — POKE, PIOSET, PIOPUT and PASS statement handlers

Called like the graphics statement handlers (3.9): IX = the byte before an ASCII argument text ended by 0Dh, e.g. `GSTMT V_POKEST, "&H1F00,1,2,3"`. Cy = 1 and ERRCODE on error. They use EVAL, so IY and the evaluator stack are used.

| Vector | Target | Token | Statement | Notes | Status |
|---|---|---|---|---|---|
| 0E:FF91 | D206 | 32h | POKE addr, b [, b …] | Address via FTOUINT (0–65535), then one or more values 0–255 separated by commas; each is stored and the address advances. **Addresses 8000h–FFFFh are skipped silently** (no error). No value → error 10h. Error 93h (password protected) when in direct mode (7F36h bit 1) with a password set (79D9h bit 4), via PWCHECK (0E:FF94, IOCS BE8C). | tested |
| 0E:FFBB | CB0F | 48h | PIOSET n | OUT 62h = 0, then OUT 61h = n (11-pin PIO direction byte). | tested (port write) |
| 0E:FFB8 | CAE0 | 49h | PIOPUT n | Needs 78E5h bit 4 (PIO opened), else error 85h; and port 60h AND 3 = 1 (PIO mode), else error 72h. Then OUT 62h = n. | error paths tested (the emulator does not model port 60h) |
| 0E:FF8E | D171 | 13h | PASS "pw" | No BASIC program → error 14h. Argument must be a quoted string of 1–8 characters (else 10h). No password yet: stores it at 79C0h (8 bytes, 0-padded) and sets 79D9h bit 4. Password set: compares; equal → clears bit 4 (protection removed), different → error 92h. | 14h tested; rest read from code |

Example: `examples/asm/exg_poke.asm`.

### 0E:FFD3–FFFD — structured BASIC statements (read from code)

These handlers only work inside a running BASIC program: they scan the following program lines and keep frames on the interpreter's control stack. They are listed for completeness; they cannot be used from machine code. Common points:

- **Block-statement flag 77E6h bit 0.** The interpreter's statement loop (00:A26Eh) sets it when the statement begins with IF, ENDIF, SWITCH, CASE, DEFAULT or ENDSWITCH. The handler tests and clears it (0E:C550h). Without it IF falls back to the one-line IF (CMD_IF, 02:EBC3h); ENDIF, SWITCH, CASE, DEFAULT and ENDSWITCH give error 10h, or 12h in direct mode (7F36h bit 1).
- **Control stack.** Frames live in 7AA6h–7AFFh (byte index in 79F3h, A6h when empty); a parallel stack of frame types is at 77E8h+ (index 77E7h, E8h when empty). Types/sizes: FOR 12h bytes, WHILE 5, REPEAT 4, SWITCH 6. Full → error 50h. Both are reset when a program starts (02:E7F1h).
- **Scanning.** Forward searches go line by line (FFh at the line-number high byte ends the program) and look at the first token of each line; nesting is counted in 7F0Ah.

| Vector | Target | Token | Statement | Behaviour | Errors |
|---|---|---|---|---|---|
| 0E:FFD3 | C62B | 57h | FOR | `var = start TO limit [STEP s]`; pushes a 12h-byte frame: variable address, limit and step (7 bytes each; step 1 by default), pointer to the statement after FOR (via NEXTSTMT 0E:FFD9) | 10h, 31h (bad variable), 50h, 90h (string) |
| 0E:FFD6 | C710 | 5Bh | NEXT | optional variable; drops inner FOR frames until the matching one, adds the step, compares with the limit, loops or pops | 52h when no FOR frame matches (0E:CB45h), 90h |
| 0E:FFDC | C56A | 3Ah | ERASE | list of array names; removes each array from the variable area, moving the memory below up and raising VARBOTTOM (79FCh) | 10h |
| 0E:FFDF | C000 | 56h | IF | block IF when the line ends with THEN: false → skip to the matching ELSE/ENDIF (nested `IF … THEN` lines counted; `ELSE IF … THEN` chains re-evaluate) | 61h missing ENDIF |
| 0E:FFE2 | C0C9 | 76h | ELSE | reached after the true branch: skip to the matching ENDIF; in a one-line IF: skip the rest of the line | 61h |
| 0E:FFE5 | C12E | 4Dh | ENDIF | skip the rest of the line (nothing to pop) | 10h / 12h |
| 0E:FFE8 | C1FA | 7Ah | WHILE | pushes a WHILE frame (condition pointer, pointer after the matching WEND); false → continue after WEND | 63h missing WEND, 50h |
| 0E:FFEB | C25A | 7Bh | WEND | top frame must be this WHILE: back to the condition | 64h |
| 0E:FFEE | C2E1 | 4Eh | REPEAT | pushes a 4-byte frame (loop start) | 50h |
| 0E:FFF1 | C300 | 4Fh | UNTIL | top frame must be REPEAT (else 62h); condition false → back to REPEAT, true → pop | 62h |
| 0E:FFF4 | C33A | 7Ch | SWITCH | evaluates the expression (copied to 7790h), scans for the CASE whose value is equal (OPEQ, BB4Dh), else DEFAULT, else ENDSWITCH | 68h missing ENDSWITCH, 50h |
| 0E:FFF7 | C449 | 7Dh | CASE | reached at the end of a case body: skip to ENDSWITCH | 66h (CASE after DEFAULT), 69h |
| 0E:FFFA | C47E | 7Eh | DEFAULT | as CASE | 66h, 69h |
| 0E:FFFD | C4B3 | 7Fh | ENDSWITCH | pops the SWITCH frame | 69h missing SWITCH |

### The complete vector tables

Bank 0Dh, JP table at FFC4h–FFFDh:

| Vector | Target | Meaning | Status |
|---|---|---|---|
| FFC4 | C8BA | CIRCLE from a 32-byte block (3.8) | tested |
| FFC7 | D607 | PAINT HL, DE, A (3.8) | tested |
| FFCA | C8C5 | CIRCLE statement handler (token 6Fh) | tested |
| FFCD | D614 | PAINT statement handler (70h) | tested |
| FFD0 | C707 | plot a point (3.8) | tested |
| FFD3 | C595 | line (3.8) | tested |
| FFD6 | C442 | box outline (3.8) | tested |
| FFD9 | C4CB | filled box (3.8) | tested |
| FFDC | D8E3 | editor: insert character A in insert mode | tested |
| FFDF | D90E | editor: insert string HL, BC in insert mode | tested |
| FFE2 | C308 | LINE statement handler (69h) | tested |
| FFE5 | C1C5 | editor: move the displayed cursor from (7F12h) to (7924h) | read from code |
| FFE8 | C000 | editor: BS | tested |
| FFEB | C01D | editor: DEL | tested |
| FFEE | D947 | editor: TAB | tested |
| FFF1 | D8CC | editor: INS (toggle insert mode) | tested |
| FFF4 | C0D9 | editor: cursor right | tested |
| FFF7 | C103 | editor: cursor left | tested |
| FFFA | C118 | editor: cursor up one row | tested |
| FFFD | C165 | editor: cursor down one row | tested |

Bank 0Eh, JP table at FF8Bh–FFFDh (IOCS = the bank-0 entry that far-calls it):

| Vector | Target | Meaning | Status |
|---|---|---|---|
| FF8B | CEA0 | serial shutdown before power-off (IOCS SIOPWROFF BB2F) | see chapter 6 |
| FF8E | D171 | PASS statement (13h) | 14h tested |
| FF91 | D206 | POKE statement (32h) | tested |
| FF94 | D241 | PWCHECK: NZ if direct mode and a password is set (IOCS BE8C) | read from code |
| FF97 | D07D | BEEP statement (29h) | tested (ch. 4) |
| FF9A | D0EA | BEEP core (V_BEEP) | tested (ch. 4) |
| FF9D | CCC3 | USART: peek received byte (IOCS SIOPEEK BB59) | see chapter 6 |
| FFA0 | CD2C | USART: wait and peek (IOCS SIOPEEKW BB65) | see chapter 6 |
| FFA3 | C92E | one GPRINT column (3.9) | tested |
| FFA6 | CF7A | receive Intel HEX (IOCS HEXRECV BE11) | see chapter 6 |
| FFA9 | CEA7 | send Intel HEX (IOCS HEXSEND BE0B) | see chapter 6 |
| FFAC | CBCB | USART send byte (IOCS SIOPUT BBE9) | see chapter 6 |
| FFAF | CD7F | USART receive byte (IOCS SIOGET BBEF) | see chapter 6 |
| FFB2 | CD94 | USART open (IOCS SIOOPEN BBF5) | see chapter 6 |
| FFB5 | CDD7 | USART close (IOCS SIOCLOSE BBFB) | see chapter 6 |
| FFB8 | CAE0 | PIOPUT statement (49h) | error paths tested |
| FFBB | CB0F | PIOSET statement (48h) | tested |
| FFBE | C9B6 | PSET statement (34h) | tested |
| FFC1 | C9E7 | PRESET statement (35h) | tested |
| FFC4 | C9FB | GCURSOR statement (68h) | tested |
| FFC7 | C889 | GPRINT statement (33h) | tested |
| FFCA | CA08 | read the LCD byte of a pixel (IOCS LCDRDPIX BC40) | tested |
| FFCD | CA38 | write the LCD byte of a pixel (IOCS LCDWRBYT BC46) | tested |
| FFD0 | D065 | USART end-of-file test (IOCS UARTEOF BBE3) | see chapter 6 |
| FFD3 | C62B | FOR statement (57h) | read from code |
| FFD6 | C710 | NEXT statement (5Bh) | read from code |
| FFD9 | C6E7 | NEXTSTMT: store the pointer to the next statement at (DE) (IOCS BE80) | read from code |
| FFDC | C56A | ERASE statement (3Ah) | read from code |
| FFDF | C000 | IF statement (56h) | read from code |
| FFE2 | C0C9 | ELSE (76h) | read from code |
| FFE5 | C12E | ENDIF (4Dh) | read from code |
| FFE8 | C1FA | WHILE (7Ah) | read from code |
| FFEB | C25A | WEND (7Bh) | read from code |
| FFEE | C2E1 | REPEAT (4Eh) | read from code |
| FFF1 | C300 | UNTIL (4Fh) | read from code |
| FFF4 | C33A | SWITCH (7Ch) | read from code |
| FFF7 | C449 | CASE (7Dh) | read from code |
| FFFA | C47E | DEFAULT (7Eh) | read from code |
| FFFD | C4B3 | ENDSWITCH (7Fh) | read from code |

The serial and Intel-HEX entries are reached through their IOCS entries; chapter 6 documents them (the emulator has no serial device).

## 3.11 Direct LCD access

When the ROM routines are too slow or too coarse, write to the controller yourself (`examples/asm/exd_lcdport.asm`):

1. Wait until bit 7 of `IN A,(40h)` is 0 before every command or data access.
2. Select the page: `OUT (40h), 0B0h + ((LCDTOP + row) AND 7)`.
3. Select the column x (0–143; 144 = symbols): `OUT (40h), 10h + (x >> 4)`, then `OUT (40h), x AND 0Fh`.
4. Write bytes to port 41h; each is an 8-dot column (bit 0 at the top) and the column advances by one.
5. To read: one dummy `IN A,(41h)` after setting the address, then real reads (the column advances on each read).

Other commands used by the ROM:

| Routine | Commands sent to port 40h |
|---|---|
| LCDINIT BFD6h (8753h) | A8h, CFh, 80h + (contrast AND 1Fh) (contrast in 779Ch, checked against the limits at BB2Ch–BB2Eh), 25h, delay, EDh, OUT 1Ch = 1, AEh; LCDTOP = 0, clears the screen with RPTCHR, symbols blanked; then LCDON |
| LCDON BFD3h (87AAh) | 40h + 8·LCDTOP (start line), AFh (display on) |
| LCDOFF BC4Ch (87C1h) | AEh, A5h, 24h; OUT 1Ch = 0 |
| SCROLL | 40h + 8·LCDTOP |
| CONTRAST BBCEh | 80h + n |

LCDINIT was checked on the emulator (screen cleared, LCDTOP = 0, symbol column 0; call SYMREDRAW afterwards; `exs_lcd.asm`). LCDINIT destroys AF, BC, DE, HL; LCDON and LCDOFF destroy only AF; all three keep IX and IY (tested). The emulator does not model display on/off, contrast, A4h/A5h or A6h/A7h, so their visible effect is untested; the port writes were counted on rt850 (LCDOFF: three commands to port 40h, the last 24h, and OUT 1Ch = 0).

## 3.12 Pitfalls

- After a scroll LCDTOP is not 0. Always add it when you address pages yourself.
- GPATTERN (777Dh) must be FFFFh for solid graphics; the boot value 0000h draws nothing.
- The GPRINT statement handler leaves GMODE = 0 (reset). Set GMODE again before drawing anything else.
- The graphics routines in bank 0Dh/0Eh must be far-called; they also far-call back into bank 0, which is fine.
- CIRCLE and PAINT use 7C00h–7C6Fh and 1440 bytes after the BASIC program. Do not keep data there.
- ERRDISP/ERRLINE lock the mode keys (7903h bit 1); call MODEUNLK if you continue.
- GPF and PUTCHR do not range-check: a wrong E writes into the symbol column.
- RPTCHR stops at the end of the screen; PUTSTR scrolls.
- POINT (02:FF52h) needs EVALARGC = 2 and x on the evaluator stack, destroys IX and returns −1 (not 0) off screen.
- POKE through its handler silently ignores addresses 8000h–FFFFh.
- The bank 0Dh vectors FFDC–FFFD are line-editor actions, not graphics; the bank 0Eh vectors FFD3–FFFD are structured-statement handlers that only work inside a running program.
