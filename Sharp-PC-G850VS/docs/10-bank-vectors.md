# 10. Vector tables of banks 01h, 03h and 0Fh

Like banks 0Dh, 0Eh and 13h (chapters 3.10 and 5.5), banks 01h, 03h and 0Fh end with a run of `JP nnnn` instructions. These vectors are the stable entry points into the bank. Many of them are already reached through IOCS far-call stubs and are documented in earlier chapters under their IOCS names. This chapter covers the rest:
- **Bank 01h** (BASIC): the program-line tokeniser and the lister pieces, the line-editor row table, the RUN-mode calculator keys, and the OPEN, CLOSE and NEW statements (10.1).
- **Bank 03h**: a menu key reader, file error messages, clearing the TEXT area, the file browsers, the TEXT-editor menu actions, and the mode entries and the MON statement (10.2).
- **Bank 0Fh** (text editor): the USING, LCOPY, SPOUT, SPINP and HDCOPY statements, the TEXT and RAM-file menus, two file helpers, and the editor's search-and-replace hooks (10.3).

Section 10.4 gives the complete tables. All addresses are hex.
- **Tested** means the routine was run on the emulator with the example named.
- **Read from code** means the description comes from the disassembly only.

Every vector must be far-called, with `FAR v` or an `FSTUB v` stub (chapter 2.7). Vector v = bank × 10000h + address. The `V_xxx` names are defined in `g850.inc`.

## How to call a vector

A **vector** is a 3-byte `JP nnnn` instruction at a fixed address near the top of a ROM bank. The **target** is the routine the `JP` goes to, in the same bank. Call the vector, not the target: the vector is the entry point the ROM's own code uses.

Only one bank at a time is mapped at C000h–FFFFh. Your program usually runs with bank 01h there (the BASIC state). A plain `CALL FFF4h` therefore runs the vector FFF4h of whichever bank is mapped, which is not the one you meant. Use the far-call trampoline FARCALL (93CBh):
- `CALL FARCALL / DEFB bank / DEFW vector` saves the current bank (the copy in 7900h) on the stack, maps the new bank, and calls the vector;
- when the routine returns, it maps the previous bank again and returns to your code;
- A, flags, BC, DE, HL, IX and IY pass both ways.

The macros in `g850mac.inc` write this for you (chapter 2.7):
- `FAR v` puts an inline far call in your code (11 bytes);
- `label: FSTUB v` makes a stub. Each `CALL label` then costs 3 bytes.

Statement handlers take their argument as text: IX = the byte before the text, which ends with 0Dh. They return Cy = 1 on error, with the code in ERRCODE (7F34h). This program runs `USING "##.##^"`, then `USING "###.##"` through a stub:

```asm
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      ix, fmt - 1     ; IX = the byte before the argument text
        FAR     V_USINGST       ; USING statement (vector 0F:FFF4)
        ret     c               ; Cy = 1: the error code is in ERRCODE (7F34h)
                                ; 79F8h-79FBh = 08 02 03 00
        ld      ix, fmt2 - 1
        call    using           ; the same vector through a stub
        ret                     ; 79F8h-79FAh = 00 03 03

using:  FSTUB   V_USINGST       ; CALL FARCALL / DEFB 0Fh / DEFW 0FFF4h

fmt:    defb    '"', "##.##^", '"', 0Dh
fmt2:   defb    '"', "###.##", '"', 0Dh
```

Tested on rt850 (the results in the comments were checked). `examples/asm/exv_tusing.asm` is the full example. The GSTMT macro (chapter 7) sets IX and makes the far call in one line: `GSTMT V_USINGST, "\"###.##\""`.

## How the callers were found

The "Caller" rows name the ROM code that uses each vector. There are three kinds of caller:
- **Far-call stubs** (`CALL BB6Bh/BB3Bh/BC85h/93CBh` + bank + address) in all banks. Bank 0Fh calls bank 03h through stubs at 0F:D775h–D7CFh. Bank 03h calls bank 0Fh through 03:FF46h and 03:FF4Ch.
- **The statement table** at 00:B039h + 3·token. The first byte holds the bank in **bits 0–5**. Bit 7 means the statement is allowed in a program, bit 6 that it is allowed in direct mode (00:A33Fh–A36Fh, A5A4h). So AUTO (flags 53h) is in bank 13h, not 03h.
- **Direct `CALL FFxxh` from bank 0.** Bank 0 maps a bank itself (94A1h bank 1, 94ACh 2, 94B1h 3, 94B6h 4, 94BBh 5, 94C0h 7, 94C5h 8, 94CAh 0Dh, 94CFh 0Eh, 94D4h 0Fh; each stores A in 7900h and calls BAB2h), then calls the vector directly.

## Summary

| Vector | Name | Meaning | Status |
|---|---|---|---|
| 01:FF34 | TOKLINE | tokenise program-line text (same output as TOKENIZE) | tested |
| 01:FF46 | OPENST | OPEN statement | tested (E:) |
| 01:FF49 | CLOSEST | CLOSE statement | tested |
| 01:FF67–FF82 | CALCxxx | RUN-mode calculator keys (sign, F↔E, R·CM, M+, M−, DIGIT, CONST); no `V_` names | read from code |
| 01:FF70 | MEMCLR | clear memory M | tested |
| 01:FF85 | CONSTCLR | clear the CONST constant | tested |
| 01:FF88 | LNUM2ASC | binary line number → decimal text | tested |
| 01:FF91 | EDROWTAB | build the editor row-start table 7913h | tested |
| 01:FF94 | EDCURROW | cursor index → row and column | tested |
| 01:FF97 | DETOKBODY | list a tokenised line body | tested |
| 01:FFA3 | NEWST | NEW statement | tested |
| 03:FF9A | TXTCLR | empty the TEXT area without asking | tested |
| 03:FFAC | GETCHRU | key input, letters always upper case | tested |
| 03:FFAF | FERRMSG | file/I-O error message, wait for CLS | tested |
| 03:FFC4 / FFEE | FILEBROWSE / FILESLIST | file list browser (view or LOAD) | tested |
| 03:FFDC | FSAVEMENU | File > Save (TEXT mode) | tested |
| 03:FF9D–FFA9, FFC7–FFD0, FFF7–FFFD | menus | TEXT-editor menu actions | read from code |
| 03:FFB2, FFE2, FFE5, FFE8 | mode entries | contrast, TEXT, CASL, STAT | read from code |
| 03:FFEB | MONST | MON statement | read from code |
| 0F:FFCD | DATEMPTY | Z if the selected file is an empty DAT file | tested |
| 0F:FFD0 | FSIZESTR | file data size as text | tested |
| 0F:FFD3 | RFILEMENU | RAM data file menu | tested |
| 0F:FFD6 | TEXTMENU | TEXT editor main menu | tested |
| 0F:FFD9 / FFDC | SPOUTST / SPINPST | SPOUT / SPINP statements | tested / error paths tested |
| 0F:FFDF | LCOPYST | LCOPY statement | tested |
| 0F:FFE2–FFEB | TXxxx | TEXT-editor search and replace | read from code |
| 0F:FFEE | HDCOPYST | HDCOPY statement | tested (no printer) |
| 0F:FFF4 | USINGST | USING statement | tested |

