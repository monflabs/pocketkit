# 8. System, editor and device internals

This chapter covers the IOCS entries left over from chapters 3–6:
- modes and machine control: the mode entries, the contrast screen, LCD power, system defaults, the OFF-key test, key auto-repeat (8.1);
- the RAM-disk file menu: the page helpers, the FILES browser, saving the TEXT area to a DAT file, "delete all" (8.2);
- I/O streams: IORESET, the COM-port checks, the legacy serial buffer, printer helpers, cassette (8.3);
- the internals of the ROM line editor (8.4).

Status: **tested** = run on the emulator (`tools/rt850`), with the example named or with a raw `rt850` run; **read from code** = disassembled, not run. The examples are `examples/asm/exs_*.asm` (`python3 tools/runex.py exs`). Many of the editor entries only make sense inside the ROM's own main loop; for those the goal is a precise description and the reason they are not for custom code.

Corrected names in this chapter (old name in brackets): FILESMENU BDF9h (UNKNOWN), MODEKEY BE2Ch (KEYDISP), BATTCHK2 BFA6h (PRNHAND), EDGETKEYD BE59h (KANAKEY), TXTCSAVE / TXTCLOAD / TXTCLOADV BD8Dh / BD93h / BD99h (BSAVE / BLOAD / BLOADV). `inc/g850.inc` has the new names and keeps the old ones (except UNKNOWN) as aliases, so older code still assembles.

## Summary

| Address | Name | Purpose | Status |
|---|---|---|---|
| BBCE | CONTRAST | LCD contrast screen (up/down, CLS leaves); never returns | tested |
| BC7F | CASLMODE | enter CASL; never returns | tested (raw) |
| BC9D | CMODE | IORESET, enter C; never returns | tested |
| BCA3 | BASEN | load and run the built-in BASE-N BASIC program; never returns | tested (raw) |
| BCAF | BASENKEY | BASE-N key: BASEN unless a program/INPUT is running | read from code |
| BCA9 | SELFTEST | factory test, **erases RAM**; never returns | tested (raw) |
| BCBE | STAT | enter STAT; never returns | tested (raw) |
| BE1D | TEXTLOOP | TEXT editor key loop | tested (raw) |
| BE2C | MODEKEY | act on a mode character (BASIC toggles RUN/PRO and returns) | tested (raw) |
| BCD0 | BRKPT | monitor breakpoint manager | read from code |
| BC4C | LCDOFF | LCD power-down | tested (port writes) |
| BFD3 | LCDON | start line + display on | tested (port writes) |
| BFC1 / BFC7 | HWINIT / HWINIT2 | keyboard and system defaults (hooks, repeat, auto-off) | tested |
| BD36 | KEYTST0 | is the OFF key down? | tested |
| BCDC | KEYREPEAT | make GETKEY repeat the held key | tested |
| BE32 | APOFF | auto power-off (chapter 4.8) | tested (ch. 4) |
| BDD5 / BDB7 / BDB1 | DIRFIRST / DIRNEXT / DIRPREV | file-menu page and selection | tested |
| BDF9 | FILESMENU | BASIC FILES browser; LOAD key loads the file | tested |
| BC0D | FSAVETXT | write the TEXT area into an existing DAT file | tested |
| BD69 | RFINITQ | "ARE YOU SURE? (Y)" then delete all files of a list | tested |
| BB35 | DATBOOT | unused factory loader (Chip Drive shell) | read from code |
| BD51 | IORESET | close files #2/#3 and the 11-pin device | tested |
| BB44 | COMISOPEN | is the COM channel open? | tested |
| BBDD | COMEOF | EOF(COM) | tested |
| BBE3 | UARTEOF | EOF test of the USART buffer | tested |
| BB65 | SIOPEEKW | wait for a USART byte, peek it | tested (timeout, BREAK) |
| BB2F | SIOPWROFF | serial shutdown before power-off | tested (port writes) |
| BFA9 / BFA3 | RDPEEK / RDSKIP | legacy serial buffer: peek / drop a byte | tested |
| BFA6 | BATTCHK2 | same code as BATTCHK (BC6Dh) | tested (raw) |
| BD75 / BDFF | LPRLINE / PRTLIST | print 7C00h / one program line | tested (no printer) |
| BD4B | LPRSTR | PRTLINE with control-code translation | tested (no printer) |
| BE05 | PRTFLUSH | print and clear the LPRINT buffer | tested (no printer) |
| BE29 | PRTCLRBUF | clear the LPRINT buffer without printing | tested |
| BE74 | PNPTOGGLE | the P↔NP key | tested (no printer) |
| BBA4 | HDCOPY | screen hard copy | tested (returns without a printer) |
| BEAD / BF25 / BF1F | PRTINIT / LPTSTR / LPTCRLF | see chapter 6.5 | tested (ch. 6) |
| BD27 / BD1B / BD21 | CSAVE / CLOAD / CLOADV | cassette image save / load / verify | CSAVE run; others BREAK path |
| BD8D / BD93 / BD99 | TXTCSAVE / TXTCLOAD / TXTCLOADV | cassette ASCII save / load / verify of TEXT lines | read from code |
| BB71 | INPSTART | INPROMPT with `<` | tested |
| BFDC | EDCLRLN | clear the editable part of the input line | tested |
| BB86 / BCB8 / BE23 | EDPUTCH / EDKEY4 / KEYB86B3 | EDKEY with a different bank on return | tested |
| BC61 | EDREDRAW | list the program lines below a line | tested |
| BE59 / BE2F | EDGETKEYD / KEYB92B3 | EDGETKEY variants | read from code |
| BFD9 / BCBB | EDLNENTR / EDRST4 | start editing the tokenised line in 7D00h | read from code |
| BB74 / BB7A / BB80 | EDUPDOWN / EDCTRLKEY / EDENTER | main-loop key handlers | read from code; not for custom code |
| BBBC / BBC2 | EDSCROLL / EDSHOWLN | program-line editor window | read from code; not for custom code |
| BC4F / BC52 / BC55 / BC58 / BC5B | BUF2XY / EDCURON / EDCURPOS / EDCHKEND / EDCUROFF | cursor and row-table helpers | read from code |
| BDED / BDF6 / BDF0 | EDLREDRAW / EDLDISP / SETED1 | line display, 7965h reset | read from code |

