# 4. Keyboard, text input, time, sound, power and system

This chapter covers the ROM routines a machine-code program uses to talk to the user and to the
machine: reading keys, converting key codes to characters, reading a whole text line, hex input
and the register display, the 1 s timer and auto power-off, the buzzer, the battery test, power
off, the 11-pin input/output lines, and how machine code is started and left.

All addresses are in bank 0 (8000h–BFFFh) and can be called directly, unless a far call is shown
(`CALL 0BB6Bh / DEFB bank / DEFW addr`, see [chapter 2.4](02-basics.md#24-calling-routines-in-other-banks-far-calls)
and the FAR and FSTUB macros of [macros: far calls](macros.md#far-calls)). The names in the text
(INKEY, GETKEY, HOOK_KEY2A, K_RETURN, CH_BS, V_BEEP, …) are defined in `inc/g850.inc`.

The status of each routine (tested, read from code, …) is explained in [2.6](02-basics.md#26-how-far-each-statement-is-verified). The examples are `examples/asm/exk_*.asm`.

Related entries documented in other chapters:
- the macros WAITCHAR, WAITKEYCODE, WAITRELEASE, INPUTLINE, INPUTNUM ([macros: keyboard input](macros.md#keyboard-input)), SOUND ([macros: sound](macros.md#sound)) and TOBASIC, AUTOSTART ([macros: leaving the program](macros.md#leaving-the-program));
- KEYTST0 (BD36h, is the OFF key down?), MODEKEY (BE2Ch), CONTRAST (BBCEh), HWINIT (BFC1h, which puts RET back into the RAM hooks) and the mode entries: [chapter 7.1](07-system-internals.md#71-modes-and-machine-control);
- BATTCHK2 (BFA6h, the same code as BATTCHK) and PNPTOGGLE (BE74h, the P↔NP key): [chapter 7.3](07-system-internals.md#73-io-streams-printer-and-cassette);
- the line editor's internals (EDPUTCH, EDKEY4, EDGETKEYD, KEYB92B3, EDCLRLN, SETED1, EDUPDOWN, EDCTRLKEY …): [chapter 7.4](07-system-internals.md#74-line-editor-internals); its key actions in bank 0Dh: [chapter 3.10](03-display.md#310-point-and-the-other-vectors-of-banks-0dh-and-0eh);
- KEYHALT (01:FFBB, sleep until a key interrupt): [chapter 10.1](10-other-bank-vectors.md#101-bank-01h-vectors-ffa6fffd); GETCHRU (03:FFAC, menu key input with upper-case letters): [chapter 9.2](09-bank-vectors.md#92-bank-03h-messages-monitor-menus-serial-setup).

## Summary

**[4.2 Reading keys](#42-reading-keys)**

| Address | Name | Purpose | Status |
|---|---|---|---|
| BFB5 | BRKCHK | Is ON/BREAK down? | tested |
| BCC4 | GETCHR | Wait for a key, return a character; lock and mode keys handled | tested |
| BCCA | GETCHRC | Same, through the line-editor key input | tested |
| BCFD | GETKEY | Wait for a key press, key code; auto power-off timeout | tested |
| BE53 | INKEY | Scan the keyboard once, no wait | tested |
| BFFA | KEYSCAN | Raw matrix scan, no debounce | tested |
| BFCD | WAITK | GETKEY plus handling of power-off and pseudo codes | tested |

**[4.3 Key code conversion and lock keys](#43-key-code-conversion-and-lock-keys)**

| Address | Name | Purpose | Status |
|---|---|---|---|
| BD57 | KEY2AS2 | Key code to character, letters ignore CAPS | tested |
| BE56 | KEY2ASC | Key code to character (CAPS, SHIFT, 2ndF aware) | tested |
| BE92 | KEYTBL | Key code to character, fixed table | tested |
| BE5C | LOCKKEY | Toggle 2ndF / CAPS / kana / DRG | tested |
| 78F7/78FA/78FD | RAM hooks | Hook points in INKEY, KEY2ASC, GETKEY | 78FA tested |

**[4.4 Reading a text line](#44-reading-a-text-line)**

| Address | Name | Purpose | Status |
|---|---|---|---|
| BFE2 | CLSPROMPT | Clear screen and start input at row 0 | tested |
| BB80 | EDENTER | ROM RETURN handler (executes BASIC) — not for custom code | read from code |
| BB92 | EDGETKEY | Line editor: get a key | tested |
| BFDF | EDKEY | Line editor: apply a key to the input line | tested |
| BE38 | INPROMPT | Start a line input with '>' prompt | tested |
| BB71 | INPSTART | Like INPROMPT with '<' prompt | tested (chapter 7.4) |

**[4.5 Hex input and register display](#45-hex-input-and-register-display)**

| Address | Name | Purpose | Status |
|---|---|---|---|
| BD09 | AOUT | Edit A as 2 hex digits | tested |
| BD0F | HLOUT | Edit HL as 4 hex digits | tested |
| BD03 | REGOUT | Show all registers, wait for a key (RST 30h) | tested |

**[4.6 Time and auto power-off](#46-time-and-auto-power-off)**

| Address | Name | Purpose | Status |
|---|---|---|---|
| BCDC | KEYREPEAT (was APOSTART) | Arm key auto-repeat for GETKEY (call while the key is held) | tested (chapter 7) |
| BC8B | WAITSEC | Wait B timer ticks, stop on a key | tested (no key) |

**[4.7 Sound](#47-sound)**

| Address | Name | Purpose | Status |
|---|---|---|---|
| 0E:FF9A | BEEP core | Sound: tone, length, count | tested |

**[4.8 Battery and power](#48-battery-and-power)**

| Address | Name | Purpose | Status |
|---|---|---|---|
| BE32 | APOFF (was SYSREINIT) | Auto power-off path | tested (directly and through WAITK) |
| BC6D | BATTCHK | Battery test once, set low-battery flag | tested |
| BC70 | BATTEST | Battery test, Cy = low | tested |
| BC79 | POWEROFF | Power off now | tested (ends in HALT) |
| BCD6 | PWRHALT | Last part of POWEROFF | tested (ends in HALT) |
| BD2D | PWROFF2 | OFF key: power off with resume marker | tested (ends in HALT) |

**[4.9 11-pin input/output lines](#49-11-pin-inputoutput-lines)**

| Address | Name | Purpose | Status |
|---|---|---|---|
| BC97 | PINGET | Read 11-pin inputs | tested |
| BD87 | PINRESET | All 11-pin outputs low | tested |
| BC91 | PINSET | Set 11-pin outputs | tested |

**[4.10 Starting and leaving machine code](#410-starting-and-leaving-machine-code)**

| Address | Name | Purpose | Status |
|---|---|---|---|
| 00:9555 | BASIC `CALL` | How machine code is called from BASIC | tested (typed in RUN mode) |
| BD48 | BASMODE | Leave machine code, go to BASIC | tested (patched rt850) |
| 03:F305 | MON `G` | How the monitor starts machine code | tested (typed in MON) |
| BFF4 | RESTART (was RUN) | Restart entry; may ask MEMORY CLEAR | tested (patched rt850) |

## 4.1 Key codes

The keyboard is a matrix of 10 strobe lines (port 11h bits 0–7, port 12h bits 0–1) read on port
10h. The key code is `strobe × 8 + bit + 1`, so codes run from 01h to 50h. Three keys are outside
the matrix:

- **SHIFT** is read on port 13h bit 0. It does not have a code of its own; it adds **80h** to the
  code of the other key. SHIFT alone gives no key.
- **ON/BREAK** is port 1Fh bit 7 and gives code **51h**.
- Two or more keys down at the same time give **52h**.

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

Codes checked on the emulator (key code in, character or editor code out): 02 Q, 03 W, 04 E,
09 A, 0A S, 0E H, 12 X, 13 C, 15 B, 19 BASIC, 1B CAPS, 1E SPACE, 1F ↓, 20 ↑, 21 ←, 22 →, 28
RETURN, 29 L, 2C 1, 2D 2, 2E 3, 32 O, 33 INS, 3A BS, 49 2ndF, 50 CLS, 51 BREAK, and SHIFT+A = 89h,
SHIFT+SPACE = 9Eh. Tested: `examples/asm/exk_shift.asm`. g850.inc names the codes a program
usually tests: K_OFF, K_Y, K_BASIC, K_TEXT, K_CAPS, K_KANA, K_TAB, K_SPACE, K_DOWN, K_UP, K_LEFT,
K_RIGHT, K_ANS, K_0, K_1, K_RETURN, K_INS, K_BS, K_2NDF, K_CLS, K_BREAK, K_MULTI (52h), K_SHIFT
(80h) and K_APO (7Eh).

**Pseudo codes from GETKEY** (read from code; 7Eh tested):

| Code | Meaning | What WAITK/GETCHR do |
|---|---|---|
| 7Eh | auto power-off timeout expired | power off (BE32) unless 78F0h bit 1 is set |
| 7Dh | key pressed while the battery is dead (port 1Dh bit 0) | return 01h (as the OFF key) |
| 7Fh | BREAK pressed while the battery is dead | return 01h |
| 7Ch | internal tick event (7965h bit 3 mode, increments the BCD counter 7A9Ch–7A9Dh) | redraw, wait again |

**Character table.** KEY2ASC uses 6 bytes per key code at 8AC5h: three pairs
`(char, extra)` for the plain key, SHIFT or 2ndF, and CAPS. When `char` is FEh the key is a BASIC
keyword and `extra` is its token (for example SHIFT+Z gives FEh 61h = INPUT). Letter keys give
lower case without CAPS, upper case with CAPS (the state after boot), and a symbol with SHIFT/2ndF
(SHIFT+A = `[`, 2ndF+Q = `!`). Special keys give control codes:

| Key | Plain | SHIFT/2ndF | Key | Plain | SHIFT/2ndF |
|---|---|---|---|---|---|
| OFF (01) | 06h | 06h | ON/BREAK (51) | 05h | 05h |
| BASIC (19) | 01h | F0h (ASMBL) | TEXT (1A) | 02h | 03h (C) |
| ANS (23) | 15h | F2h (contrast) | MDF (48) | FEh 80h | 04h (STAT) |
| CAPS (1B) | 14h | 14h | kana (1C) | 11h | 11h |
| 2ndF (49) | 10h | 10h | . (25) | 2Eh | 13h (DRG) |
| RETURN (28) | 0Dh | 07h (P↔NP) | TAB (1D) | 0Ah | 0Ah |
| BS (3A) | 08h | 08h | INS (33) | 12h | 09h |
| CLS (50) | 0Ch | 0Bh | ←/→/↑/↓ | 1Dh/1Ch/1Eh/1Fh | same |

Tested with KEY2ASC for every key in this table except TEXT, kana with SHIFT, and the arrows other
than ← (`examples/asm/exk_ctrlkeys.asm`). g850.inc names the character codes CH_BASIC, CH_TEXT,
CH_BREAK, CH_OFF, CH_BS, CH_TAB, CH_CLS, CH_RETURN, CH_INS, CH_RIGHT, CH_LEFT, CH_UP, CH_DOWN and
CH_KEYWORD (FEh).

The lock state is in **7901h** (LOCKFLAGS): bit 1 CAPS, bit 2 kana, bit 3 small kana, bit 4 2ndF
(bit 0 is the BUSY symbol). 7903h (SYSFLAGS) bit 1 locks the mode keys (see GETCHR), bit 0 is the
low-battery flag, bits 4–6 the angle mode.

## 4.2 Reading keys

### INKEY — BE53

| | |
|---|---|
| How to call | `CALL 0BE53h` |
| Inputs | none |
| Outputs | A = key code, Cy = 1 if a key is down; A = 0, Cy = 0 if none |
| Preserved | C, DE, HL, IX, IY (tested). B is set to the key code when a key is down (tested; read from code: it can also change when the two scans disagree) |
| Destroyed | AF, BC' DE' HL' (tested) |
| RAM used | 78F0h (bit 3 cleared; bits 4/5 select serial key echo / serial key input) |
| Notes | Never waits. Scans twice (KEYSCAN) and only reports a key if both scans agree. Reports a key for as long as it is held, so poll it until Cy = 0 to wait for the release. |

Example: `examples/asm/exk_inkey.asm`, `examples/asm/exk_keyscan.asm`

### KEYSCAN — BFFA

| | |
|---|---|
| How to call | `CALL 0BFFAh` |
| Outputs | A = key code (+80h with SHIFT), Cy = 1; or A = 0, Cy = 0 (tested) |
| Preserved | BC, DE, HL, IX, IY (tested); uses the alternate register set |
| Notes | One raw scan, no debounce. ON/BREAK gives 51h (tested; 52h if another key is also down, read from code). Prefer INKEY. |
| Example | `examples/asm/exk_keyscan.asm` (no key, then SHIFT+A held: 89h; BC, DE, HL kept) |

### GETKEY — BCFD

| | |
|---|---|
| How to call | `CALL 0BCFDh` |
| Outputs | A = key code (+80h with SHIFT), or a pseudo code 7Ch–7Fh (see 4.1) |
| Preserved | BC, DE, HL, IX, IY (tested) |
| Destroyed | AF, BC' DE' HL' |
| RAM used | 78F3h, 78F4h–78F5h (auto-off timeout), 7965h (state), 7966h (last key), 797Eh (repeat counter), 7798h |
| Notes | Waits with HALT between scans, so the CPU sleeps. Calls the RAM hook 78FDh first. Returns as soon as the key goes down; while the key is held it does not return again unless auto-repeat is armed (BCDC). Blinks the cursor if 7965h bit 2 is set. Returns 7Eh when the auto power-off timeout runs out: unlike WAITK it does not power off. |

Example: `examples/asm/exk_inkey.asm`, `examples/asm/exk_apo.asm`

### WAITK — BFCD

| | |
|---|---|
| How to call | `CALL 0BFCDh` |
| Outputs | A = key code 01h–51h (+80h with SHIFT) |
| Preserved | BC, DE, HL, IX, IY (tested) |
| Notes | Loops on GETKEY. 7Eh powers the machine off through APOFF (BE32h) (auto power-off, tested with rt850 commands: 78F4h = 3 and the timer on, WAITK ends in the HALT loop at 8E76h with 7F20h–7F27h = A5h; with 78F0h bit 1 set it keeps waiting and returns the next key). 7Dh/7Fh return 01h. 52h–7Bh are ignored. SHIFT+0 (A4h) and SHIFT+1 (ACh) call HDCOPY (BBA4h) and wait again (read from code). |

### GETCHR — BCC4

| | |
|---|---|
| How to call | `CALL 0BCC4h` (far call 03:C468 inside) |
| Outputs | A = character from KEY2ASC; if A = FEh, B = keyword token |
| Destroyed | AF, BC, HL, BC' DE' HL' (tested); DE, IX, IY kept |
| Notes | WAITK + KEY2ASC, then clears 2ndF. 2ndF, CAPS and DRG are applied (LOCKKEY + symbol redraw) and GETCHR waits again; kana (11h) is ignored (GETCHR waits again without toggling it). P↔NP (07h) toggles the printer mode (PNPTOGGLE, BE74h) and waits again. **Mode keys leave your program**: BASIC (01h), TEXT (02h), C (03h), STAT (04h), ASMBL (F0h), BASE-N (F1h) and contrast (F2h) jump to that mode and never return — unless 7903h bit 1 is set, then they are ignored. OFF (06h) jumps to PWROFF2: the machine powers off and restarts in BASIC at power-on, so your program does not continue (read from code). TAB (0Ah) returns 20h (space) and stores it in 7906h. |

Example: `examples/asm/exk_getchr.asm`, `examples/asm/ex_waitkey.asm`

### GETCHRC — BCCA

| | |
|---|---|
| How to call | `CALL 0BCCAh` |
| Outputs | A = character |
| Destroyed | AF, BC, HL (tested); DE, IX, IY kept (tested) |
| Notes | Far call 03:C44E. Gets the key through the line-editor key input (BE2Fh → B490h), then the same mode-key handling as GETCHR. CAPS and 2ndF work (tested: CAPS, A → `a`; 2ndF, Q → `!`; ← → 1Dh). |
| Example | `examples/asm/exk_getchrc.asm` |

### BRKCHK — BFB5

| | |
|---|---|
| How to call | `CALL 0BFB5h` |
| Outputs | NZ if ON/BREAK is down (A bit 7 = 1), Z if not |
| Preserved | everything except AF (tested) |
| Notes | Reads port 1Fh bit 7; if set, waits about 8,000 T-states (≈ 1 ms) and reads again. Does not wait for a key. Use it in long loops to let the user stop the program. |

Example: `examples/asm/exk_brkchk.asm`

## 4.3 Key code conversion and lock keys

### KEY2ASC — BE56

| | |
|---|---|
| How to call | `CALL 0BE56h` |
| Inputs | A = key code (+80h for SHIFT); lock flags in 7901h |
| Outputs | A = character; for keyword keys A = FEh and B = token. Codes ≥ 53h give A = 0, Cy = 0 |
| Destroyed | AF, BC (tested); DE, HL kept |
| RAM used | 7901h, 78F0h bit 3 (set = return the key code unchanged, tested), hook 78FAh, 7932h bit 7 (kana keys) |
| Notes | Column choice: SHIFT bit or 2ndF lock → column 2; else CAPS → column 3; else column 1. Calls the RAM hook 78FAh with A = key code before converting. |

Example: `examples/asm/exk_key2asc.asm`, `examples/asm/exk_ctrlkeys.asm` (the special keys)

### KEY2AS2 — BD57

Like KEY2ASC, but keys with codes below 18h or 29h–3Fh (all the letter keys; the digits and
symbols in these ranges give the same character either way) ignore the CAPS and kana locks: letters
always give upper case. For those keys only the SHIFT bit selects the symbol column; the 2ndF lock
is ignored (read from code). Other keys convert as in KEY2ASC. Destroys AF, BC. Tested: 09h with
CAPS off → `A`. Example: `examples/asm/exk_key2asc.asm`

### KEYTBL — BE92

Plain table lookup at 8CE7h: upper-case letters and digits, no SHIFT, no locks; SHIFT bit ignored;
codes ≥ 53h → 0. Only AF changes (tested). Example: `examples/asm/exk_key2asc.asm`

### LOCKKEY — BE5C

| | |
|---|---|
| How to call | `CALL 0BE5Ch` |
| Inputs | A = 10h (2ndF), 11h (kana), 12h or 14h (CAPS; small kana if kana is on), 13h (DRG) |
| Outputs | 7901h bit toggled, or angle mode in 7903h cycled DEG → RAD → GRAD → DEG |
| Destroyed | AF, B, HL (tested; with A = 13h only AF) |
| Notes | Does not redraw the status symbols: call SYMREDRAW (BFE8h) afterwards. Tested: 13h turns DEG (60h) into RAD (10h); 12h with kana on toggles small kana. |

Example: `examples/asm/exk_lineinput.asm`

### RAM hooks 78F7h, 78FAh, 78FDh

At cold start the ROM writes RET (C9h) to these three addresses (code at bank 0 882Fh, the start of HWINIT
BFC1h, which you can call to do it again). Replace the RET by `JP yourcode` to hook in. g850.inc names them HOOK_GETKEY
(78FDh), HOOK_KEY2A (78FAh) and HOOK_INKEY (78F7h).

| Hook | Called from | Entry | Your code must |
|---|---|---|---|
| 78FDh | start of GETKEY (every call) | nothing | keep BC, DE, HL; return with RET |
| 78FAh | KEY2ASC / KEY2AS2, before the table lookup | A = key code | return the code to convert in A; keep DE, HL |
| 78F7h | INKEY, when 78F0h bit 5 (key input from the serial line) is set and no key is down | — (JP, not CALL) | return like INKEY (A, Cy) |

Status: 78FAh tested (`examples/asm/exk_keyhook.asm` remaps A to S); 78FDh and 78F7h read from code.
Put the RET back before you return to BASIC: the hooks stay active in every mode.

## 4.4 Reading a text line

BASIC `INPUT` (handler at 01:CE85h) cannot be reused: it prepares the prompt in 7C00h, sets
flags (7F35h, 7F36h bit 1, 79DAh) and returns to the ROM's main loop (00:9668h), which edits the
line; when RETURN is pressed the interpreter re-enters the INPUT handler to parse it. It is also
refused in direct mode (ERROR 12). This applies to the keyboard form only: the file form
`INPUT #n,a$,b$` (far call 01:FFDCh, V_INPUTST) and `LNINPUT #n,a$` (01:FF0Eh) work from custom
code; see chapter 10.1 and `ex1_lninput.asm`.

The line editor underneath can be used directly. This sequence reads a line, with the normal
cursor, insert, delete and BS behaviour, into the buffer at 7C00h (tested):

```
        ld   a,row-1 / ld (7923h),a   ; optional: choose the row (FFh = row 0)
        call INPROMPT                 ; clear 7C00h, print '>' prompt
getk:   call EDGETKEY                 ; A = character or control code
        cp   0Dh                      ; RETURN: done, text in 7C00h ends with 0Dh
        jr   z,done
        ...  10h,11h,13h,14h -> call LOCKKEY / call SYMREDRAW / jr getk
        ...  1Eh,1Fh (up/down) -> ignore
        call EDKEY                    ; everything else
        jr   getk
```

Example: `examples/asm/exk_lineinput.asm`

### INPROMPT — BE38

| | |
|---|---|
| How to call | `CALL 0BE38h` |
| Inputs | 7923h = last printed row (FFh = none); the input line goes to the next row. If that would be row 6 (below the screen), the screen scrolls and row 5 is used (tested with 7923h = 5) |
| Outputs | 7C00h–7CFFh = 0Dh; 7913h–7929h, 792Bh reset; '>' at column 0 |
| Destroyed | AF, BC, DE, HL; IX, IY kept (tested) |
| Notes | The prompt is replaced by the first character typed (RUN-mode behaviour, tested). INPSTART (BB71h) is the same with '<'. CLSPROMPT (BFE2h) clears the screen first and starts at row 0 (tested). |

### EDGETKEY — BB92

| | |
|---|---|
| How to call | `CALL 0BB92h` (maps bank 1, runs B490h) |
| Outputs | A = character or control code, also stored in 7906h (7907h = token for keyword keys) |
| Destroyed | AF, BC, HL, BC' DE' HL' (tested); DE, IX, IY kept |
| Notes | Waits for a key. Uses CAPS/kana/2ndF and clears 2ndF after a key. Lock keys are returned (10h, 11h, 13h, 14h), not applied. Codes: 0Dh RETURN, 08h BS, 12h INS, 1Ch →, 1Dh ←, 1Eh ↑, 1Fh ↓, 0Ch CLS. Mode keys (BASIC, TEXT) are returned as codes and had no effect in our loop. |

### EDKEY — BFDF

| | |
|---|---|
| How to call | `CALL 0BFDFh` |
| Inputs | 7906h (EDKEYCHR) = code from EDGETKEY, 7907h = keyword token or 0 (A is not used) |
| Outputs | buffer 7C00h and screen updated; cursor position in 7920h/7921h, buffer index 7924h (EDCURIX) |
| Destroyed | AF, BC, DE, HL; IX, IY kept (tested: typing `A` into an empty line returned BC = 0006h, DE = HL = 0001h) |
| Notes | Printable codes overwrite the character at the cursor; after INS (12h) they are inserted (tested). BS deletes the character left of the cursor (2ndF+BS does the same, tested); ← → move. ↑ cleared the line in our test (the editor recalls program lines); CLS (0Ch) and mode keys had no effect. The line can wrap over several rows (up to 255 characters). The cursor `_` stays on screen after RETURN. |

### EDENTER — BB80

The ROM's RETURN handler (01:B391h): it tokenises the line in 7C00h and stores or executes it as
BASIC. Not useful for custom input. Read from code.

## 4.5 Hex input and register display

### AOUT — BD09 / HLOUT — BD0F

| | |
|---|---|
| How to call | `CALL 0BD09h` / `CALL 0BD0Fh` (far call 03:F4A8 / 03:F4B7) |
| Inputs | A (AOUT) or HL (HLOUT) = start value |
| Outputs | A or HL = value typed |
| Preserved | BC, DE, IX, IY, and HL for AOUT (tested); HLOUT destroys AF |
| Notes | Clears the whole screen, shows `A=xx` or `HL=xxxx` on row 0 and lets the user type, monitor style. RETURN alone keeps the old value. The first digit starts a new value; extra digits replace the last one (tested with rt850 keys: "1 2 3" gives 13h, "1 2 3 4 5" in HLOUT gives 1235h). Sets 7921h = 5 on exit (tested). BREAK not tested. |

Example: `examples/asm/exk_hexin.asm`

### REGOUT — BD03 (RST 30h)

| | |
|---|---|
| How to call | `RST 30h` (one byte) or `CALL 0BD03h` |
| Outputs | screen rows 0–3: `PC=nnnn  AF=aa ff`, `SP=nnnn  BC=bb cc`, `IX=nnnn  DE=dd ee`, `IY=nnnn  HL=hh ll` |
| Preserved | all registers (tested) |
| Notes | PC is the return address; SP is the caller's SP, i.e. its value before the `RST 30h` / `CALL` (tested: a direct call with SP = 7FF2h shows `SP=7FF4`). Waits for a key, then returns. Overwrites the screen. A handy breakpoint. |

Example: `examples/asm/exk_regout.asm`

## 4.6 Time and auto power-off

The ROM's time base is port 14h (P_TIMER) bit 0: it goes to 1 at every timer tick and is cleared by
`OUT (14h),A`. The ROM has no clock or calendar. The ROM treats one tick as one second (WAITSEC). In rt850 a tick is 4,000,000
T-states (0.5 s at 8 MHz); the real period was not measured.

### WAITSEC — BC8B

| | |
|---|---|
| How to call | `CALL 0BC8Bh` (far call 03:C509) |
| Inputs | B = number of ticks |
| Outputs | B = 0 if the full time elapsed; B > 0 if a key ended the wait |
| Destroyed | AF, B, BC' DE' HL'; C, DE, HL, IX, IY kept (tested) |
| Notes | First waits until no key is down. **Cy = 1 in both cases** (tested: normal end gives Cy = 1), so test B, not Cy. Busy loop, no HALT. The key abort is tested in `examples/asm/exk_waitabort.asm`: B comes back non-zero. |

Example: `examples/asm/ex_waitsec.asm`

### Auto power-off

GETKEY reloads a counter from **78F4h–78F5h** (cold-start value 069Eh = 1694 ticks) at every
call and decrements it on every tick while it waits. At zero it returns 7Eh; WAITK and GETCHR then
power off through BE32h (fill 7F20h–7F27h with A5h, reset I/O, POWEROFF). Setting 78F0h bit 1
disables that power-off in WAITK. A program that waits with GETKEY can therefore choose its own
timeout or ignore 7Eh. Tested: with 78F4h = 3, GETKEY returns 7Eh after 3 ticks.

Other settings written at cold start (bank 0 883Ah): 78F1h = 50h (key-repeat delay, KEYRPTDLY in
g850.inc), 78F2h = 08h (repeat interval, KEYRPTINT), 78F3h = 0Ah.

Example: `examples/asm/exk_apo.asm`

### KEYREPEAT — BCDC (named APOSTART before)

Tested (chapter 7, `exs_keyrepeat.asm`, and with rt850 commands). If 7965h (KEYSTATE) bit 1 is clear, loads 797Eh (KEYRPTCNT) from 78F1h and sets 7965h bit 1 and returns
A = 0, HL destroyed; if it is already armed it returns NZ with A unchanged. Call it while the key is still held. Bit 1 makes GETKEY repeat a held key: first after 78F1h loops, then
every 78F2h loops. It has nothing to do with auto power-off. Several ROM paths clear 7965h bits 1–4.

## 4.7 Sound

### BEEP core — far call 0E:FF9A (→ D0EAh)

The BASIC `BEEP n[,tone[,length]]` statement (bank 0Eh D07Dh, reached through 0E:FF97h, V_BEEPST)
parses its parameters (defaults: tone 7, length 1400) and calls this routine (V_BEEP). It has no IOCS
entry. The SOUND macro ([macros: sound](macros.md#sound)) wraps it.

| | |
|---|---|
| How to call | `beep: CALL 0BB6Bh / DEFB 0Eh / DEFW 0FF9Ah`, then `CALL beep` |
| Inputs | A = tone 0–255 (0 = highest); BC = number of tone cycles per beep; DE = number of beeps |
| Outputs | None. ON/BREAK stops it early, but Cy is always 0 on return: the inner loop sets Cy on BREAK, and the exit path at D107h clears it (`AND 3Fh` while turning the buzzer off). BREAK is still down then: read port 1Fh bit 7 (tested on rt850; pkforth's `SOUND` does this) |
| Preserved | BC, DE, HL (tested); A destroyed |
| Notes | Toggles port 18h bits 6–7 (C0h on, 00h off) in a timed loop with interrupts as they are. One cycle lasts about 1017 + 136·A T-states (measured on rt850 with 1000 cycles: tone 0 = 1017, tone 7 = 1969, tone 255 ≈ 35,680). Between beeps there is a pause of about 750,000 T-states (≈ 0.1 s), with BREAK checks; there is none after the last beep. DE = 0 or BC = 0 gives no sound (tested; BC = 0 with DE = 2 still waits one pause). |

Example: `examples/asm/exk_beep.asm` (2 beeps of 100 cycles: rt850 counts 199 rising edges, because
the line is left high during the pause).

## 4.8 Battery and power

### BATTEST — BC70

| | |
|---|---|
| How to call | `CALL 0BC70h` |
| Inputs | A = settle delay (the ROM uses 0Fh) |
| Outputs | Cy = 1 if the battery is low |
| Preserved | BC, DE, HL, IX, IY (tested). A is destroyed (03h on return, tested) |
| Notes | OUT 1Eh,1 (test load on), delay, read port 1Dh bit 0, OUT 1Eh,3. rt850 always reports a good battery. |

### BATTCHK — BC6D

Runs BATTEST with A = 0Fh only if the low-battery flag 7903h bit 0 is still clear; if the battery
is low it sets that bit and redraws the status symbols. AF preserved (tested). Example:
`examples/asm/exk_battery.asm`

### POWEROFF — BC79, PWROFF2 — BD2D, BE32, PWRHALT — BCD6

| Routine | What it does | Status |
|---|---|---|
| BC79 POWEROFF | LCD off (BC4Ch), serial off (BB2Fh), OUT 1Eh=2, 17h=0Fh, 70h=2, DI, 18h=0, 11h=0, 12h=40h, then a HALT loop clearing port 1Ch | tested: ends in HALT at 8E76h (rt850 command; also inside the two examples below) |
| BD2D PWROFF2 | OFF key: fill 7F20h–7F27h with A5h, 7F20h = 5Ah, IORESET (BD51h), PINRESET, POWEROFF | tested: HALT, marker 5A A5 A5 … (`exk_pwroff2.asm`) |
| BE32 APOFF | auto power-off: same, but 7F20h stays A5h | tested directly (`exk_apoff.asm`) and through WAITK |
| BCD6 PWRHALT | POWEROFF from the port writes onward (no LCD/serial shutdown) | tested: ends in HALT at 8E76h after 159 T-states (rt850 command) |

None of them returns. Power-on restarts through 0000h → BFF4h (see 4.10). Note that the marker
lives in the math register Z (7F20h). Wake-up is not emulated.

## 4.9 11-pin input/output lines

### PINSET — BC91

| | |
|---|---|
| How to call | `CALL 0BC91h` (far call 02:FB8C) |
| Inputs | A bit 2 → port 18h bit 0, A bit 1 → bit 1, A bit 0 → bit 7 |
| Preserved | everything except AF (tested) |
| Notes | Other bits of port 18h are kept. Port 18h bit 7 is also one of the buzzer bits. Tested: A = 07h gives port 18h = 83h. |

### PINGET — BC97

| | |
|---|---|
| How to call | `CALL 0BC97h` (far call 02:FB63) |
| Outputs | A bit 2 = port 1Fh bit 2, A bit 1 = 1Fh bit 0, A bit 0 = 1Fh bit 1 |
| Preserved | everything except AF (tested) |
| Notes | Sets port 15h bit 7 (input enable), waits, reads, then restores port 15h. Returns 0 in rt850 (nothing connected). |

### PINRESET — BD87

Port 15h &= 40h, port 18h &= 7Ch: all outputs low, input off. Tested.
Example for all three: `examples/asm/exk_pins.asm`

## 4.10 Starting and leaving machine code

### BASIC `CALL [#bank,]address` (handler 00:9555h)

Tested by typing `CALL 256` in RUN mode with a register-dump routine at 0100h.

| | |
|---|---|
| Bank | Without `#`, bank 1 (the BASIC bank) stays at C000h. `#n,` evaluates n (1–17 decimal, i.e. 01h–11h; 0 or 18 and above give an error) and maps bank n at C000h before the jump. |
| Registers on entry | HL = DE = address, A = bank number, BC = 0, IX = 7D04h, IY = 7C08h, SP = 7FF8h (one return address on the stack). Only HL is meant to be relied on. |
| Return | `RET`. The ROM maps bank 1 again, reloads IX from 79B5h–79B6h (where it saved the BASIC text pointer) and clears Cy, so errors cannot be reported. |
| Must preserve | SP (return with the same stack), and do not overwrite 79B5h–79B6h. AF, BC, DE, HL, IX, IY and the alternate registers may be destroyed (tested: a routine that zeroes all of them returns cleanly and the next command runs). |

### MON `G address` (bank 3 F305h)

| | |
|---|---|
| Registers on entry | HL = address, BC = 0, DE = 0, A = 0, IX = 7C05h, IY = 7C03h, SP = 7FF6h; bank 3 (monitor) at C000h (tested) |
| Return | `RET` goes to 03:F314h, which removes the breakpoints set by the monitor (BCD0h with A = F0h before, F1h after) and returns to the monitor prompt. |

### Leaving without RET

| Target | Result | Status |
|---|---|---|
| `RET` | back to BASIC CALL / MON G / the caller | tested |
| `JP 0BD48h` (BASMODE) | enters BASIC: clears the screen, shows `RUN MODE` and the `>` prompt (it always sets 7902h = 40h, even from PRO mode; `ex1_tobasic.asm`); resets SP. The safe exit. | tested (`exm_exit.asm`, runex `@jump`) |
| `JP 0BFF4h` or `JP 0` / `RST 0` | the restart entry: if 7F20h–7F27h hold a power-off marker (5Ah or A5h followed by A5h) it warm-starts into RUN mode; otherwise it shows **MEMORY CLEAR O.K.? (Y/N)** — a cold start that erases everything if the user answers Y. Do not use it to exit. | tested with patched rt850 |
| BC7F CASLMODE, BC9D CMODE, BCA3 BASEN, BCAC ASMMENU, BCBE STAT | enter that mode; never return. BASEN replaces the BASIC program with the built-in BASE-N program | tested (chapter 7.1) |
| BBCE CONTRAST, BE2C MODEKEY | contrast adjustment screen; act on a mode character (A = 01h toggles RUN/PRO and returns, other codes never return) | tested (chapter 7) |

## Harness notes

- SHIFT (port 13h) and ON/BREAK (port 1Fh bit 7 plus the ON interrupt) are emulated: queue a key code + 80h for SHIFT, and 100 for BREAK (`examples/asm/exk_shift.asm`).
- Queued keys are normally pressed while the CPU waits in HALT. For code that polls in a busy loop, add `; @setup keybusy N` to press them after N T-states without a HALT (`examples/asm/exk_waitabort.asm`).
- **Mode exits** (BD48h, BFF4h, …) reset SP above the call sentinel. Test them with the `@jump` directive, which starts the program without a return address (`exm_exit.asm`).
- BASIC `CALL`, MON `G` and BEEP were traced by typing the commands in RUN mode on a scratch rt850 that logs executed addresses and port 18h writes.