## 10.1 Bank 01h (BASIC)

Bank 01h holds the BASIC editor, the tokeniser and lister, the RUN-mode calculator, cassette and printer code and most file statements. Its JP table at FF34h–FFA5h is used in three ways:
- through IOCS far-call stubs (CLOAD, LPRSTR, IORESET, LISTLINE, …: chapter 6);
- through the statement table (OPEN, CLOSE, NEW);
- by **direct `CALL FFxxh` from bank 0** while bank 01h is mapped (the normal state in BASIC). This is how the interpreter reaches the calculator keys, the row table and the lister pieces.

**Tokeniser and lister pieces**

### TOKLINE — 01:FF34 (D904h): tokenise the text of a program line

| | |
|---|---|
| How to call | far call 01:FF34 |
| Inputs | IX = source − 1 (ASCII, ends with 0Dh); IY = output − 1. The output must not cross a 256-byte page (the output index is E) |
| Outputs | Tokenised text ending with 0Dh, exactly as TOKENIZE (BEE3h) makes it: keywords `FEh xx`, `GOTO 10` + `:`/end → `FE 2B 1F 00 0A`, leading spaces kept. IX on the last source character, IY on the 0Dh |
| Errors | Cy = 1 and ERRCODE, as TOKENIZE |
| Difference from TOKENIZE (01:D8FBh) | TOKENIZE stores the output start (E) in 79F1h and goes through the leading-space skipper first; FF34 stores 0 in 79F1h and looks at the first character itself (space → skipper, `*` → label). At the end both clear 79DAh bit 5 when E = (79F1h), i.e. when the line produced nothing |
| Caller | 00:9FB1h, the PRO-mode line entry: after the line number has been read from 7C00h, the rest of the line is tokenised with FF34 (or copied raw in TEXT mode, 7902h bit 3), then stored |
| Status | tested: same output as TOKENIZE for ` PRINT "HI":GOTO 10` |
| Example | `examples/asm/exv_tokline.asm` |

### LNUM2ASC — 01:FF88 (CA4Fh): binary line number to decimal text

| | |
|---|---|
| How to call | far call 01:FF88 |
| Inputs | IX = address of the byte **before** a big-endian line number (hi, lo), e.g. a program line − 1; IY = output − 1 |
| Outputs | The number in decimal ASCII at IY+1…, no leading zeros, no terminator. IY on the last digit; IX advanced by 3 (on the byte after lo, i.e. the length byte of a program line) |
| Destroyed | AF, BC, DE, HL; the math work registers 7F0Eh–7F17h and 7F1Ch (the conversion goes through the BCD routines 8062h/8053h/80F0h) |
| Callers | LISTLINE (01:D860h), LN2BUF (01:D898h), bank 0 A79Dh/A8C1h |
| Status | tested (3039h → `12345`) |
| Example | `examples/asm/exv_detok.asm` |

### DETOKBODY — 01:FF97 (D87Bh): list the tokenised body of a line

| | |
|---|---|
| How to call | far call 01:FF97 |
| Inputs | IX = tokenised text − 1 (ends with 0Dh); IY = output − 1; (79EAh) = low byte of a source address to track (the RUN/PRO editor puts the cursor position there) |
| Outputs | The text listed in ASCII (FEh xx → keyword, `1Fh hi lo` → number) at IY+1…, then the 0Dh **copied to the end of the output page** (up to xxFFh). IY on the 0Dh. A = low byte of the output position where the tracked source byte landed (0 if it was never reached) |
| Destroyed | all main registers |
| Notes | This is the second half of LISTLINE (BD6Fh = 01:D860h: number with FF88, then `:` unless TEXT mode, then this). Because the rest of the page is filled, use a page-aligned buffer such as INBUF − 1 |
| Callers | LISTLINE; bank 0 AE6Fh and AF54h (editor redisplay) |
| Status | tested (`FE 94 32 2A 41 0D` → `SQR 2*A`, tracked `2` → A = 0Ah) |
| Example | `examples/asm/exv_detok.asm` |

**Line-editor row table**

The RUN/PRO line editor keeps, at **7913h**, the index in INBUF where each screen row of the current line starts (up to 12 rows, unused entries FFh). BUF2XY (BC4Fh) and the bank 0Dh cursor movers (chapter 3.10) read it.

### EDROWTAB — 01:FF91 (CA0Dh): build the row-start table

| | |
|---|---|
| How to call | far call 01:FF91 |
| Inputs | C = width of the continuation rows (bank 0 passes 18h = 24; the program-line editor 01:C951h passes 16h = 22); (7925h) = end index of the line (position of its 0Dh) |
| Outputs | 7913h = 0, then 24, 24 + C, 24 + 2C, … as long as the value is ≤ (7925h); the remaining entries up to 791Fh = FFh |
| Destroyed | AF, B, D, HL |
| Status | tested (end 50, C = 24 → `00 18 30 FF…`) |
| Example | `examples/asm/exv_rows.asm` |

### EDCURROW — 01:FF94 (CA2Dh): find the row and column of the cursor

| | |
|---|---|
| How to call | far call 01:FF94 |
| Inputs | (7924h) = cursor index; the table at 7913h |
| Outputs | 792Ah = row (index of the last table entry ≤ cursor), 7929h = cursor − start of that row |
| Destroyed | AF, HL |
| Notes | The bank-0 line redisplay (00:AE83h) calls FF91 then FF94, then scrolls if 792Ah ≥ 6. The other `CALL FF94h` in bank 0 go to bank 02h |
| Status | tested (cursor 30 → row 1, column 6) |
| Example | `examples/asm/exv_rows.asm` |

**RUN-mode calculator keys (read from code)**

In RUN mode, the key loop in bank 0 (00:9668h, control codes dispatched at 00:989Ch–99D0h) sends the calculator keys to these vectors. The key codes are the GETCHR character codes (chapter 4.1); the keyboard table at 8AC5h gives: 0Eh SHIFT+F↔E (DIGIT), 0Fh F↔E, 15h ANS, 16h SHIFT+− (sign change), 17h CONST, 18h SHIFT+CONST, 19h R·CM, 1Ah M+, 1Bh SHIFT+M+ (M−), 0Bh SHIFT+CLS (CA).

Calculator RAM: **7998h** memory M (8-byte BCD), **7990h** CONST value, **796Dh** CONST operator (`+ - * /`), 796Ch (cleared with 796Dh), **796Eh** bit 2 M− flag, bits 3–4 CONST state; **79A0h** ANS; **79F8h–79FBh** the DIGIT/USING display format; **7964h bit 0** DIGIT format active; SYSFLAGS (7903h) bit 2 = M symbol, bit 3 = CONST symbol; **79DAh bit 0** = a result is on display.

They work on the RUN-mode input line and the displayed result (79DAh, 7F38h, 79EAh), so they are **not for custom code**, except the two that only clear RAM (FF70 `V_MEMCLR`, FF85 `V_CONSTCLR`: tested). The others have no `V_` names in `g850.inc`.