## 8.1 Modes and machine control

### Mode entries: CASLMODE — BC7F, CMODE — BC9D, STAT — BCBE, BASEN — BCA3, TEXTLOOP — BE1D

| | |
|---|---|
| How to call | `JP` (they never return); the stack is reset by the mode |
| Inputs | none |
| What they do | **CASLMODE**: bank 3 `JP FFE5h` → D610h, sets 7902h bit 4, shows `*** CASL ***` / `Assemble Monitor Go`. **CMODE**: IORESET (01:FF43h), then bank 08h C000h: `*** C ***` / `Compile Trace Go Stdout`. **STAT** (04:E82Fh): back to BASIC if 7904h bit 5 is already set, else IORESET and the STAT menu. **TEXTLOOP** (0F:C5FCh): the TEXT editor (`TEXT EDITOR` title, `<` input line). **BASEN** (00:A218h): 04:C743h loads the built-in BASE-N program **into the BASIC area** (asking `BASIC DELETE OK?` if a program exists; a refusal returns to the main loop), sets RUN mode and CAPS, puts `G.100` + RETURN in 7C00h and runs the main loop, so the BASE-N menu is a BASIC program |
| Pitfalls | BASEN replaces the user's BASIC program. TEXTLOOP is the editor loop of TEXT mode; it does not return to its caller in normal use |
| Status | tested: every entry was jumped to on rt850 and showed its menu (`*** CASL ***`, the STAT menu, `TEXT EDITOR` with `<`, the BASE-N program's `(1,2,3,4)?` menu); CMODE in `examples/asm/exs_mode.asm`. The internal addresses and flags are read from code |

### BASENKEY — BCAF

The BASE-N key code (F1h) handler (00:A210h): if 79DAh bit 1 is set (a program or INPUT is running) it jumps back into the main loop (9668h), otherwise it runs BASEN. Never returns. Read from code.

### SELFTEST — BCA9

| | |
|---|---|
| How to call | do not |
| What it does | maps bank 7 and jumps to C000h: a factory test that **writes test patterns over all RAM from ((7930h)+1)×100h up to 77FFh** (program, files, variables are lost), then checks the ROM sum; shows `RAM CHECK OK`, `ROM CHECK OK` or `RAM ERROR` / `ROM ERROR`, and loops. On error it waits for BREAK (other keys are ignored), then runs the test again |
| Status | tested raw: rt850 shows `ROM ERROR 000000` (the checksum does not match the dumped banks). The RAM range and the BREAK loop are read from code. Not for custom code: destructive and never returns |

### MODEKEY — BE2C (was KEYDISP)

| | |
|---|---|
| How to call | `CALL 0BE2Ch` (direct) |
| Inputs | A = mode character as GETCHR returns it: 01h BASIC, 02h TEXT, 03h C, F0h ASMBL, F2h contrast; any other value selects STAT (also F1h, so test BASE-N yourself) |
| Outputs | 01h: toggles RUN ↔ PRO (7902h bits 5/6), clears the screen, redraws the symbols and **returns** (Z, Cy = 0). Every other code enters the mode and never returns |
| Notes | Returns at once if 79DAh bit 1 is set. 03h calls IORESET first. The TEXT editor uses it for its mode keys (0F:C6F0h) |
| Status | tested raw for 01h (returns, 7902h 40h → 20h), 02h (TEXT menu), 03h (C menu), 04h and F1h (STAT menu), F0h (`*** ASSEMBLER ***`), F2h (contrast) |

### CONTRAST — BBCE

| | |
|---|---|
| How to call | `JP 0BBCEh` (never returns) |
| Inputs | (779Ch) = contrast 00h–0Ah |
| What it does | SP = 7FF8h, screen `*** LCD CONTRAST ***` with arrows `DARK` (↑) and `LIGHT` (↓). ↑ adds 1 to 779Ch up to the maximum (BB2Eh) = 0Ah; ↓ subtracts 1 down to (BB2Dh) = 00h. Each change is sent at once: wait for LCD ready, `OUT (40h), 80h + n`. CLS (0Ch / 0Bh) leaves through BASMODE (BD48h) |
| RAM used | 779Ch (contrast; LCDINIT replaces a value outside 00h–0Ah by (BB2Ch) = 05h), 7965h bit 1 (key repeat is armed while a key is held) |
| Status | tested: `examples/asm/exs_contrast.asm` (3, ↑ ↑ ↑ ↓, CLS → 5, BASIC prompt) |

To set the contrast from a program, store 0–0Ah in 779Ch and either call LCDINIT (clears the screen) or wait for the LCD and send `OUT (40h), 80h + n` yourself (`examples/asm/exs_lcd.asm`).

### LCDOFF — BC4C

| | |
|---|---|
| How to call | `CALL 0BC4Ch` |
| What it does | LCD commands AEh (display off), A5h (all dots on: with display off this is the SED1560 power-save mode), 24h, waiting for ready before each; then `OUT (1Ch), 0` |
| Destroyed | AF |
| Notes | The display memory is kept. **LCDON does not undo it**: it sends neither A4h nor 25h, nor `OUT (1Ch),1`. Use LCDINIT (BFD6h), as the power-on code does (01:C07Ah calls BFD6h then BFD3h); it clears the screen. POWEROFF (BC79h) starts with LCDOFF |
| Status | tested (port writes; rt850 does not model display power): `examples/asm/exs_lcd.asm` |

### LCDON — BFD3

| | |
|---|---|
| How to call | `CALL 0BFD3h` |
| What it does | waits for ready, `OUT (40h), 40h + 8×(790Dh)` (display start line = LCDTOP), then `OUT (40h), AFh` (display on) |
| Destroyed | AF |
| Notes | LCDINIT ends by falling into it. On its own it only turns the display on after an `AEh` command; to hide drawing, sending AEh / AFh yourself is enough |
| Status | tested (port writes): `examples/asm/exs_lcd.asm` |

### HWINIT — BFC1, HWINIT2 — BFC7

| | |
|---|---|
| How to call | `CALL 0BFC1h` (BFC7h jumps to the same code, 00:882Fh) |
| What it does | the second half of SIOINIT (BFC4h) without the serial settings: RET (C9h) into the hooks 78F7h, 78FAh, 78FDh (only the opcode byte; the old JP address stays), 78F1h = 50h, 78F2h = 08h, 78F3h = 0Ah, 78F4h = 069Eh (auto power-off ticks), 78E3h = 000Ah, 0038h = `JP BC37h`, 7965h = 78F0h = 7798h = 0, `OUT (17h),07h` (interrupt mask), `OUT (70h),02h` |
| Destroyed | A, HL |
| Notes | Handy to undo hooks and timeouts before leaving. Used by the cold and warm start (01:C0DCh, C151h) |
| Status | tested: `examples/asm/exs_hwinit.asm` (hooks, 78F0h–78F5h, 0038h, port 17h); 78E3h, 7965h, 7798h, port 70h and BC, DE kept were checked in a separate rt850 run |

### KEYTST0 — BD36

| | |
|---|---|
| How to call | `CALL 0BD36h` |
| Outputs | NZ if the **OFF key** (strobe 0, bit 0 = key code 01h) is down, Z if not; A = 0 in both cases |
| Preserved | BC, DE, HL |
| Notes | `OUT (11h),1`, short delay, `IN (10h)` bit 0; if set, a second delay and read (debounce); then `OUT (11h),0`. No HALT, no key buffer. The power-on code uses it to switch off again while OFF is held |
| Status | tested: `examples/asm/exs_offkey.asm` (polling until the queued OFF key goes down) |

### KEYREPEAT — BCDC

| | |
|---|---|
| How to call | `CALL 0BCDCh`, right after GETKEY returned a key, while it is still held |
| Outputs | 797Eh = (78F1h), 7965h bit 1 set, A = 0. If bit 1 was already set it returns at once with NZ and A unchanged |
| Destroyed | AF, HL |
| Notes | GETKEY counts 797Eh down once per wait pass (one HALT, i.e. one interrupt) and returns the same key again at zero, reloading 797Eh from 78F2h. Releasing the key or pressing another clears 7965h bit 1, so arm it again after every new key (the CONTRAST screen and the editor do this). Boot values: delay 50h, interval 08h passes |
| Status | tested: `examples/asm/exs_keyrepeat.asm` (delay and interval shortened to 2 because rt850 holds a key only briefly) |

### BRKPT — BCD0

The monitor's breakpoint manager (far call 04:D29Ch). Four breakpoints at 7934h, 7936h, 7A22h, 7A24h (0 = none), saved bytes 79BEh, 79BFh, 7A20h, 7A21h, armed flags 7933h bits 0–3.

| A | Action |
|---|---|
| F0h | IX = text: a hex address ended by 0Dh (else Cy = 1, A = 0). Saves the byte at each breakpoint and writes F7h (`RST 30h`) there (MON `G` does this before jumping) |
| F1h | puts the saved bytes back where the byte is still F7h (after `G` returns, 03:F314h) |
| F2h | hit check, called by REGOUT (BD03h) |
| F3h | clears one breakpoint |
| 42h (`B`) | parses the monitor `B` command at IX |

Read from code. Not useful outside the monitor; `RST 30h` (REGOUT, chapter 4.5) is the simpler breakpoint.

## 8.2 RAM-disk file menu

These routines drive the file lists of the TEXT and BASIC menus. 77ABh bit 0 selects the list (0 TXT/BAS, 1 DAT, chapter 6.4); 790Eh is the selected file number, 790Fh its screen row, 7911h its header address, 7910h the column the next name is written to.

### DIRFIRST — BDD5

| | |
|---|---|
| How to call | `CALL 0BDD5h` (far call 04:C07Bh) |
| Inputs | 77ABh bit 0 = list; **clear bit 0 of 7911h** (see pitfall) |
| Outputs | 7E00h–7E8Fh: up to six 24-character lines `      NAME    .EXT  size` (name at column 6), 0 at 7E8Fh; 790Eh = 1, 790Fh = 0, 7911h = header of the last file listed. Cy = 0; Cy = 1 if the list is empty |
| Destroyed | AF, HL (BC, DE kept) |
| Pitfalls | Outside TEXT mode (7902h bit 3 clear) with (7911h) bit 0 set, it walks to the **last** file and puts only that one on line 0 (790Eh = number of files). This is the FILES `B` option (04:C033h sets the bit); a stale odd header address in 7911h triggers it by accident, which is why chapter 6 saw "only the last file". The size field is written one byte too far: the last digit also lands in column 0 of the next line, and the 0 at 7E8Fh hides the last character of line 6 |
| Status | tested: `examples/asm/exs_dir.asm` |

### DIRNEXT — BDB7, DIRPREV — BDB1

| | |
|---|---|
| How to call | `CALL 0BDB7h` / `CALL 0BDB1h` (far calls 04:C179h / 04:C14Fh) |
| Outputs | **NZ, Cy = 0**: A = the new row (0–5), just move your highlight. **Z, Cy = 0**: the list must scroll; HL = 7E00h holds the new line (24 characters, 0 at 7E18h) for row 5 (DIRNEXT) or row 0 (DIRPREV); the row stays 5 / 0. **Cy = 1**: already at the last / first file, nothing changed (DIRNEXT: A = 94h) |
| RAM | 790Eh ± 1, 790Fh, 7911h = header of the new file (so FILELOADS / FLOADTXT can follow directly) |
| Status | tested: `examples/asm/exs_dir.asm` (7 DAT files: 5 moves, a scroll, the end; back up to a scroll and the top) |

### FILESMENU — BDF9 (was UNKNOWN)

| | |
|---|---|
| How to call | `CALL 0BDF9h` (far call 03:CC4Ah) |
| Inputs | 77ABh bit 0 = list; 7911h bit 0 cleared as for DIRFIRST |
| What it does | the BASIC `FILES` browser (statement 04:C033h): clears the screen, prints the DIRFIRST page, marks the selection at column 5, then loops on GETCHR: ↑ / ↓ move (DIRPREV / DIRNEXT, scrolling the screen); BREAK or CLS return A = 0, Cy = 0; the LOAD key (SHIFT+M, keyword token 18h) calls FILELOADS for the selected file and returns its result (Cy = 0, A = 0 on success, else Cy = 1, A = error). RETURN is ignored at this entry. An empty list returns at once with A = 0 |
| Destroyed | all |
| Status | tested: `examples/asm/exs_files.asm` (two BAS files, ↓, SHIFT+M loads the second) |

### FSAVETXT — BC0D

| | |
|---|---|
| How to call | `CALL 0BC0Dh` (far call 04:F6ECh) |
| Inputs | IX = byte before the quoted DAT file name (`"NAME.DAT"` + 0Dh, as FINIT) |
| Outputs | Cy = 0: the TEXT area is written into the file as plain lines **without line numbers**, each ended by 0Dh 0Ah, then 1Ah; used size (+16h) updated. If the file was not empty, `FILE OVERWRITE OK? (Y)` is shown on row 4 and a key read: not Y → Cy = 0, A = that character, file unchanged |
| Errors | Cy = 1, A = (7F34h): 94h if the file does not exist (it never creates one: make it with FINIT first); 60h when a line does not fit (the lines before it stay) |
| Notes | The reverse of FLOADTXT (BC01h). Works inside OPENGAP / CLOSEGAP. Called by the TEXT-mode file menu |
| Status | tested: `examples/asm/exs_fsavetxt.asm` |

### RFINITQ — BD69

| | |
|---|---|
| How to call | `CALL 0BD69h` (far call 03:CD09h) |
| Inputs | **A = screen row** (0–5) for the question; 77ABh bit 0 = list |
| What it does | clears row A, prints ` ARE YOU SURE? (Y)`, waits for a character (GETCHR, so mode keys act); `Y` → FILEALLDEL (BDC3h) deletes every file of the list; any other key → A = 0, nothing deleted |
| Status | tested: `examples/asm/exs_rfinitq.asm` |

### DATBOOT — BB35

Far call 12:CE6Ch; no caller in the ROM. It looks for the first DAT file whose size field (+11h) is 0822h (capacity 800h), sets its used size to 0800h and copies 2 KB from 12:C66Ch into it: a block of harmless one-byte opcodes (37h, BBh, 88h, 9Bh, A8h) followed by the C source of `SHELL ver 1.1 Chip Drive OS` (2001/03/05), a factory tool that reads and writes a memory chip through the PIO port (60h–62h). If the USER area is exactly 0100h–08FFh it also copies the 2 KB to 0100h. Then, if the first data byte is 37h, it jumps into the file data. Read from code. Not for custom code.

## 8.3 I/O streams, printer and cassette

### IORESET — BD51

| | |
|---|---|
| How to call | `CALL 0BD51h` (far call 01:F9DAh) |
| What it does | sets 779Dh bit 0; FCLOSE #2 and #3 (an output file gets its 1Ah mark and size); then closes the COM device recorded in 78E5h: PIO open (port 60h mode 1) → `OUT (62h),0`; UART open (mode 2) → SIOCLOSE; legacy output open with IB2 high → sends the EOF character (78EFh); then `OUT (18h),0`, `OUT (60h),0` (legacy mode), 78E5h AND C0h, CLOSSR (port 15h), a USART reset pulse (74h = 1, 73h 0/1/0, 74h = 0), clears 779Dh bit 0 |
| Outputs | Cy = 0 |
| Errors | an open device in the wrong port-60h mode sets 7F34h = 72h but the reset continues |
| Notes | Called from about ten places: RUN (02:E7B9h), the mode entries (C, STAT, …), FILELOADS, DELLINES, the OFF key. Use it as "close all" before leaving a program that opened files |
| Status | tested: `examples/asm/exs_ioreset.asm` (an output file left open is closed with "HI" + 1Ah) |

### COMISOPEN — BB44

| | |
|---|---|
| How to call | `CALL 0BB44h` (far call 01:FDFEh) |
| Outputs | Cy = 0 if the COM channel is open for the current 11-pin mode: port 60h AND 3 = 0 (legacy) needs 78E5h AND 0Eh ≠ 0; = 2 (UART) needs 78E5h bit 5. Mode 1 (PIO) and 3: always Cy = 1. Not open: Cy = 1, A = 0, **no error code** |
| Status | tested: `examples/asm/exs_comeof.asm` |

### COMEOF — BBDD

| | |
|---|---|
| How to call | `CALL 0BBDDh` (far call 01:FE57h) |
| Outputs | sets 77A8h = 1 (device COM), peeks the next byte: legacy input open (78E5h bit 1) → RDPEEK; UART → SIOPEEKW (waits up to the timeout). A = FFh if the byte is 1Ah (or the EOF character), else A = 0; Cy = 0 |
| Errors | Cy = 1, A = (7F34h): 85h nothing open; 80h legacy data exhausted (driver code 1 through SIOERR) |
| Status | tested: `examples/asm/exs_comeof.asm` (fake legacy line `A`, 1Ah) |

### UARTEOF — BBE3

| | |
|---|---|
| How to call | `CALL 0BBE3h` (far call 0E:D065h) |
| Outputs | SIOPEEK, then A = FFh if the next byte is 1Ah **or nothing has been received**, else 0; Cy = 0. Errors through SIOERR (Cy = 1) |
| Status | tested (empty buffer → FFh): `examples/asm/exs_comeof.asm` |

### SIOPEEKW — BB65

| | |
|---|---|
| How to call | `CALL 0BB65h` (far call 0E:CD2Ch) |
| Inputs | (779Eh) = timeout in timer ticks (default 02D0h; FFFFh = wait for ever) |
| Outputs | NZ, Cy = 0, A = next received byte (not consumed). Cy = 1 with A = 03h timeout, 00h BREAK (7F35h bit 5 set), 0Fh port 1Dh bit 0 (battery) |
| Status | tested: timeout with 2 ticks (`examples/asm/exs_comeof.asm`), BREAK raw |

### SIOPWROFF — BB2F

Far call 0E:CEA0h: CLOSSR (port 15h AND 7Eh, `OUT (18h),0`) and the USART reset pulse (74h = 1, 73h 0/1/0, 74h = 0); Cy = 0. POWEROFF calls it. Tested raw (port writes 15h, 18h, 73h, 74h).

### RDPEEK — BFA9, RDSKIP — BFA3

| | |
|---|---|
| How to call | `CALL 0BFA9h` / `CALL 0BFA3h` (bank 0) |
| Inputs | the legacy receive buffer: 7B00h line ending with 00h, (78E7h) = next byte, 78ECh bit 7 = no more data |
| Outputs | RDPEEK: A = next byte (the EOF character 78EFh is returned as 1Ah), not consumed, Cy = 0; buffer empty and 78ECh bit 7 set: Cy = 1, A = FFh. RDSKIP: drops one byte, **AF preserved** |
| Notes | With the buffer empty and 78ECh bit 7 clear both first receive the next line (RDBSR1): they wait for the line, BREAK ends the wait |
| ROM bug | RDPEEK at the end of the data (Cy = 1) still moves (78E7h) back by one, so the last byte would be read again: stop on Cy |
| Status | tested: `examples/asm/exs_rdpeek.asm` |

### BATTCHK2 — BFA6 (was PRNHAND)

Jumps to the same code as BATTCHK (BC6Dh, 00:8E9Eh): battery test unless the low-battery flag 7903h bit 0 is set; AF preserved. Tested raw (A and flags kept, port 1Eh 01h then 03h). See chapter 4.8.

### LPRLINE — BD75, PRTLIST — BDFF

| | |
|---|---|
| How to call | `CALL 0BD75h` / `CALL 0BDFFh` (far calls 01:E5E5h / 01:E644h) |
| Inputs | LPRLINE: text at 7C00h ending with 0Dh. PRTLIST: a tokenised program line at 7D00h |
| What they do | LPRLINE copies 24 characters at a time to 7F10h and prints them with PRTLINE; the continuation chunks start with two spaces; the last chunk is space-padded; BREAK between chunks stops. PRTLIST clears 7F35h bit 5, detokenises 7D00h into 7C00h, then prints the same way without the indent (LLIST of one line) |
| Errors | no printer: Cy = 1, A = (7F34h) = 84h |
| Destroyed | all; PRTLIST also IX, IY |
| Status | tested without a printer: `examples/asm/exs_lprint.asm` |

### LPRSTR — BD4B

| | |
|---|---|
| How to call | `CALL 0BD4Bh` (far call 01:E6BCh) |
| Inputs | **7F10h = 24 characters**. HL and B are ignored: the ready check (01:E6F2h) reloads HL = 7F10h, B = 18h |
| What it does | PRTLINE with codes 10h–1Fh translated through 01:E6E2h (10h–14h, 17h, 18h → space; 15h → 82h; 16h → 83h; 19h → 02h; 1Ah → FCh; 1Bh → 27h; 1Ch–1Fh → 1Bh–1Eh) |
| Errors | no printer: Cy = 1, 7F34h = 84h |
| Status | tested without a printer: `examples/asm/exs_lprint.asm`. Its only caller is 04:EE9Bh |

### PRTFLUSH — BE05

| | |
|---|---|
| How to call | `CALL 0BE05h` (bank 0, 00:AFFCh) |
| Inputs | LPRINT line buffer 7938h, length 796Bh |
| What it does | length 0: returns. Else copies the buffer to 7F10h, pads to 24 with spaces, PRTLINE, clears the buffer (spaces, 796Bh = 0), 797Dh AND F8h |
| Outputs | **Cy = 0 always**: a printer error is not reported (7F34h keeps 84h) and the buffer is cleared anyway |
| Status | tested without a printer: `examples/asm/exs_lprint.asm` |

### PRTCLRBUF — BE29

| | |
|---|---|
| How to call | `CALL 0BE29h` (bank 0) |
| What it does | empties the LPRINT line buffer without printing it: 24 spaces at 7938h–794Fh, length 796Bh = 0, 797Dh AND F8h (bits 0–2 cleared). PRTFLUSH ends with the same clearing |
| Outputs | B = 0, HL = 796Bh; A and the flags are not meaningful |
| Preserved | C, DE (tested) |
| Status | tested: `examples/asm/exs_prtclr.asm` (the byte after the buffer, 7950h, is untouched) |

### PNPTOGGLE — BE74

The P↔NP key (00:A1E6h): PRTOPEN; then if 7904h bit 6 (PRINT = LPRINT) is set it is cleared, otherwise it is set only if the printer answered (79BDh bit 2); the status symbols are redrawn. Flags are not meaningful. Tested without a printer (bit 6 cleared; then stays clear): `examples/asm/exs_lprint.asm`.

### HDCOPY — BBA4

| | |
|---|---|
| How to call | `CALL 0BBA4h` (far call 0F:C061h) |
| Inputs | A = 0 (SHIFT+0 in WAITK) or 1 (SHIFT+1) |
| What it does | prints the screen as a bit image on a serial dot printer: escape sequences from 0F:C32Dh (`ESC c1`, `ESC P`, `ESC M`, …), CR LF, then the graphics lines, bit-banged on port 18h like PRTBYTE; the busy symbol is shown meanwhile. It only starts if port 60h mode is 0, 78E5h AND 3Eh = 0 (no 11-pin I/O open) and `IN (1Fh)` = 05h; otherwise it returns at once |
| Status | tested raw: with nothing connected it returns at once, Cy = 0, A = 2, nothing sent. The printing itself is read from code |

### PRTINIT — BEAD, LPTSTR — BF25, LPTCRLF — BF1F

Documented and tested in chapter 6.5 (`examples/asm/exf_printer.asm`).

### CSAVE — BD27, CLOAD — BD1B, CLOADV — BD21

| | |
|---|---|
| How to call | far calls 01:EAEDh / 01:E90Bh / 01:E971h |
| Inputs | the caller prepares the 30h-byte header block at 7C80h (type byte, 16-byte name, 0Dh, …); the data area is (79E1h)+1 … (79E3h) |
| What they do | CSAVE: nothing if the area is empty; else writes the header, the data and a trailer (FFh, 00h, (7A6Eh), 00h and the 8 bytes at 7F20h) as Xout tones on port 18h bit 7. CLOAD: reads the header (EC16h), checks free memory (79FCh − 79E1h against the size at 7CC2h; out-of-memory error otherwise), loads. CLOADV: the size must equal (79E3h) − (79E1h), then compares |
| Outputs | Cy = 0; errors Cy = 1, 7F34h. BREAK while waiting for the tape: **Cy = 0** with 7F35h bit 5 set |
| Notes | The only callers are the TEXT CMT menu entries for `*.*` (03:CB98h…), which temporarily point 79E1h / 79E3h at the TXT/BAS file area and name the image `RAM-FILE-BACKUP`: a backup of the RAM disk to tape. They belong to the CMT menu (03:CA38h) that chapter 10 finds unreachable in this ROM |
| Status | tested raw: CSAVE of a 23-byte program ran about 211,000,000 T-states (≈ 26 s at 8 MHz) and returned Cy = 0; CLOAD and CLOADV with BREAK held return Cy = 0, 7F35h = 20h. Tape format read from code |

### TXTCSAVE — BD8D, TXTCLOAD — BD93, TXTCLOADV — BD99 (were BSAVE, BLOAD, BLOADV)

| | |
|---|---|
| How to call | far calls 01:EC5Bh / 01:ED08h / 01:ED04h |
| Inputs | DE = first byte of the TEXT lines ((7973h)+1), HL = last byte (save: (7975h)−1) or load limit ((79E1h)−2), BC = name: 0-terminated, at most 8 file-name characters (ISFNCHR), BC → 00h for no name. A bad name: Cy = 1, 7F34h = 95h |
| What they do | **Not machine code**: TXTCSAVE writes a type-04h header (7C98h = 1), then each TEXT line as ASCII (line number, text, 0Ah). TXTCLOAD (7A6Ch = 0) reads such a file back into the TEXT area and returns the new end in HL; TXTCLOADV (7A6Ch = 1) compares |
| Notes | Called only by the TEXT-mode CMT menu (03:CA8Eh, CAC3h, CB06h), which chapter 10 finds unreachable in this ROM. BASIC's own BSAVE/BLOAD statements are separate handlers |
| Status | read from code (a raw BSAVE run in chapter 6 produced tones; the name check is tested there) |

## 8.4 Line-editor internals

The ROM line editor keeps one logical line in INBUF (7C00h) and draws it over one or more screen rows. Its state (chapter 4.4 and 3.10):

| RAM | Meaning |
|---|---|
| 7913h–791Eh | line-start table: buffer index where each screen row of the line starts; FFh = unused |
| 7920h / 7921h | cursor column / row on the screen; 7922h end-of-text position |
| 7924h / 7925h / 7926h / 7927h | cursor index, end index (the 0Dh), limit (FFh), first editable index |
| 7928h | the row of the line (0 = its first row) that is shown at screen row (792Ch); changes when a long line scrolls |
| 7929h / 792Ah | cursor column / row inside the line (BUF2XY result C / B, stored by EDCURPOS) |
| 792Bh / 792Ch | column / row where the line starts |
| 796Eh bit 0 | program-line editing: continuation rows are indented by 2 (22 usable columns) |
| 79E8h | character under the cursor |
| 7965h | bit 0 key already reported, bit 1 key repeat, bit 2 cursor blink, bit 4 blink on a character |
| 79DAh, 79D9h, 7F35h | main-loop state (bit 1 = program/INPUT running, bit 2 = editing a program line, bit 5 = edit mode) |

Bank rule: the core routines are in bank 0 but call bank-1 and bank-0Dh vectors through C000h; EDKEY's core maps bank 0Dh and then **bank 1**, whatever was mapped before. The entries below differ mainly in the bank they leave mapped.

### INPSTART — BB71

INPROMPT (BE38h, chapter 4.4) with the prompt `<` instead of `>` (00:A963h loads 3Ch and joins INPROMPT). Inputs: 7923h = last printed row. Outputs: 7C00h–7CFFh = 0Dh, editor variables reset, `<` at column 0 of the next row. The TEXT editor uses it. Tested: `examples/asm/exs_edclr.asm`.

### EDCLRLN — BFDC

| | |
|---|---|
| How to call | `CALL 0BFDCh` (bank 0, no bank needed) |
| Inputs | an input line started with INPROMPT / INPSTART |
| What it does | fills 7C00h+(7927h) … 7C00h+(7925h) with 0Dh; cursor 7924h and end 7925h = (7927h); rebuilds the row table; blanks the old text and redraws the cursor. With 7927h = 0 it first prints `?` (the INPUT prompt) at the line start |
| Destroyed | AF, BC, DE, HL |
| Notes | The ROM's CLS key inside INPUT. After INPROMPT the `>` is replaced by `?` |
| Status | tested: `examples/asm/exs_edclr.asm` (HELLO cleared, then AB typed) |

### EDPUTCH — BB86, EDKEY4 — BCB8, KEYB86B3 — BE23

| | |
|---|---|
| How to call | direct CALL; input 7906h = code from EDGETKEY, exactly as EDKEY (BFDFh) |
| Difference | EDKEY (BFDFh) jumps to the core 00:B626h and returns with **bank 1** mapped. EDPUTCH far-calls it (01:B626h): the caller's bank is restored. EDKEY4 maps bank 1, runs it, returns with **bank 4** (for bank-4 callers). KEYB86B3 the same with **bank 3** (no caller in the ROM) |
| Status | tested: `examples/asm/exs_edwrap.asm` (bank 2 mapped before each call: 7900h = 1, 2, 4, 3 afterwards; the four keys reach the line) |

### EDGETKEYD — BE59 (was KANAKEY), KEYB92B3 — BE2F

Both run the EDGETKEY core 00:B490h (chapter 4.4: key with kana/romaji conversion when 7901h bit 2 is set, pending kana in 790Bh/790Ch). EDGETKEYD jumps to it directly (no caller in the ROM): keyword keys call bank-1 FFF7h, so bank 1 must be mapped; use EDGETKEY (BB92h), its far-call version. KEYB92B3 maps bank 1, runs it and returns with bank 3 (used by GETCHRC). Read from code.

### EDREDRAW — BC61

| | |
|---|---|
| How to call | `CALL 0BC61h` (far call 01:D7FDh) |
| Inputs | (7F3Ah) = address of a BASIC line (its number's high byte), D = the screen row of that line |
| What it does | prints the lines that follow it on rows D+1 … 5, one per row: line number, a space (none in TEXT mode, 7902h bit 3), detokenised text, rest of the row blank; after the program end the remaining rows are cleared. Row D is not touched |
| Destroyed | AF, BC, DE, HL, IX, IY; 7C00h, 7D00h |
| Notes | The PRO-mode editor fills the screen below the edited line with it (0D:C0B8h). Usable as a "list from here" routine |
| Status | tested: `examples/asm/exs_listbelow.asm` |

### EDLNENTR — BFD9, EDRST4 — BCBB

Both map bank 1 and run 00:9D59h, then return with bank 3 (BFD9h) or bank 4 (BCBBh): clear 7903h bit 1 (**the mode keys are unlocked**) and redraw the symbols; 79EAh = (7F38h) (start index in the tokenised line); arm key repeat; EDLDISP. So they start editing the tokenised line in 7D00h on the next screen row. EDRST4 is called from 04:E9C4h (STAT); EDLNENTR has no caller. Read from code; a trial run displayed the line and typed characters were appended to it, but the cursor index was not fully understood.

### EDLDISP — BDF6

00:AE3Ah. Next row (7923h)+1 (scrolls at 6); detokenises 7D00h (from index 79EAh) into 7C00h (bank 1 needed), clears 796Eh bit 0, copies the fixed part (7927h bytes), sets 7924h–7927h and the row table, prints the line and the cursor. Read from code. Use INPROMPT + your own text instead.

### EDLREDRAW — BDED

00:AF4Ch. Detokenises 7D00h into 7C00h (bank 1 needed), prints it with PUTSTR at (792Bh / 792Ch) and blanks what is left of the previous, longer line (old end position 7922h). Read from code.

### SETED1 — BDF0

00:94D9h: `7965h = (7965h AND E0h) OR 01h`. Disarms key repeat and the cursor blink (bits 1–4) and sets bit 0, GETKEY's "key already reported" flag, so a key still held is not returned again before it is released. Returns A = the new value. Read from code.

### BUF2XY — BC4F

00:B860h. In: A = index in 7C00h. Out: B = screen row inside the line (from the row table 7913h+), C = column: A − row start, plus (792Bh) on the first row (wrapping at 24), plus 2 on later rows when 796Eh bit 0 is set. Destroys AF, BC, HL. Read from code.

### EDCURPOS — BC55, EDCURON — BC52, EDCUROFF — BC5B, EDCHKEND — BC58

| Entry | What it does (read from code) |
|---|---|
| EDCURPOS BC55 (00:B7BFh) | BUF2XY on (7924h) → 7929h/792Ah; scrolls the edit window (7928h, 792Ch) so the cursor row is on screen, redrawing the line when it scrolls |
| EDCURON BC52 (00:B8E6h) | screen position 7920h from 7929h, 792Ch, 7928h; at the end of the line draws `_` and stores 7922h; inside the line sets 7965h bits 2 and 4 (blinking block); keeps the character under the cursor in 79E8h |
| EDCUROFF BC5B (00:B99Ah) | removes the cursor at 7920h: a space if the old index (7F12h) was the end of the line, else reprints 79E8h (only when 7965h bits 2 and 4 are set) |
| EDCHKEND BC58 (00:B93Ah) | after the line got longer: extends the row table for the rows the text now covers (24 columns, 22 on continuation rows of a program line); with 796Eh bit 0 opens a new screen row |

The bank-0Dh cursor movers (chapter 3.10) are built on these. Use EDKEY instead; call them only when you build your own editor on the ROM's state.

### EDUPDOWN — BB74, EDCTRLKEY — BB7A, EDENTER — BB80

Far calls with bank 1 mapped to 00:B282h, B326h, B391h. They are the main loop's handlers for ↑/↓ (recall the previous / next program line into the edit line through 79E1h/79E3h and 7F3Ah, or move inside a multi-row line), for the left/right and edit-mode keys of a program line (79DAh bits 2/5, then the EDKEY core), and for RETURN (tokenise 7C00h, store a numbered line or execute it; see chapter 4.4). They test and change 79DAh, 79D9h and 7F35h and end in the main loop's expectations. Read from code. **Not for custom code**: they need the interpreter's main-loop state.

### EDSCROLL — BBBC, EDSHOWLN — BBC2

| Entry | What it does (read from code) |
|---|---|
| EDSCROLL BBBC (01:D693h) | A = FFh: move the edit window to the previous program line (PREVLINE on 7F3Ah) and redraw; 01h: to the next line; FEh: another scroll step; any other value clears 7965h bit 1. Used by the TEXT editor (0F:CE08h) |
| EDSHOWLN BBC2 (01:D5D3h) | loads program line (7F3Ah) into the editor: sets 796Eh bit 0, detokenises it with its number into 7C00h, cursor at the end, row table for 22-column continuation rows, 7926h = FFh, 792Bh = 0, prints it |

Not for custom code: they rely on the program-line editor state (7F3Ah, 79DAh bit 5).

## 8.5 Examples

All pass with `python3 tools/runex.py exs`:

| File | Shows |
|---|---|
| exs_contrast.asm | the CONTRAST screen with ↑/↓ and CLS |
| exs_lcd.asm | LCDOFF, LCDINIT/LCDON, setting the contrast directly |
| exs_hwinit.asm | HWINIT restoring hooks and timeouts |
| exs_offkey.asm | KEYTST0 polling the OFF key |
| exs_keyrepeat.asm | KEYREPEAT: GETKEY returns a held key again |
| exs_mode.asm | leaving a program with JP CMODE |
| exs_dir.asm | DIRFIRST / DIRNEXT / DIRPREV over seven DAT files |
| exs_files.asm | FILESMENU: browse and load a BAS file |
| exs_fsavetxt.asm | FSAVETXT: TEXT area to a DAT file, overwrite question, missing file |
| exs_rfinitq.asm | RFINITQ answered N, then Y |
| exs_ioreset.asm | IORESET closing an open output file |
| exs_comeof.asm | COMISOPEN, COMEOF, UARTEOF, SIOPEEKW timeout |
| exs_rdpeek.asm | RDPEEK / RDSKIP and the pointer bug |
| exs_lprint.asm | LPRLINE, PRTLIST, LPRSTR, PRTFLUSH, PNPTOGGLE without a printer |
| exs_prtclr.asm | PRTCLRBUF emptying the LPRINT buffer |
| exs_edclr.asm | INPSTART and EDCLRLN |
| exs_edwrap.asm | the banks left by EDKEY, EDPUTCH, EDKEY4, KEYB86B3 |
| exs_listbelow.asm | EDREDRAW listing the lines below a line |