| Vector | Target | Key | What it does |
|---|---|---|---|
| 01:FF67 | C401 | 16h sign change (only when a result is shown, 79DAh bit 0) | load the saved result (79C8h, via 8256h; read from code), flip its sign, store it with SAVEANS and show it with SHOWANS; error display on Cy |
| 01:FF6A | C48A | 0Fh F↔E | when a result is shown: toggle 79DFh bit 0 (exponent display) and display it again |
| 01:FF6D | C536 | 19h R·CM (first press) | recall M (7998h) into the input line as text (same code as the ANS key, 01:FFE2 → C4D6h with 79A0h) |
| 01:FF70 | C6A4 | 19h R·CM (second press) | **clear M**: 7998h–799Fh = 0, SYSFLAGS bit 2 = 0, redraw symbols (SYMREDRAW BFE8h). Tested |
| 01:FF73 | C54B | 1Ah M+ | 796Eh bit 2 = 0, then add the shown result (or the evaluated input line) to M |
| 01:FF76 | C53B | 1Bh M− | 796Eh bit 2 = 1, same path: subtract from M |
| 01:FF79 | C441 | DIGIT then `.` | cancel the DIGIT format (USINGEND BE86h: 7964h bit 0, USINGCLR), show the result again |
| 01:FF7C | C447 | DIGIT then 0–9 (A = the digit character) | 79FBh = 0, 79FAh = digit + 1, 79F9h = 0Bh, 79F8h bit 3 = 0, 7964h bit 0 = 1; show the result (79A0h) in that format |
| 01:FF7F | C6CF | 18h SHIFT+CONST | when CONST is set (SYSFLAGS bit 3): put the operator (796Dh) and the constant (7990h, via PRTVAL) into the input line |
| 01:FF82 | C771 | 17h CONST (default branch of the dispatcher) | evaluate the input line and store it as the constant: value → 7990h, operator → 796Dh, 796Eh bits, SYSFLAGS bit 3, symbols |
| 01:FF85 | C886 | 0Bh CA (via 00:A203h) | **clear the constant**: 796Eh bits 3–4 = 0, 7990h–7997h = 0, 796Ch–796Dh = 0, SYSFLAGS bit 3 = 0, redraw symbols. Tested |

Example: `examples/asm/exv_calcclr.asm` (FF70 and FF85 on a set M and constant).

**Statement handlers: OPEN, CLOSE, NEW**

Called like the graphics statement handlers (chapter 3.9): **IX = the byte before the argument text**, which ends with 0Dh. Keywords inside the arguments (FOR, INPUT, OUTPUT, APPEND, AS) must be tokens: write `FEh 57h` etc. yourself or run the text through TOKENIZE. Cy = 1 and ERRCODE on error.

### OPENST — 01:FF46 (F6C1h): OPEN statement, token 21h

| | |
|---|---|
| Syntax | `OPEN "dev:…" …`. The string is evaluated (EVAL), then its device prefix is compared with `E:`, `COM:`, `LPRT:`, `PIO:`, `COM1:` (strings at F8BFh; `CAS:` is in the table but not compared here) |
| `E:` (RAM file) | `OPEN "E:NAME.EXT" FOR INPUT/OUTPUT/APPEND AS #2/#3`: the name goes to 7C80h (11 bytes, space padded), mode 1/2/3 from token 61h/71h/72h, then **FOPEN** (BC13h). Only an existing DAT file can be opened (create it with FINIT) |
| Devices (read from code) | `LPRT:` (nothing after it): port 18h = 0, port 60h = 0, 78E5h bit 0. `COM:` [`AS #1`]: legacy serial, port 60h = 0, receive buffer 7B00h (78E7h), open via BCE8h, 78E5h bit 1. `PIO:`: port 62h = 0, port 60h = 1, 78E5h bit 4. `COM1:` [`AS #1`]: port 63h = 0, port 60h = 2, SIOOPEN (BBF5h), 78E5h bit 5. A device is refused (01:FDF1h) when 78E5h & 3Fh ≠ 0 (something already open) |
| Errors | 10h syntax (missing FOR/AS, wrong token); 95h bad name or unknown device (839Ch); 94h file not found; 86h already open (from FOPEN); for non-E devices 86h (01:FDF1h) when another 11-pin device is already open (78E5h & 3Fh ≠ 0) |
| Status | `E:` tested (open for output, write with FPUTC, missing file → 94h); devices read from code (no serial/printer/cassette in the emulator) |
| Example | `examples/asm/exv_open.asm` |

### CLOSEST — 01:FF49 (F8D7h): CLOSE statement, token 22h

| | |
|---|---|
| Syntax | `CLOSE` (closes #2 and #3, then the 11-pin device) or `CLOSE #n[,#n…]`, n = 1, 2 or 3 |
| What it does | clears 779Dh bit 0; for #2/#3 FCLOSE (BC25h); #1 or no argument also closes the 11-pin device (stored in 77A8h) |
| Errors | 10h for a bad list (via F9CAh) |
| Status | tested (`CLOSE #2` after OPEN: 1Ah written, 78E5h = 0) |
| Example | `examples/asm/exv_open.asm` |

### NEWST — 01:FFA3 (DF36h): NEW statement, token 11h

| | |
|---|---|
| Inputs | IX = argument text − 1; the argument must be empty (0Dh), else error 10h |
| Conditions | PRO mode only (7902h bit 5), else error **12h**. With a password set (79D9h bit 4) it returns Cy = 0 **without deleting anything** |
| What it does | (BASSTART) = FF FF, BASEND = BASSTART + 1, 79FEh = BASEND + 2; CLRVARS (BE95h); clears flag bits in 79D9h, 79D8h, 7F35h; CLRRUNFL (BE26h); IORESET (01:F9DAh); 01:C26Fh with A = 0. RAM files and the TEXT area are kept |
| Status | tested (error 12h in RUN mode; with 7902h = 20h a one-line program is deleted) |
| Example | `examples/asm/exv_new.asm` |

## 10.2 Bank 03h (messages, monitor, menus, serial setup)

Bank 03h holds:
- the key readers and the question prompts used by the system;
- the monitor and the CASL and LCD contrast screens;
- most of the TEXT editor's menu actions (delete, print, SIO, converter, file and RAM-file menus).

Its JP table runs from FF9Ah to FFFFh. The callers are:
- **far-call stubs in bank 0Fh** at 0F:D775h–D7CFh, called by the TEXT menus (section 10.3);
- the IOCS table;
- the BASIC mode-key dispatcher at 00:9A83h, which maps bank 3 with 94B1h and calls the vector directly.

Shared helpers used by many of these routines:

| Address | What it does |
|---|---|
| 03:D53Ch | Asks `FILE NAME=?` on row A. The name ends with 00h and HL points at it. BREAK returns Cy = 1 |
| 03:D52Dh | Draws the menu marker (glyph 13h) at row C, column 6·B |
| 03:D476h | Shows ` --- SAVING/LOADING/VERIFYING/SENDING/RECEIVING/PRINTING/CONVERTING --- ` on row 3. B = 0–6 picks the word |
| 03:C9A8h / C9A1h | Return Z when the TEXT area / the BASIC program is empty |
| 03:C99Bh | Returns NZ when a password is set (79D9h bit 4) |

**Routines for custom code (tested)**

### GETCHRU — 03:FFAC (C456h): menu key input

| | |
|---|---|
| How to call | Far call 03:FFAC |
| Outputs | A = character |
| Destroyed | AF, BC, HL |
| What it does | This is GETCHR (BCC4h) built on KEY2AS2 instead of KEY2ASC:<br>• letters always come back in upper case, whatever the CAPS state; SHIFT gives the symbol;<br>• CAPS, 2ndF and DRG are toggled (LOCKKEY plus a symbol redraw), then it waits again;<br>• the kana key is ignored;<br>• TAB returns 20h;<br>• OFF goes to PWROFF2; P↔NP toggles;<br>• mode keys leave the program, as in GETCHR, unless SYSFLAGS bit 1 is set |
| Callers | The TEXT menus through stub 0F:D799h; 04:F9CBh; many places in bank 3 |
| Status | Tested: CAPS then A gives `A`; kana is ignored; SHIFT+A gives `[` |
| Example | `examples/asm/exv_mgetkey.asm` |

### FERRMSG — 03:FFAF (CD1Bh): file and I/O error message

| | |
|---|---|
| Inputs | A = BASIC error code, C = screen row |
| Outputs | A = 0: returns at once with Z = 1.<br>Otherwise: writes the message on row C, then waits for CLS or SHIFT+CLS. It waits through GETCHR, so a mode key leaves the program. The text stays on the screen |
| Messages (table at 03:C590h) | 40h, 41h ` ILLEGAL LINE NO.`<br>55h, 60h ` MEMORY OVER`<br>82h ` VERIFY ERROR`<br>80h, 81h, 83h–8Fh ` I/O DEVICE ERROR`<br>94h ` FILE NOT FOUND`<br>95h ` ILLEGAL FILE NAME`<br>96h ` FILE MODE ERROR`<br>97h ` FILE TOO MUCH`<br>anything else ` OTHER ERROR` |
| Destroyed | AF, BC, DE, HL |
| Callers | 0F:D3E9h and 0F:D583h, with C = 5, after a menu action fails |
| Status | Tested: 94h on row 2, 82h on row 3, and A = 0 |
| Example | `examples/asm/exv_merrmsg.asm` |

### TXTCLR — 03:FF9A (C9DDh): empty the TEXT area without asking

| | |
|---|---|
| Inputs | none |
| What it does | Resets the 17-byte TEXT-editor state block at 7763h (far call 13:FFF4h with A = 3).<br>Then MEMDEL (7973h)+1 … (7975h)−1: the TEXT area becomes `FF FF`, and 7975h, 79E1h and 79E3h move down |
| Destroyed | AF, BC, DE, HL |
| Callers | FFD0 (the TEXT menu's Del); 14:FE5Ch |
| Status | Tested |
| Example | `examples/asm/exv_mtxtclr.asm` |

CLRTXT (BCF7h) only asks the question. TXTDELMENU (FFD0) asks, then calls TXTCLR.

### FILESLIST — 03:FFEE (CC4Ah, IOCS BDF9h) and FILEBROWSE — 03:FFC4 (CC4Ch): file list browser

| | |
|---|---|
| How to call | FFEE (or IOCS FILESMENU, BDF9h) = list only. FFC4 with B = 0 = list; B = 1 = LOAD browser |
| What it does | Clears the screen and lists the files, starting with the first: name, extension, size.<br>The marker (13h) sits at column 5 of the selected row; ↓ and ↑ move the selection and scroll.<br>BREAK, CLS or SHIFT+CLS leave. With no file it returns at once.<br>In TEXT mode (7902h bit 3) it lists the TXT files, otherwise the BAS files |
| Loading | List mode: the LOAD keyword key (SHIFT+M, FEh 18h) loads the selected file with FILELOADS (BDDBh).<br>B = 1: `LOAD` is shown at row 0, and RETURN loads the selected file (into the TEXT area in TEXT mode) |
| Outputs | A = 0, Cy = 0 after leaving or after a load. Cy = 1 with FILELOADS' A on a load error |
| Destroyed | all main registers |
| Callers | BASIC FILES with no argument (04:C04Ch → BDF9h); the TEXT File menu through stub 0F:D7B7h (keys L and F) |
| Status | Tested: list with ↓ ↓ ↑ CLS; load of a saved program with RETURN |
| Examples | `examples/asm/exv_mfiles.asm`, `examples/asm/exv_mfload.asm` |

### FSAVEMENU — 03:FFDC (CC36h): File > Save

| | |
|---|---|
| What it does | Draws the marker, asks `FILE NAME=?` on row 5, then calls FILESAVE (BDCFh) with HL = the typed name |
| Pitfall | It works only with 7902h bit 3 (TEXT mode) set. FILESAVE then takes the name from HL and saves the TEXT area as a TXT file. Outside TEXT mode FILESAVE parses IX instead and fails with error 10h (tested) |
| Outputs | Cy = 0 when saved (A is undefined).<br>Cy = 1 on error or BREAK (BREAK gives A = 0) |
| Caller | Stub 0F:D7B1h, from 0F:D565h |
| Status | Tested: keys `X`, RETURN give file `X.TXT`, size 7 |
| Example | `examples/asm/exv_mfsave.asm` |

**TEXT-editor menu actions (read from code)**

These are whole interactive screens. A program could call them, but they draw their own menus and expect the TEXT-editor context, so they are documented here only for reference.

| Vector | Target | Name | What it does |
|---|---|---|---|
| FFD0 | C9CB | TXTDELMENU | Menu **Del**. Clears rows 1–5. If the TEXT area is not empty, asks `TEXT DELETE OK? (Y)` on row 3; Y calls TXTCLR. Cy = 1 when cleared. Stub 0F:D775h |
| FFCA | C9FC | TXTPRINT | Menu **Print**. PRTINIT (returns on Cy), `--- PRINTING ---`, then LISTLINE + LPRLINE for each TEXT line. BREAK stops. PINRESET at the end. A printer error shows ` I/O DEVICE ERROR`. Stub 0F:D77Bh |
| FFCD | D5AC | TXTLPRINT | Hidden menu key **L**. Returns at once if the TEXT area is empty. Shows `PRINTING`, then for each line LISTLINE + LPTSTR (BF25h). The line ends with CR LF, CR or LF, as set by 78EEh bit 1 / bit 2 / neither. BREAK: returns A = 0, Cy = 0. A send error (LPTSTR Cy = 1) shows ` I/O DEVICE ERROR` on row 3. Stub 0F:D793h |
| FFFA | CDCD | SIOMENU | Menu **Sio** (`<< SIO >> Save Load Format`). S sends the TEXT area (`SENDING`, 03:C92Ah). L receives into TEXT (`RECEIVING`, 03:C742h). F opens the format screen (03:CF4Bh). When S or L returns Cy = 1: A = 0 or FFh shows no message, 09h → MEMORY OVER, 0Ah → ILLEGAL LINE NO., others → I/O DEVICE (03:CE38h). Stub 0F:D787h |
| FFF7 | CD6E | CONVMENU | Menu **Basic** (`<< BASIC CONVERTER >>`). Returns NZ when a password is set. B: TEXT → BASIC with TXT2BAS, after `BASIC DELETE OK? (Y)` if a program exists. T: BASIC → TEXT with BAS2TXT, after `TEXT DELETE OK? (Y)`. Stub 0F:D78Dh |
| FFC7 | CCF1 | FKILLMENU | File > **Kill**. `FILE NAME=?`, then FILEKILL (BDBDh). Cy with A = FFh (no name) → ` ARE YOU SURE? (Y)` on row 5 → FILEALLDEL (BDC3h). RFINITQ (FFDF / BD69h) is the question part of this code (CD09h, after the `LD A,5`), so its row comes from A. Stub 0F:D7ABh |
| FFFD | CA38 | CMTMENU | `<< CMT >> Save Load Verify`: cassette save, load and verify of the TEXT area through TXTCSAVE / TXTCLOAD and the verify path. **Unreachable in this ROM**: its stub 0F:D781h is never called |
| FF9D | FF3C | RDIRFIRST | DIRFIRST on the DAT list. Sets 77ABh bit 0 around the bank-4 routine (03:FEFDh / FF08h). Stub 0F:D79Fh; also 03:FC69h |
| FFA0 | FC62 | RFILEBROWSE | RAM-file browser on the DAT list. B = 1 Load: RETURN runs FLOADTXT (BC01h) into TEXT. B = 0 Files: the LOAD key loads. Stub 0F:D7C9h |
| FFA3 | FD17 | RKILLMENU | RAM file > **Kill**. `FILE NAME=?`, FILEKILL on the DAT list. A = FFh → `ARE YOU SURE? (Y)` → FILEALLDEL. Stub 0F:D7C3h |
| FFA6 | FC4B | RSAVEMENU | RAM file > **Save**. `FILE NAME=?`, then FSAVETXT (BC0Dh). Stub 0F:D7CFh |
| FFA9 | FD43 | RINITMENU | RAM file > **Init**. `FILE NAME=?` (copied to 7C80h), `FILE SIZE=?` (03:FD6Fh), then FINIT (BC07h) with HL = 7C80h. Stub 0F:D7BDh |

**Mode entries and the MON statement (read from code; never return)**

| Vector | Target | Name | What it does |
|---|---|---|---|
| FFE2 | C9C4 | TEXTKEY | TEXT mode key: `JP 03:FF46h`, a stub to 0F:FFD6 (TEXTMENU, section 10.3), which sets SP = 7FF8h. Called by the BASIC mode-key dispatcher (00:9AADh), GETCHR (03:C4C8h), and the C runtime (08:CC6Dh, 10:C066h) |
| FFE8 | D5A8 | STATKEY | STAT mode key: `CALL BCBEh` (STAT mode, 04:E82Fh), then RET. Callers 00:9A9Dh, 03:C4D2h, 08:CC73h, 10:C06Ch |
| FFB2 | FE05 | CONTRAST | The `*** LCD CONTRAST *** DARK/LIGHT` screen. Sets SP = 7FF8h. ↑/↓ change 779Ch within the limits at BB2Dh–BB2Eh (00h…0Ah) and write (779Ch AND 1Fh) OR 80h to port 40h. CLS leaves to BASMODE. Caller 00:9ACBh (SHIFT+ANS, code F2h) |
| FFE5 | D610 | CASLMODE | CASL mode (IOCS BC7Fh → 00:9614h): sets 7902h bit 4, redraws the symbols, SP = 7FF8h, then the `*** CASL ***` Assemble / Monitor / Go menu |
| FFEB | EE39 | MONST | **MON** statement, token 0Fh. Anything after MON → error 10h; a password set → error 93h (Cy = 1, ERRCODE).<br>Otherwise: IORESET; RST 30h vector → BD03h; the `*` prompt and the monitor loop. Commands: U, S, D, P, G (F305h), E (F536h), R (F31Bh), W (F39Dh), B (BCD0h). It leaves only through a mode key |

## 10.3 Bank 0Fh (text editor)

Bank 0Fh holds the TEXT editor and its menus, plus several BASIC statements (USING, LCOPY, SPOUT, SPINP, HDCOPY). Its JP table is at FFCDh–FFFFh. Many menu entries of the TEXT editor are in bank 03h. They are reached through far-call stubs at 0F:D775h–D7CFh (section 10.2). Bank 03h reaches back into bank 0Fh through its own stubs at 03:FF46h and 03:FF4Ch.

**Statement handlers**

Call these like the graphics handlers (chapter 3.9):
- IX = the byte before an ASCII argument text that ends with 0Dh.
- On error they return Cy = 1 with the code in ERRCODE.

### USINGST — 0F:FFF4 (C359h): USING statement, token 2Fh

| | |
|---|---|
| Inputs | IX = argument text − 1: nothing, or a format string such as `"###.##"` |
| Program mode (7F36h bit 1 = 0) | **No argument:** USINGSAVE (FFF7). It copies 79F8h–79FBh to 79D2h–79D5h, then clears 79F8h–79FBh. **With an argument:** EVAL, then CHKSTR (not a string → error 10h), clear 7964h bit 0, then USINGFMT (FFFA) |
| Direct mode (7F36h bit 1 = 1, read from code) | Stores IX in 79A8h. If PRINT=LPRINT mode is on (7904h bit 6), it echoes the line to the printer (PRTOPEN, PRTLIST). The argument must be a literal `"…"` or nothing, else error 10h |
| Outputs | The format in **79F8h–79FBh**: flags (bit 3 = `^`), number of `#`, decimals + 1, number of `&` |
| Errors | 10h (not a string, syntax) |
| Status | Tested: `"###.##"` → 00 03 03, `"##.##^"` → 08 02 03, plain USING → 00 00 00 with 79D2h = 08 02 03, `USING 5` → error 10h |
| Example | `examples/asm/exv_tusing.asm` |

### LCOPYST — 0F:FFDF (C959h): LCOPY statement, token 1Fh

| | |
|---|---|
| Syntax | `LCOPY start,end,target`: copies lines start…end to new lines numbered target + (n − start). GOTO targets are not adjusted. Afterwards it runs CLRRUNFL (BE26h) and IORESET (BD51h) |
| Errors | 12h unless in PRO mode (7902h bit 5).<br>40h: the start or end line does not exist.<br>41h: target + range is above FEFFh.<br>43h: a line already exists in the target range.<br>44h: start > end.<br>60h: out of memory.<br>10h: syntax |
| Silent cases | With a password set (79D9h bit 4), or with an empty program, it skips the statement without an error |
| Notes | In TEXT mode (7902h bit 3) the line-range code at CB90h uses the TEXT area bounds instead, so the TEXT editor's copy command can share it (read from code). RAM used: 7F20h–7F2Ch |
| Status | Tested: `10,20,100` adds lines 100 and 110. Errors 12h, 44h and 43h tested |
| Example | `examples/asm/exv_tlcopy.asm` |

### SPOUTST — 0F:FFD9 (D231h) and SPINPST — 0F:FFDC (D1AFh): SPOUT and SPINP statements, tokens 4Ah and 4Bh

| | |
|---|---|
| Syntax | `SPOUT mode,bits,count,address` and `SPINP mode,bits,count,address`. Ranges: mode 0–1 (SPINP: 0–2), bits 1–8, count 1–255, address 0–FFFFh |
| SPOUT (core D335h) | Sends `count` bytes from `address`, LSB first, `bits` bits each, on 11-pin port 18h: bit 1 = data, bit 7 = clock pulse. After each byte, bit 1 is set to the mode value. At the end it pulses port 18h bit 0 |
| SPINP (core D2B3h) | Clocks port 18h (bits 7 and 1) and samples port 1Fh into `count` bytes. The mode picks the input bit: 0 → bit 1, 1 → bit 0, 2 → bit 2. Bytes aimed at 8000h–FFFFh are not stored |
| Both | The interrupt mask (port 17h) is cleared during the transfer and then restored. RAM used: 7F28h–7F2Ah |
| Errors | 33h: a value is out of range.<br>10h: a comma is missing.<br>93h: direct mode with a password set (PWCHECK).<br>72h: port 60h AND 3 ≠ 0 (11-pin port not in SIO mode) |
| Status | SPOUT tested (writes to port 18h logged). SPINP argument errors tested |
| Example | `examples/asm/exv_tsp.asm` |

### HDCOPYST — 0F:FFEE (C000h): HDCOPY statement, token 4Ch

| | |
|---|---|
| Syntax | `HDCOPY [0\|1]`. The default is 0; anything else gives error 10h |
| What it does | Checks port 60h AND 3 = 0 (else error 72h), then runs the core 0F:FFFD (IOCS HDCOPY BBA4h). If the core returns Cy = 1: NZ → error 86h; A = 1 → error 84h; otherwise 7F35h bit 5 (BREAK) is set without an error |
| Status | Tested. Without a printer it does nothing and returns Cy = 0 |
| Example | `examples/asm/exv_thdcopy.asm` |

**Menus**

### TEXTMENU — 0F:FFD6 (D4FDh): the TEXT-mode main menu

| | |
|---|---|
| How to call | Far call or JP. It **never returns** |
| What it does | Sets SP = 7FF8h and clears the screen. Clears mode and lock bits: 7901h &= E2h, 7902h &= 87h, 7903h bit 1, 7904h &= 9Fh. Sets 7902h bit 3 (TEXT). Runs IORESET, clears 77ABh bit 0 and 779Ah. Shows `*** TEXT EDITOR ***` and `Edit Del Print` / `Sio File Basic Rfile`, then waits for a key |
| Keys | E: edit (TEXTLOOP, BE1Dh)<br>D: 03:FFD0 (delete)<br>P: 03:FFCA (print)<br>S: 03:FFFA (Sio)<br>B: 03:FFF7 (Basic)<br>L: 03:FFCD (hidden key)<br>F: program-file submenu (D556h)<br>R: RFILEMENU (0F:FFD3) |
| Callers | 03:C9C4h jumps here through stub 03:FF46h. That code is the target of 03:FFE2, which C (08:CC6Dh, 10:C066h) uses to return to the TEXT editor |
| Status | Tested (`@jump`, screen and 7902h = 08h checked) |
| Example | `examples/asm/exv_ttext.asm` |

### RFILEMENU — 0F:FFD3 (D3B7h): the RAM data-file menu

| | |
|---|---|
| How to call | Far call. It returns when BREAK (05h), CLS (0Ch) or SHIFT+CLS (0Bh) is pressed |
| What it does | Clears 7903h bit 1, so the mode keys work. Shows `<< RAM DATA FILE >>` with `Init Save Load Kill` / `Files`, then loops on keys |
| Keys | I: 03:FFA9<br>S: 03:FFA6<br>L: 03:FFA0 with B = 1<br>F: 03:FFA0 with B = 0<br>K: 03:FF9D, then 03:FFA3 if Cy = 0 |
| Errors | If a subroutine returns Cy = 1, the menu calls 03:FFAF with C = 5 (error message) and redraws itself |
| Caller | 03:FC48h, through stub 03:FF4Ch |
| Status | Tested (left with BREAK) |
| Example | `examples/asm/exv_tmenu.asm` |

The program-file submenu (D556h, key F of TEXTMENU) has these keys:
- S: 03:FFDC
- L: 03:FFC4 with B = 1
- F: 03:FFC4 with B = 0
- K: DIRFIRST (BDD5h), then 03:FFC7

**File helpers**

### FSIZESTR — 0F:FFD0 (D6D0h): file data size as text

| | |
|---|---|
| Inputs | HL = file header + 0Ch; DE = output − 1 |
| Outputs | The data size is the 24-bit header field: the word at +11h plus the high byte at +13h, minus 22h. It is written as 5 decimal digits at DE+1…DE+5. Up to 4 leading zeros become spaces |
| Quirk | **The last digit is written a second time at DE+6.** 256 → `  2566`, 1 → `    11`. 100000 or more → `999999` |
| Preserved | IX. AF, BC, DE and HL are destroyed |
| Caller | The bank-04h file list (04:C14Ah through stub 04:F9D1h), after it builds `NAME.EXT` at 7E00h |
| Status | Tested |
| Example | `examples/asm/exv_tfile.asm` |

### DATEMPTY — 0F:FFCD (D762h): is the selected file an empty DAT file?

| | |
|---|---|
| Inputs | SELHDR (7911h) = header of the selected file |
| Outputs | Z = 1 when the file's "bytes used" (+16h word = 1, +18h = 0) is exactly 1, i.e. a DAT file that holds only its 1Ah end mark |
| Destroyed | AF, BC, HL |
| Caller | 04:F722h through stub 04:F9D7h. When the target file is empty, the "file to DAT" copy skips the `FILE OVERWRITE OK? (Y)` question |
| Status | Tested |
| Example | `examples/asm/exv_tfile.asm` |

**TEXT-editor search and replace (read from code; not for custom code)**

The TEXT editor's S (search, 0F:CBCAh) and E (replace, 0F:CC5Bh) commands parse `[0|1,]"string"[,"replacement"]`. They leave their state in the tokenised-line area:
- **7E00h** holds flag bits:
  - bit 0: search active
  - bit 1: replace mode
  - bit 2: match waiting for confirmation
  - bit 3: forward search
  - bit 4: redraw the layout
  - bit 5: set by FFEB
- **7E01h** holds the search string (up to 16 characters).
- **7E12h** holds the replacement.

The bank-0 line editor maps bank 0Fh (94D4h) and calls these vectors directly. All four do nothing unless 7902h bit 3 (TEXT mode) is set. They depend on the editor state, so they are not for custom code.

| Vector | Target | Name | Called from | What it does |
|---|---|---|---|---|
| FFE2 | CF40 | TXREPLACE | EDENTER 00:B3B5h | With bit 2 set, it replaces the match at the cursor (7924h) in INBUF with the replacement and adjusts 7925h. If the line would exceed 255 characters, it skips the match, goes on searching and returns Cy = 1. Otherwise it returns Cy = 0 with bit 2 cleared |
| FFE5 | CD17 | TXFINDNEXT | EDENTER 00:B3D0h | Finds the next match in the direction set by bit 3: in the current line first, then in the following or preceding lines. It shows the match with the cursor on it. With no more matches it sets 7E00h = 0 and shows the line. Returns A = 0, Cy = 0 when it handled the key; Cy = 1 when no search is active |
| FFE8 | D143 | TXSRCHREDRAW | 00:B25Fh, 00:B35Fh | With bit 2 set, it clears bit 2, sets bit 4 and redraws the cursor and line. AF is kept |
| FFEB | D171 | TXSRCHEND | EDENTER 00:B41Eh | Sets bits 5 and 2, runs FFE8, then sets 7E00h = 0 (search ended). AF is kept |

## 10.4 The complete vector tables

Every row of these tables was checked against the ROM image with a script: the vector holds `JP target`, with the target shown. The tables list every vector of each run, with no gaps.

The status column uses these terms:
- **tested**: run on the emulator with the example named in the section above.
- **read from code**: taken from the disassembly only.
- **see ch. N**: documented in that chapter under its IOCS name.

Bank 01h, JP table at FF34h–FFA5h:

| Vector | Target | Name | Meaning | Status |
|---|---|---|---|---|
| FF34 | D904 | TOKLINE | tokenise program-line text (as TOKENIZE) | tested |
| FF37 | E90B | CLOAD | cassette load BASIC (IOCS BD1B) | see ch. 8.3 |
| FF3A | E971 | CLOADV | cassette verify (IOCS BD21) | see ch. 8.3 |
| FF3D | EAED | CSAVE | cassette save (IOCS BD27) | see ch. 8.3 |
| FF40 | E6BC | LPRSTR | print B characters to the printer (IOCS BD4B) | see ch. 8.3 |
| FF43 | F9DA | IORESET | reset I/O streams (IOCS BD51) | see ch. 8.3 |
| FF46 | F6C1 | OPENST | OPEN statement (21h) | tested (E:) |
| FF49 | F8D7 | CLOSEST | CLOSE statement (22h) | tested |
| FF4C | D860 | LISTLINE | detokenise a line (IOCS BD6F) | see ch. 6.3 |
| FF4F | E5E5 | LPRLINE | print INBUF to the printer (IOCS BD75) | see ch. 8.3 |
| FF52 | E8B2 | LPRWAIT | wait while the printer is busy (IOCS BD81) | see ch. 6.5 |
| FF55 | E86B | PINRESET | 11-pin outputs low (IOCS BD87) | see ch. 4.9 |
| FF58 | EC5B | TXTCSAVE | cassette save of TEXT lines as ASCII (IOCS BD8D, named BSAVE before) | see ch. 8.3 |
| FF5B | ED08 | TXTCLOAD | cassette load of TEXT lines (IOCS BD93, named BLOAD before) | see ch. 8.3 |
| FF5E | ED04 | TXTCLOADV | cassette verify of TEXT lines (IOCS BD99, named BLOADV before) | see ch. 8.3 |
| FF61 | DDB8 | TXT2BAS | TEXT area → BASIC (IOCS BD9F) | see ch. 6.3 |
| FF64 | DE54 | BAS2TXT | BASIC → TEXT area (IOCS BDA5) | see ch. 6.3 |
| FF67 | C401 | CALCSIGN | calculator: sign change key | read from code |
| FF6A | C48A | CALCFE | calculator: F↔E key | read from code |
| FF6D | C536 | CALCRCM | calculator: R·CM (recall M) | read from code |
| FF70 | C6A4 | MEMCLR | clear memory M | tested |
| FF73 | C54B | CALCMPLUS | calculator: M+ | read from code |
| FF76 | C53B | CALCMMINUS | calculator: M− | read from code |
| FF79 | C441 | CALCDIGOFF | calculator: DIGIT `.` (cancel the format) | read from code |
| FF7C | C447 | CALCDIGIT | calculator: DIGIT n | read from code |
| FF7F | C6CF | CALCCONSTV | calculator: SHIFT+CONST (show the constant) | read from code |
| FF82 | C771 | CALCCONST | calculator: CONST (store the constant) | read from code |
| FF85 | C886 | CONSTCLR | clear the CONST constant (CA) | tested |
| FF88 | CA4F | LNUM2ASC | binary line number → decimal text | tested |
| FF8B | C8D8 | LISTCMD | PRO-mode LIST / show a line (IOCS BB9E) | see ch. 9.3 |
| FF8E | E644 | PRTLIST | LLIST one line (IOCS BDFF) | see ch. 8.3 |
| FF91 | CA0D | EDROWTAB | build the row-start table 7913h | tested |
| FF94 | CA2D | EDCURROW | cursor index → row 792Ah, column 7929h | tested |
| FF97 | D87B | DETOKBODY | list a tokenised body into a page buffer | tested |
| FF9A | E5C8 | NEXTLINE | next program line (IOCS BD7B) | see ch. 6.3 |
| FF9D | C47C | USINGEND | clear the DIGIT format flag (IOCS BE86) | see ch. 9.4 |
| FFA0 | D5D3 | EDSHOWLN | show program line (7F3Ah) in the editor (IOCS BBC2) | see ch. 8.4 |
| FFA3 | DF36 | NEWST | NEW statement (11h) | tested |

The rest of bank 01h's top page holds two more JP runs. Both are documented in chapter 11.1:
- **FF0Eh–FF2Fh**: LNINPUT statement FF0E; EDREDRAW FF11 (BC61); EDSCROLL FF14 (BBBC); CLRBELOW FF1A (BB8C); RENUM FF2F (BB98). FF17, FF1D and FF20 are `JP 0000h`. FF23, FF26 and FF29 are called directly from bank 0 (9635h, B3F5h, B345h); FF2C has no caller.
- **FFA6h–FFFDh**: FFA6 is `JP 0000h`. Statements: LIST FFA9, LLIST FFAC, BLOAD FFAF, RENUM FFB2, DELETE FFB5, BSAVE FFB8, TRON FFBE, TROFF FFC1, DIM FFC4, PRINT FFD9, INPUT FFDC, LPRINT FFDF. Also KEYHALT FFBB, LPRTEXT FFC7, TOBASIC FFCD (the target of BASMODE), NUMCOPY FFE8, the ANS key handler FFE2 (C4D6h, called from 00:994Eh for code 15h), the cold and warm start entries FFFA and FFFD, and the IOCS targets DELLINES, PRTLINE, SIOERR, COMEOF, LN2BUF, COMISOPEN, PRTINIT, PRTOPEN, TOKENIZE and TOKTXT.

Bank 03h, JP table at FF9Ah–FFFFh:

| Vector | Target | Name | Meaning | Status |
|---|---|---|---|---|
| FF9A | C9DD | TXTCLR | empty the TEXT area, no question | tested |
| FF9D | FF3C | RDIRFIRST | DIRFIRST on the DAT list | read from code |
| FFA0 | FC62 | RFILEBROWSE | RAM-file browser (B = 1 load, 0 list) | read from code |
| FFA3 | FD17 | RKILLMENU | RAM file > Kill | read from code |
| FFA6 | FC4B | RSAVEMENU | RAM file > Save | read from code |
| FFA9 | FD43 | RINITMENU | RAM file > Init | read from code |
| FFAC | C456 | GETCHRU | key input, letters in upper case | tested |
| FFAF | CD1B | FERRMSG | file/I-O error message on row C, wait for CLS | tested |
| FFB2 | FE05 | CONTRAST | LCD contrast screen | read from code |
| FFB5 | C509 | WAITSEC | IOCS BC8B | see ch. 4.6 |
| FFB8 | C468 | GETCHR | IOCS BCC4 | see ch. 4.2 |
| FFBB | C44E | GETCHRC | IOCS BCCA | see ch. 4.2 |
| FFBE | D309 | CLRBAS | `BASIC DELETE OK? (Y)` (IOCS BCF1) | see ch. 6.3 |
| FFC1 | D2F3 | CLRTXT | `TEXT DELETE OK? (Y)` (IOCS BCF7) | see ch. 6.3 |
| FFC4 | CC4C | FILEBROWSE | file list, B = 0 view, B = 1 LOAD | tested |
| FFC7 | CCF1 | FKILLMENU | File > Kill | read from code |
| FFCA | C9FC | TXTPRINT | TEXT menu Print | read from code |
| FFCD | D5AC | TXTLPRINT | hidden TEXT menu key L | read from code |
| FFD0 | C9CB | TXTDELMENU | TEXT menu Del | read from code |
| FFD3 | F3ED | REGOUT | IOCS BD03 | see ch. 4.5 |
| FFD6 | F4A8 | AOUT | IOCS BD09 | see ch. 4.5 |
| FFD9 | F4B7 | HLOUT | IOCS BD0F | see ch. 4.5 |
| FFDC | CC36 | FSAVEMENU | File > Save (TEXT mode) | tested |
| FFDF | CD09 | RFINITQ | `ARE YOU SURE? (Y)`, then delete all RAM files (IOCS BD69) | see ch. 8.2 |
| FFE2 | C9C4 | TEXTKEY | TEXT key → text editor | read from code |
| FFE5 | D610 | CASLMODE | CASL mode (IOCS BC7F → 00:9614h → here) | read from code |
| FFE8 | D5A8 | STATKEY | STAT key | read from code |
| FFEB | EE39 | MONST | MON statement (0Fh) | read from code |
| FFEE | CC4A | FILESLIST | file list browser (IOCS BDF9) | tested |
| FFF1 | C8BA | OPENGAP | IOCS BF97 | see ch. 6.2 |
| FFF4 | C8A7 | CLOSEGAP | IOCS BF9D | see ch. 6.2 |
| FFF7 | CD6E | CONVMENU | TEXT menu Basic (converter) | read from code |
| FFFA | CDCD | SIOMENU | TEXT menu Sio | read from code |
| FFFD | CA38 | CMTMENU | CMT menu (never called) | read from code |

Bank 0Fh, JP table at FFCDh–FFFFh:

| Vector | Target | Name | Meaning | Status |
|---|---|---|---|---|
| FFCD | D762 | DATEMPTY | Z if the selected file holds only its end mark | tested |
| FFD0 | D6D0 | FSIZESTR | file data size as 5 (+1) digits | tested |
| FFD3 | D3B7 | RFILEMENU | RAM data file menu | tested |
| FFD6 | D4FD | TEXTMENU | TEXT editor main menu (never returns) | tested |
| FFD9 | D231 | SPOUTST | SPOUT statement (4Ah) | tested |
| FFDC | D1AF | SPINPST | SPINP statement (4Bh) | error paths tested |
| FFDF | C959 | LCOPYST | LCOPY statement (1Fh) | tested |
| FFE2 | CF40 | TXREPLACE | TEXT editor: replace the pending match | read from code |
| FFE5 | CD17 | TXFINDNEXT | TEXT editor: find the next match | read from code |
| FFE8 | D143 | TXSRCHREDRAW | TEXT editor: drop the pending match, redraw | read from code |
| FFEB | D171 | TXSRCHEND | TEXT editor: end search/replace | read from code |
| FFEE | C000 | HDCOPYST | HDCOPY statement (4Ch) | tested (no printer) |
| FFF1 | C5FC | TEXTLOOP | TEXT edit key loop (IOCS BE1D) | see ch. 8.1 |
| FFF4 | C359 | USINGST | USING statement (2Fh) | tested |
| FFF7 | C3B7 | USINGSAVE | save the USING format to 79D2h, clear it (IOCS BF8B) | tested via USING |
| FFFA | C3C3 | USINGFMT | parse a USING format string in X (IOCS BEA7) | tested via USING |
| FFFD | C061 | HDCOPY | screen to printer, A = 0/1 (IOCS BBA4) | see ch. 8.3 |


## Examples in this chapter

| File | Shows |
|---|---|
| `exv_tokline.asm` | TOKLINE (01:FF34) compared with TOKENIZE |
| `exv_detok.asm` | LNUM2ASC and DETOKBODY: build `12345 SQR 2*A` in INBUF |
| `exv_rows.asm` | EDROWTAB and EDCURROW on a 50-character line |
| `exv_calcclr.asm` | clearing memory M and the CONST constant |
| `exv_open.asm` | OPEN "E:…" FOR OUTPUT AS #2, write, CLOSE #2, OPEN of a missing file |
| `exv_new.asm` | NEW: error 12h in RUN mode, program deleted in PRO mode |
| `exv_mgetkey.asm` | GETCHRU: CAPS ignored for letters, kana ignored |
| `exv_merrmsg.asm` | FERRMSG messages |
| `exv_mtxtclr.asm` | TXTCLR |
| `exv_mfiles.asm` | FILESLIST browsing with ↓ ↑ CLS |
| `exv_mfload.asm` | FILEBROWSE with B = 1: load a saved program |
| `exv_mfsave.asm` | FSAVEMENU in TEXT mode |
| `exv_tusing.asm` | USING statement and the format bytes 79F8h–79FBh |
| `exv_tlcopy.asm` | LCOPY and its errors |
| `exv_tsp.asm` | SPOUT (port log) and SPINP errors |
| `exv_thdcopy.asm` | HDCOPY without a printer |
| `exv_tfile.asm` | FSIZESTR and DATEMPTY |
| `exv_tmenu.asm` | RFILEMENU left with BREAK |
| `exv_ttext.asm` | TEXTMENU (never returns) |
