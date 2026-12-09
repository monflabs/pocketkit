# 10. Vector tables of the other banks

Chapter 9 covered banks 01h (first half), 03h and 0Fh; chapters 3.10 and 5.5 covered banks 0Dh, 0Eh and 13h. This chapter documents every remaining `JP nnnn` vector at the top of a ROM bank, so that each vector of each bank is now described somewhere in this guide:
- **10.1 Bank 01h, FFA6h–FFFDh and FF0Eh–FF2Fh**: BASIC statements (LIST, RENUM, DELETE, DIM, TRON/TROFF, LPRINT, LLIST, cassette BLOAD/BSAVE), a key-wait HALT, the printer text routine, and the cold start and restart entries.
- **10.2 Bank 02h, FEE3h–FFFDh**: the DMS/DEG conversions, applying an operator by its code, assignment and LET, the DEGREE/RADIAN/GRAD, WAIT, RANDOMIZE, OUT and RESTORE statements, the hidden `CALL #R,` form, and the program-control statements.
- **10.3 Banks 04h–0Ah**: romaji-to-kana input, the FILES, LOAD and LFILES statements, the assembler menu, the self-test, the C heap (malloc/free), and the links between the C runtime, runner and compiler banks.
- **10.4 Banks 10h, 12h, 14h, 15h**: the C library's graphics functions, the DMS helpers behind DMS$ and VDEG, the PIC assembler/writer and the PIC menu messages.

Banks 07h, 0Bh, 0Ch and 11h have no vector table.

The conventions are those of chapter 9:
- every vector is far-called with `FAR v` or `FSTUB v`, v = bank × 10000h + address;
- the `V_xxx` names are in `g850.inc`;
- statement handlers take **IX = the byte before the argument text** (ending with 0Dh, keywords as tokens) and return Cy = 1 with the code in ERRCODE (7F34h) on error;
- the status words are those of [2.6](02-basics.md#26-how-far-each-statement-is-verified).

Chapter 9 ([How to call a vector](09-bank-vectors.md#how-to-call-a-vector)) explains why a vector needs a far call. Routines that are not statements take their inputs in registers or RAM, like IOCS entries. This program converts the romaji `KA` to katakana with ROMAKANA (04:FFD6, section 10.3):

```asm
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      hl, 1F00h
        ld      (hl), 'K'
        inc     hl
        ld      (hl), 'A'
        inc     hl
        ld      (hl), 0
        inc     hl
        ld      (hl), 0         ; 4 bytes: the result is copied back with LDIR
        ld      hl, 1F00h       ; HL = the buffer
        FAR     V_ROMAKANA      ; vector 04:FFD6
        ret                     ; Cy = 1, A = 0: 1F00h = B6h (ｶ), 00h
```

Tested on rt850. `examples/asm/ex4_romaji.asm` tries eight letter sequences.

Each complete table below was checked against the ROM image with a script: every vector holds `JP target`, with the target shown, and every vector of each run is listed.

**Pitfalls common to the statement handlers.**
- Several check the mode or flags before doing anything. LIST, RENUM and DELETE need PRO mode and do nothing (Cy = 0) when a password is set or the program is empty. DELETE also needs 7F36h bit 1 (direct mode) set.
- Without a printer, LPRINT, LLIST and LFILES skip silently with Cy = 0.
- The program-control statements (RUN, GOTO, GOSUB, RETURN, ON, CONT, END, STOP, READ) only change the interpreter's run state; calling them from custom code does not run BASIC.

## 10.1 Bank 01h, vectors FFA6–FFFD

These are the 30 `JP` vectors at the end of the bank 01h table. Chapter 9.1 covers FF34h–FFA5h. Ten of them are reached through IOCS far-call stubs and are documented elsewhere under their IOCS names. Twelve are statement handlers (statement table 00:B039h + 3·token, flags 41h/81h/C1h = bank 01h). The rest are:
- three system entries (cold start, restart, back to BASIC);
- LPRTEXT (FFC7), called from bank 0, and the ANS key (FFE2), covered in chapter 9.1;
- three entries with no reachable caller: FFBB, FFE8, and FFA6, which is `JP 0000h` (its only `CALL` is in unreferenced code at 00:A6DAh).

As in chapter 9, the statement handlers take **IX = the byte before the argument text**, which ends with 0Dh. Keywords inside the text must be tokens (`FEh xx`). They return Cy = 1 and ERRCODE (7F34h) on error. Call every vector with `FAR v` or `FSTUB v` (v = 01xxxxh). The `V_xxx` names are defined in `g850.inc`.

**How the callers were found.** Statement table: LIST 14h, LLIST 15h, BLOAD 16h, RENUM 17h, DELETE 1Bh (flags 41h: direct mode only); BSAVE 20h, TRON 2Ch, TROFF 2Dh, DIM 30h, PRINT 60h, LPRINT 64h (C1h: program and direct); INPUT 61h (81h: program only). Direct calls from bank 0 with bank 01h mapped:
- 00:93ADh → FFFA;
- BFF4h → 93BFh → FFFD;
- BD48h (BASMODE) → 9AA0h → FFCD, and 00:A221h → FFCD after a failed BASE-N load;
- 00:AA77h → FFC7;
- 00:A6DAh → FFA6.

FFBB and FFE8 have no caller.

### Summary

| Vector | Name | Meaning | Status |
|---|---|---|---|
| 01:FFA9 | LISTST | LIST statement (PRO mode) | tested |
| 01:FFAC | LLISTST | LLIST statement | tested (no printer) |
| 01:FFAF / FFB8 | BLOADST / BSAVEST | cassette BLOAD / BSAVE statements | read from code |
| 01:FFB2 | RENUMST | RENUM statement (PRO mode) | tested |
| 01:FFB5 | DELETEST | DELETE statement (PRO mode) | tested |
| 01:FFBB | KEYHALT | HALT until a key interrupt | tested |
| 01:FFBE / FFC1 | TRONST / TROFFST | TRON / TROFF: 7F36h bit 2 | tested |
| 01:FFC4 | DIMST | DIM statement | tested |
| 01:FFC7 | LPRTEXT | print a 0Dh-terminated text on the CE-126P printer | tested (no printer) |
| 01:FFCD | TOBASIC | back to the RUN-mode prompt (BASMODE's target) | tested |
| 01:FFDC | INPUTST | INPUT statement | see ch. 4.4 (not for custom code) |
| 01:FFDF | LPRINTST | LPRINT statement | tested (no printer, and raw LPRT: path) |
| 01:FFE8 | NUMCOPY | copy an integer literal into a token buffer | tested |
| 01:FFA6, FFFA, FFFD | — | `JP 0000h`, cold start, restart | read from code, not for custom code |

**Program statements (PRO mode)**

LIST, RENUM and DELETE first check **PRO mode** (MODEFLAGS 7902h bit 5). Otherwise they fail with Cy = 1, ERRCODE = 12h. Two cases do nothing and return Cy = 0:
- **a password** is set (79D9h bit 4): all three skip their argument (SKIPLINE/SKIPSTMT);
- **an empty program**: RENUM and DELETE skip their argument the same way.

Line numbers are looked up with FINDLINE (chapter 8.3). Set RUNFLAGS (7F36h) bit 1 (direct mode) first, so that the search starts at the program start. Without it, `DELETE 105` failed in the test.

### LISTST — 01:FFA9 (C8C8h): LIST statement, token 14h

| | |
|---|---|
| How to call | far call 01:FFA9; IX = argument − 1 |
| Inputs | argument: nothing, or a line reference (number or label) |
| What it does | checks PRO mode, sets **79D9h bit 3**, skips everything if a password is set, then runs LISTCMD (BB9Eh = 01:C8D8h, chapter 8.3): the screen is redrawn in the editor layout (`100:A=5`) from the first line ≥ the argument |
| Outputs | Cy = 0, IX = 7DFEh, (7F3Ah) = the first line shown; 79DAh bit 2 set, bit 5 cleared (editor state, see LISTCMD) |
| Errors | 12h not in PRO mode; 40h, 10h as LISTCMD |
| Status | tested (error 12h in RUN mode; with 7902h = 20h, `LIST` shows `100:A=5` / `110:GOTO 100`) |
| Example | `examples/asm/ex1_prostmt.asm` |

### RENUMST — 01:FFB2 (E043h): RENUM statement, token 17h

| | |
|---|---|
| How to call | far call 01:FFB2; IX = argument − 1 |
| Inputs | `[new][,[old][,step]]`, as for RENUM (BB98h) |
| What it does | PRO-mode, password and empty-program checks (above), then the RENUM command at 01:E053h, which BB98h calls directly. Errors, defaults and side effects are described under RENUM in chapter 8.3 |
| Status | tested (12h in RUN mode; `100,,5` → 100/105/110 and `GOTO 100`) |
| Example | `examples/asm/ex1_prostmt.asm` |

### DELETEST — 01:FFB5 (E3E9h): DELETE statement, token 1Bh

| | |
|---|---|
| How to call | far call 01:FFB5; IX = argument − 1 |
| Syntax | `DELETE n` (one line), `DELETE n-` (n to the end), `DELETE -m` (start to m), `DELETE n-m` |
| What it does | PRO-mode, password and empty-program checks. n and m are found with PARSELREF + GOTOLINE (labels allowed); then the lines are removed with the code of DELLINES (BB3Eh = 01:E452h): the rest of the program moves down, BASEND (79E3h) is updated, CLRRUNFL (BE26h), IORESET |
| Errors | 12h not in PRO mode; 40h a line that does not exist; 44h m < n; 10h syntax |
| Destroyed | AF, BC, DE, HL, IX; 7F0Ah, 7F3Ah |
| Status | tested (`DELETE 105` removes the middle line; error 44h through FF2C). Error 40h read from code |
| Example | `examples/asm/ex1_prostmt.asm`, `examples/asm/ex1_delnochk.asm` |

**Printer statements**

### LPRINTST — 01:FFDF (CAB1h): LPRINT statement, token 64h

| | |
|---|---|
| How to call | far call 01:FFDF; IX = argument − 1 (an ordinary PRINT list: strings, expressions, `;` `,`) |
| What it does | 1. port 60h AND 3 ≠ 0 (another 11-pin device is open): error **72h**.<br>2. **78E5h bit 0 set** (after `OPEN "LPRT:"`): the line is formatted into 7D00h (as PRINT does, ending with 0Dh) and sent as raw bytes on port 18h (the LPTSTR path, chapter 6.5).<br>3. Otherwise the CE-126P printer is used. In direct mode (7F36h bit 1) PRTOPEN runs first. If 79BDh bit 2 is clear (no printer answered), the statement is **skipped** (SKIPSTMT) and Cy = 0 |
| Pitfall | With 7F36h bit 1 set it treats the text as the typed command line: it copies 7D00h to 7C00h and keeps only the low byte of IX (IX = 7Cxxh). Text elsewhere then gives error 10h. From custom code, **leave 7F36h bit 1 clear**, or put the text in TOKBUF |
| Status | tested: no printer → Cy = 0, nothing sent; with 78E5h bit 0 set, `"HI"` → 7D00h = `48 49 0D` and port 18h toggled; error 10h seen with bit 1 set. Error 72h read from code |
| Example | `examples/asm/ex1_lprint.asm` |

### LLISTST — 01:FFAC (E488h): LLIST statement, token 15h

| | |
|---|---|
| How to call | far call 01:FFAC; IX = argument − 1 |
| Syntax | `LLIST`, `LLIST n`, `LLIST n-`, `LLIST -m`, `LLIST n-m` |
| What it does | error 72h if port 60h AND 3 ≠ 0. Then, unless 78E5h bit 0 is set, it runs PRTOPEN: **with no printer it skips the statement and returns Cy = 0**. Same skip with a password or an empty program. Otherwise each line is listed with LISTLINE (01:D860h) and printed (01:E5AAh) until the range ends or BREAK. At the end on the CE-126P path: LPRWAIT, then PINRESET |
| Errors | 72h; 40h missing line; 10h syntax. Printer errors come from 01:FDE5h/FDE9h |
| Status | tested without a printer (Cy = 0) |
| Example | `examples/asm/ex1_lprint.asm` |

### LPRTEXT — 01:FFC7 (E5DAh): print a text on the printer

| | |
|---|---|
| How to call | far call 01:FFC7 |
| Inputs | IX = text − 1, ended by 0Dh |
| What it does | Cuts the text into 24-character pieces. Each piece is copied to 7F10h, padded with spaces, and sent with PRTLINE (BDE1h). Between pieces it checks BREAK (BFB5h): BREAK sets 7F35h bit 5 and stops. This entry clears 79DAh bit 7 first, so continuation pieces are not indented. LPRLINE (01:FF4F = E5E5h) is the INBUF version: it sets that bit, and its continuation pieces start with two spaces. At the end it clears 79D7h bit 4 and 79DAh bit 7 |
| Outputs | Cy = 0 printed; Cy = 1 and ERRCODE = 84h when PRTLINE fails (no printer) |
| Caller | the RUN-mode key loop (00:AA77h) prints the evaluated line when PRINT=LPRINT is on (7904h bit 6), with 7F08h = 10h, IX = (79CDh) − 1 |
| Status | tested without a printer: Cy = 1, 84h, the first 24 characters in 7F10h |
| Example | `examples/asm/ex1_lprtext.asm` |

**Other statements**

### TRONST — 01:FFBE (E037h), TROFFST — 01:FFC1 (E03Dh): TRON and TROFF, tokens 2Ch and 2Dh

| | |
|---|---|
| How to call | far call; IX is not used (an argument is not checked) |
| What they do | TRON sets RUNFLAGS (7F36h) **bit 2**, the trace flag; TROFF clears it |
| Destroyed | HL; flags not changed |
| Status | tested |
| Example | `examples/asm/ex1_tron.asm` |

### DIMST — 01:FFC4 (DF92h): DIM statement, token 30h

| | |
|---|---|
| How to call | far call 01:FFC4; IX = argument − 1 |
| Syntax | `name(n[,m])[*len]` separated by commas; `$` names are string arrays, `*len` = string length |
| What it does | for each array: parse the name (VARADDRP), check that it does not exist, size it (MUL16, MEMCHK), then create it below VARBOTTOM (79FCh) with VARHDR and ZEROALLOC. Entry layout: name, type (80h numeric array, A0h string array), size word (big-endian, = 3 + data), two dimension bytes, element size, then the zero-filled elements (chapter 5) |
| Outputs | Cy = 0, VARBOTTOM lowered |
| Errors | 30h: the array already exists (nothing created); memory errors from MEMCHK; 10h syntax |
| Destroyed | all registers; 7F08h–7F0Dh, 7A9Eh, 7F33h |
| Status | tested: `C(3)` → `43 80 00 23 03 00 08` + 32 zero bytes; second `C(2)` → 30h; `B$(1,2)*4` → `42 A0 00 1B 02 01 04` + 24 zero bytes |
| Notes | DIM cannot be run through EVAL (chapter 5.13); through this vector, custom code can run it |
| Example | `examples/asm/ex1_dim.asm` |

### BLOADST — 01:FFAF (E8E3h) and BSAVEST — 01:FFB8 (EAAAh): cassette statements, tokens 16h and 20h

| | |
|---|---|
| Syntax | `BLOAD ["name"]`, `BLOAD? ["name"]` (verify), `BLOAD M ["name"][;addr]`; `BSAVE ["name"][,"password"]`, `BSAVE M ["name";]start,end` (the keyword table at 01:D282h names tokens 16h/20h BLOAD/BSAVE) |
| What they do | IORESET, clear the header buffer 7C80h (EB9Eh); type byte 7C80h = 02h BASIC program or 01h machine code (`M`); then the tape code shared with CLOAD/CSAVE (01:FF37–FF3D, chapter 6.9). With a password set (79D9h bit 4) BSAVE skips the statement (Cy = 0) |
| Status | read from code: the cassette is not emulated |

### INPUTST — 01:FFDC (CE85h): INPUT statement, token 61h

See chapter 4.4. Program-only statement (flags 81h). The keyboard form prepares the prompt and hands control to the main loop; 00:9BF0h calls it again after RETURN. That form is **not for custom code**. The file form `INPUT #n, var[, var…]` (01:F2DFh) works from custom code. It reads one line and splits it at commas. Tested in `examples/asm/ex1_lninput.asm`: `INPUT #3,B$,C$` on `AB,CD` gives `AB` and `CD`.

PRINT (01:FFD9 → CC33h) is in chapter 3.9 (not for custom code), and the ANS key (01:FFE2 → C4D6h) in chapter 9.1.

**Helpers without a caller**

### KEYHALT — 01:FFBB (C3EBh): sleep until a key is pressed

| | |
|---|---|
| How to call | far call 01:FFBB |
| What it does | DI; port 11h = FFh, port 12h = 03h (every keyboard strobe line on, so any key raises the key interrupt); EI; HALT. After the interrupt: DI, port 12h = C0h, port 11h = 00h |
| Outputs | AF preserved. **Returns with interrupts disabled**: put an `EI` after it. The key is not read: call GETCHR or INKEY next |
| Notes | Any enabled interrupt ends the HALT, the 1 s timer included. No caller in the ROM |
| Status | tested (key A: returns, then GETCHR gives 41h) |
| Example | `examples/asm/ex1_keyhalt.asm` |

### NUMCOPY — 01:FFE8 (DB36h): copy an integer literal

| | |
|---|---|
| How to call | far call 01:FFE8 |
| Inputs | HL = source text; DE = output (the output must not cross a 256-byte page) |
| What it does | sets 7F33h bit 1 and parses at HL with NUMLIT (BE4Dh). With that bit set, NUMLIT reads **digits only**: spaces between digits are skipped, `.` and `E` stop it. The characters read are then copied to (DE): spaces are dropped and letters upper-cased (01:DDA4h). If nothing was read, nothing is copied, except that a `.` at HL is copied alone (HL then moves past it) |
| Outputs | X (7F10h) = the value; HL = next source character; DE = next output byte; A = last character copied; Cy = 0. If E wraps to 00h it stops with Cy = 1, A = 0 |
| Notes | Siblings used by TOKENIZE: 01:DB45h (`&H` literals, HEXVAL) and 01:DB4Fh (decimal literals, STR2NUM). This integer variant has no caller |
| Status | tested (`1 2.5` → `12`, X = 12, HL on `.`; `X` → nothing) |
| Example | `examples/asm/ex1_numcopy.asm` |

**System entries (not for custom code, except FFCD)**

### TOBASIC — 01:FFCD (C289h): back to the BASIC prompt

| | |
|---|---|
| How to call | `JP BASMODE` (BD48h), which maps bank 01h (94A1h) and jumps here. `FAR 01FFCDh` does the same |
| What it does | SP = 7FFEh, IORESET (closes files and devices), 7901h bit 1 set, **MODEFLAGS (7902h) = 40h (RUN mode, also when called in PRO mode)**, 7904h bits 5–6 cleared (STAT, PRINT=LPRINT), 7F10h–7F27h = spaces. Then SP = 7FFEh again and RUNLOOP (BFB8h): `RUN MODE` and the `>` prompt. Never returns |
| Callers | BD48h; 00:9AA3h (after the mode keys); 00:A221h (BASE-N load failed) |
| Status | tested from PRO mode (`RUN MODE`, `>`, 7902h = 40h) |
| Example | `examples/asm/ex1_tobasic.asm` |

### Cold start — 01:FFFA (C000h), restart — 01:FFFD (C0CCh), and 01:FFA6

| Vector | What it does (read from code) |
|---|---|
| FFFA → C000h | **Hardware cold start.** Reached only from 00:93ADh (IM 1, DI, bank 01h, port 15h bit 6 cleared, `JP FFFAh`), which nothing references. SP = 7FFEh. Initialises ports 1Ah, 7Bh/7Ah, 69h, 16h, 1Bh, 11h, 12h and 1Eh. Reads port 1Dh twice and goes to 8E55h (BCD6h) when bit 0 is set in both reads. Tests RAM at 7F40h with 5Ah. If that fails, it maps 8000h–BFFFh externally (port 19h bit 6) and looks for the 17-byte signature `MACHINE LANGUAGE` + C3h at 8000h: found, it jumps to 8010h; else bank 1 and BCD6h. If RAM is good: LCD init (BFD6h, BFD3h). If the power-off marker at 7F20h–7F27h is missing, it rebuilds page 0 (0000h = `JP BFF4h`, 0003h–003Fh cleared, `RET` at 08h, 10h, … 38h, then 0038h = `JP BC37h`). Then the restart below |
| FFFD → C0CCh | **Restart**: what 0000h → BFF4h → 93BFh does (chapter 2, 4.10). SP = 7FFEh, push 0, BUSY symbol, HWINIT; resets ports 73h/74h, 60h, 67h, 68h, 65h, 66h, 6Bh, 61h; 007Fh = FFh. Then the power-off marker decides: warm start into BASIC, or `MEMORY CLEAR O.K.?`. Also reached through 01:C09Ah. Never use it to leave a program: use BASMODE |
| FFA6 → 0000h | `JP 0000h`, an unused slot. Calling it restarts like JP 0000h. 00:A6DAh holds `CALL FFA6h` next to `CALL FFA3h` (NEW) and `CALL FFA9h` (LIST); no reference to that code was found |

### Complete table, bank 01h FFA6h–FFFDh

| Vector | Target | Name | Meaning | Status |
|---|---|---|---|---|
| FFA6 | 0000 | — | `JP 0000h` (unused slot, restarts) | read from code, not for custom code |
| FFA9 | C8C8 | LISTST | LIST statement (14h), PRO mode → LISTCMD | tested |
| FFAC | E488 | LLISTST | LLIST statement (15h) | tested (no printer) |
| FFAF | E8E3 | BLOADST | BLOAD statement (16h), cassette | read from code |
| FFB2 | E043 | RENUMST | RENUM statement (17h), PRO mode → RENUM | tested |
| FFB5 | E3E9 | DELETEST | DELETE statement (1Bh), PRO mode | tested |
| FFB8 | EAAA | BSAVEST | BSAVE statement (20h), cassette | read from code |
| FFBB | C3EB | KEYHALT | HALT until a key interrupt, returns DI | tested |
| FFBE | E037 | TRONST | TRON (2Ch): 7F36h bit 2 = 1 | tested |
| FFC1 | E03D | TROFFST | TROFF (2Dh): 7F36h bit 2 = 0 | tested |
| FFC4 | DF92 | DIMST | DIM statement (30h) | tested |
| FFC7 | E5DA | LPRTEXT | print text IX+1 (0Dh end) on the printer, 24 per line | tested (no printer) |
| FFCA | E452 | DELLINES | delete a range of lines (IOCS BB3E) | see ch. 6.3 |
| FFCD | C289 | TOBASIC | RUN-mode prompt, SP reset (BASMODE BD48 target) | tested |
| FFD0 | E6AA | PRTLINE | print 24 characters from 7F10h (IOCS BDE1) | see ch. 6.5 |
| FFD3 | EA80 | SIOERR | driver code → BASIC error (IOCS BB53) | see ch. 6.7 |
| FFD6 | FE57 | COMEOF | EOF(COM) (IOCS BBDD) | see ch. 7.3 |
| FFD9 | CC33 | PRINTST | PRINT statement (60h) | see ch. 3.9 |
| FFDC | CE85 | INPUTST | INPUT statement (61h) | see ch. 4.4 |
| FFDF | CAB1 | LPRINTST | LPRINT statement (64h) | tested (no printer, LPRT:) |
| FFE2 | C4D6 | ANSKEY | ANS key: recall 79A0h into the input line | see ch. 9.1 |
| FFE5 | D898 | LN2BUF | line → 7C00h in editor form (IOCS BBC8) | see ch. 8.3 |
| FFE8 | DB36 | NUMCOPY | copy an integer literal to a token buffer | tested |
| FFEB | FDFE | COMISOPEN | is the COM channel open (IOCS BB44) | see ch. 7.3 |
| FFEE | E671 | PRTINIT | printer handshake (IOCS BEAD) | see ch. 6.5 |
| FFF1 | E658 | PRTOPEN | check 11-pin free, then PRTINIT (IOCS BEB3) | see ch. 6.5 |
| FFF4 | D8FB | TOKENIZE | BASIC line cruncher (IOCS BEE3) | see ch. 6.3 |
| FFF7 | CFE1 | TOKTXT | tokenise a TEXT line (IOCS BEE9) | see ch. 6.3 |
| FFFA | C000 | COLDSTART | hardware cold start | read from code, not for custom code |
| FFFD | C0CC | RESTART | restart (0000h → BFF4h → here) | read from code, not for custom code |

### Second table, bank 01h FF0Eh–FF2Fh

A second `JP` run just before the main table. FF11, FF14, FF1A and FF2F are IOCS targets. FF0E is the LNINPUT statement (token 63h, flags 81h: program only). FF23, FF26 and FF29 are called directly from bank 0 while bank 01h is mapped. FF2C has no caller.

### LNINPUTST — 01:FF0E (CE7Dh): LNINPUT statement, token 63h

| | |
|---|---|
| How to call | far call 01:FF0E; IX = argument − 1 |
| Syntax | `LNINPUT #n, var$` (n = 1 COM, 2 or 3 a RAM file opened FOR INPUT) |
| What it does | sets 7777h = 0Fh and enters INPUT (01:CE89h). The `#` form goes to the file input code (01:F2DFh) and reads a **whole line, commas included**, into the string variable. Without `#` the 7777h bit 0 test gives error 10h: there is no keyboard LNINPUT |
| Errors | 10h no `#`, bad n or missing comma; file errors from the stream code (e.g. 85h not open) |
| Status | tested: `LNINPUT #3,A$` on `HI, YO` CR LF → A$ = `HI, YO`; `LNINPUT A$` → 10h |
| Example | `examples/asm/ex1_lninput.asm` |

### AUTOSTART — 01:FF23 (C39Fh): RUN-mode autostart hook

| | |
|---|---|
| Caller | RUNLOOP (00:961Ah) at 00:9635h, so it runs each time BASIC shows the RUN-mode prompt: BASMODE, the mode keys, after power on |
| What it does | Looks for the 17-byte signature `MACHINE LANGUAGE` + C3h (stored at 01:C3DAh) in two places:<br>1. With port 19h bit 6 set (external memory at 8000h) and `OUT 69h,1`, at 8000h. If found, it drops its return address and jumps to **8010h**.<br>2. Else it writes port 19h = 01h (internal ROM) and runs SETBANK with A = 1. Then it looks at **0040h** in RAM. If found, it drops its return address and jumps to **0050h**, the C3h byte, which is a `JP` to the program.<br>Not found: returns |
| Use | The `AUTOSTART addr` / `AUTOSTOP` macros do this ([macros: leaving the program](macros.md#leaving-the-program)). Write `MACHINE LANGUAGE` at 0040h–004Fh and `C3 lo hi` at 0050h. The program then starts by itself whenever BASIC reaches its prompt, with bank 01h mapped and SP near 7FFEh. Clear 0040h in the program, or it runs again at every prompt. End it with `JP BASMODE` |
| Status | tested: the signature written, `JP BASMODE`, the hook ran, cleared 0040h and printed |
| Example | `examples/asm/ex1_autostart.asm` |

### EDSHOWAT — 01:FF26 (C93Ch): show a program line in the editor

| | |
|---|---|
| How to call | far call 01:FF26 |
| Inputs | (LINEPTR 7F3Ah) = the program line; 792Bh/792Ch = column/row where the line starts on screen |
| What it does | sets 796Eh bit 0 and lists the line into INBUF with LISTLINE (`20:PRINT A`). 7925h = end index; 7924h = cursor at the end. Then EDROWTAB (C = 22) and EDCURROW. If the cursor row is ≥ 5 the line starts at the top (792Bh = 0); otherwise the screen scrolls up (SCROLL) while the line would pass row 5. It prints the line, then blanks the rows after its last row |
| Outputs | screen; 7C00h = the listed line; 7924h, 7925h; 7929h/792Ah = cursor column/row; 7923h = last row used. Cy is not meaningful (1 in the test) |
| Destroyed | all registers |
| Caller | 00:B3F5h (PRO-mode editor, after 79DAh bits are set). EDSHOWLN (01:FFA0 = D5D3h) is the larger version of the same job |
| Status | tested (line 20 on row 2: `20:PRINT A`, row 3 blanked, 7924h = 7925h = 0Ah, 7923h = 2) |
| Example | `examples/asm/ex1_showln.asm` |

### EDENTERLN — 01:FF29 (C9AAh): start editing a listed line (read from code)

Caller: 00:B345h, the first cursor key on a line listed in PRO mode (79DAh bit 2), after setting 79DAh bit 5 (edit mode).
- 792Ch = 0, then EDSCROLL (D693h) with A = 0.
- The cursor goes past the line number in INBUF: to the first space, or past the digits in TEXT mode (7902h bit 3).
- With key 7906h = 1Dh it stays one position left.
- 79E8h = the character under the cursor, 7924h = its index, 7929h/792Ah from BUF2XY (BC4Fh), 796Fh = the column.

Editor state only: **not for custom code**.

### DELLNRANGE — 01:FF2C (E3F9h): DELETE without the checks

| | |
|---|---|
| How to call | far call 01:FF2C; IX = argument − 1 as for DELETE (`n`, `n-`, `-m`, `n-m`); RUNFLAGS bit 1 set |
| What it is | the DELETE statement (01:FFB5) entered after its PRO-mode (12h) and password tests. It works in RUN mode and on a protected program. An empty program still returns Cy = 0 doing nothing |
| Errors | 40h missing line, 44h m < n (the program is unchanged), 10h syntax |
| Status | tested in RUN mode: `30-10` → 44h; `20-` deletes lines 20 and 30, BASEND = 2023h. No caller in the ROM |
| Example | `examples/asm/ex1_delnochk.asm` |

### Complete table, bank 01h FF0Eh–FF2Fh

| Vector | Target | Name | Meaning | Status |
|---|---|---|---|---|
| FF0E | CE7D | LNINPUTST | LNINPUT #n, var$ (63h) | tested |
| FF11 | D7FD | EDREDRAW | list the lines after (7F3Ah) on the rows below (IOCS BC61) | see ch. 7.4 |
| FF14 | D693 | EDSCROLL | editor: scroll to previous/next line (IOCS BBBC) | see ch. 7.4 |
| FF17 | 0000 | — | `JP 0000h` (unused) | not for custom code |
| FF1A | C9A4 | CLRBELOW | blank rows (7923h)+1…5 (IOCS BB8C) | see ch. 3.2 |
| FF1D | 0000 | — | `JP 0000h` (unused) | not for custom code |
| FF20 | 0000 | — | `JP 0000h` (unused) | not for custom code |
| FF23 | C39F | AUTOSTART | RUN-prompt autostart: signature at 8000h (ext.) or 0040h → JP 8010h / 0050h | tested |
| FF26 | C93C | EDSHOWAT | list line (7F3Ah) into INBUF and show it at (792Bh) | tested |
| FF29 | C9AA | EDENTERLN | enter edit mode on a listed line, cursor after the number | read from code |
| FF2C | E3F9 | DELLNRANGE | DELETE without PRO-mode/password checks | tested |
| FF2F | E053 | RENUM | RENUM command (IOCS BB98) | see ch. 8.3 |

## 10.2 Bank 02h (math, functions, strings)

Bank 02h holds the BASIC interpreter's run-time half: the BCD math core, the function table at 02:E5DCh (chapter 5.10), the evaluator, variables, the string functions and many statement handlers. Its table of 95 `JP` vectors runs from FEE3h to FFFDh. Fifty-six of them are reached through IOCS far-call stubs and are already documented under their IOCS names (chapters 3–6 and 9). POINT (FF52h) and LOCATE (FF61h) are in chapters 3.10 and 3.9. This section covers the rest.

All vectors are far calls: `FAR v` or an `FSTUB v` stub, with v = 02xxxxh. The `V_xxx` names are defined in `g850.inc`. Values in X are packed (chapter 5.2). Errors are returned as Cy = 1 plus the code in ERRCODE (7F34h). The statement handlers take **IX = the byte before the argument text**. The text ends with 0Dh or `:`, and any keywords in it must be tokens (`FEh xx`).

**How the callers were found:**
- **Far-call stubs** (`CALL BB6Bh/BB3Bh/BC85h/93CBh` + 02h + address) in all banks. Bank 12h has stubs for FEE3, FEE6, FF01 and FF04 (12:C52Bh–C543h; the FF01 stub is never called), and bank 13h calls FEE3 and FEE6 (13:E5DCh, E5E2h). Bank 08h calls DEGREE, RADIAN and GRAD (stubs 08:CC5Bh–CC67h); bank 10h has a copy of these stubs at 10:C054h that nothing calls.
- **The statement table** (00:B039h + 3·token, low bits of the flag byte = bank 02h). It covers RUN 10h, CONT 12h, RANDOMIZE 25h, DEGREE 26h, RADIAN 27h, GRAD 28h, WAIT 2Ah, GOTO 2Bh, OUT 45h, ON 55h, LET 58h, END 5Ah, STOP 5Ch, READ 5Dh, GOSUB 62h, RETURN 65h and RESTORE 66h. CLEAR, CLS, LOCATE, REM and DATA also go through this table, to FF8B, FF5E, FF61, FFEE and FF7C.
- **Direct `CALL FFxxh` from bank 0 after 94ACh** (which maps bank 2):
  - 00:95CAh → FEFB (BASIC `CALL #R,`);
  - 00:977Bh → FF13 (the RUN-mode calculator);
  - 00:A716h → FF16;
  - 00:A8E8h → FF1F;
  - 00:A4C9h → FF22;
  - 00:AB2Fh → FF37.

  The other direct calls in bank 0 to FF34h, FF43h, FF55h, FF67h–FF82h and FFC7h are made while bank 01h is mapped. They reach bank 01h's own vectors (chapter 9, 10.1).
- **No caller:** FEE9, FEEF and FF01 are reached only through the function table, at their real addresses (the bank-12h stub for FF01 is never called).

### Summary

| Vector | Name | Meaning | Status |
|---|---|---|---|
| **Numbers and functions** | | | |
| 02:FEE3 | DMS2DEG | dd.mmss → decimal degrees, no checks | tested |
| 02:FEE6 | DEG2DMS | decimal degrees → dd.mmss, no checks | tested |
| 02:FEE9 / FF04 | DMS / DEG | the DMS and DEG functions (02:C11B / 02:C0F9, chapter 5.6) | tested |
| 02:FEEF / FF01 | HEX$ / VAL | the HEX$ and VAL functions (02:F664 / 02:F35D, chapter 5.10) | see ch. 5.10 |
| 02:FF13 | APPLYOP | apply a function token or operator code to X (and the stack) | tested |
| 02:FF16 | PRTVALF | PRTVAL with the format given in 7F0Eh/7F3Ch | tested |
| 02:FF1F | HEXMANT | hex-digit mantissa (from `&H` parsing) → number | tested |
| 02:FF37 | MANTRND | round the mantissa of X to 11 − A digits | tested |
| **Variables** | | | |
| 02:FF22 | ASSIGN | evaluate at IX+1 and store into the variable at IY+1 | tested |
| 02:FF6D | LETST | LET statement | tested |
| **Statements usable from custom code** | | | |
| 02:FF40 / FF43 / FF46 | DEGREEST / RADIANST / GRADST | set the angle unit | tested |
| 02:FF49 | WAITST | WAIT [n] | tested |
| 02:FF3D | RANDOMST | RANDOMIZE | tested |
| 02:FF5B | OUTST | OUT n / OUT port,value | tested |
| 02:FF82 | RESTOREST | RESTORE [line] | tested (no argument) |
| 02:FEFB | CALLR | the end of `CALL #R,address`: call with the expansion ROM mapped | tested (control flow) |
| **Program control (not for custom code)** | | | |
| 02:FF4F / FF70 | RUNST / CONTST | RUN, CONT | read from code |
| 02:FF4C / FF7F / FF64 | GOTOST / GOSUBST / RETURNST | GOTO, GOSUB, RETURN | read from code |
| 02:FF67 | ONST | ON … GOTO/GOSUB | read from code |
| 02:FF73 / FF76 | ENDST / STOPST | END, STOP | read from code |
| 02:FF79 | READST | READ | read from code |
| 02:FF19 FF25 FF31 FF34 FF3A FF55 FF58 FFC7 | — | `JP 0000h`: unused | read from code |

### Numbers and functions

### DMS2DEG — 02:FEE3 (C112h) and DEG2DMS — 02:FEE6 (C141h)

| | |
|---|---|
| How to call | far call 02:FEE3 / 02:FEE6 |
| Inputs | X, packed. DMS2DEG: dd.mmss (minutes and seconds as decimal digits, e.g. 30.5230 = 30°52′30″). DEG2DMS: decimal degrees |
| Outputs | X, packed, sign kept. DMS2DEG: 30.5230 → 30.875, −3.05230 → −3.089722222. DEG2DMS: −30.875 → −30.5230, 3.0875 → 3.0515 |
| Destroyed | X, Y, AF, BC, DE, HL |
| Notes | These are the conversion cores (UNPACKX, 02:CF61h or 02:CF35h, PACKX) of DEG and DMS. They have no checks: they do not test the DMS flag, have no range limit (DEG and DMS give error 33h for \|X\| ≥ 10000) and do not validate the digits (1.63 → 2.05). The result keeps 12 digits, so round it with ROUND10 before you display it. Callers: banks 12h and 13h |
| Status | tested |
| Example | `examples/asm/ex2_dms.asm` |

### DMS — 02:FEE9 (C11Bh) and DEG — 02:FF04 (C0F9h)

These are the vectors of the DMS and DEG functions (tokens 9Ch and 9Bh), whose real addresses are given in chapter 5.6. They are documented here for the DMS flag (sign-nibble bit 2):
- **DMS** of a plain number only sets the flag; the value stays the same (2.5 → `00 04 25 …`). DMS of a value that already has the flag converts it with DEG2DMS and keeps the flag.
- **DEG** of a flagged value only clears the flag. DEG of a plain value converts it with DMS2DEG.
- Both return Cy = 1 and ERRCODE 33h when \|X\| ≥ 10000. Tested, `examples/asm/ex2_dms.asm`.

In `g850.inc` the vectors are `V_DMSFN` (02FEE9h) and `V_DEGFN` (02FF04h). `V_DEG` (02C0F9h) and `V_VAL` (02F35Dh) are the real addresses of DEG and VAL, the targets of FF04 and FF01. Far-calling either name runs the same code.

### APPLYOP — 02:FF13 (E4FBh): apply a function or operator by its code

| | |
|---|---|
| How to call | far call 02:FF13 |
| Inputs | A = code; X = the argument or right operand. Binary operators take the left operand from the evaluator stack (EVALSP 79F5h, chapter 5.6) and pop it |
| Codes | 80h–F3h: functions through the table at 02:E4DCh, indexed by 2 × token (token 80h is at E5DCh) (string functions need a string in X). `+` 2Bh (numbers or strings), `-` 2Dh, `*` 2Ah, `/` 2Fh, `^` 5Eh, `\` 5Ch, MOD C6h, AND A1h, OR A2h, XOR A5h. Comparisons `<` 3Ch, `=` 3Dh, `>` 3Eh, `>=` 61h, `<=` 62h, `<>` 63h. 64h unary plus, 65h unary minus |
| Outputs | X. 7F0Ah = the code |
| Errors | 10h: an operator with an empty stack, or an unknown code. 90h: wrong type (LEN of a number, a string to SQR). The function's own errors |
| Notes | This is the evaluator's "apply" step. The RUN-mode calculator uses it to apply a pending function key to the displayed number (00:977Bh). It calls most functions by token, including REC/POL (set EVALARGC). Its table at 02:E4DCh marks MID$, LEFT$, RIGHT$, NCR, NPR, PI and FRE with 0200h, and INKEY$ and INP with 0000h: these give error 10h. BASIC calls the multi-argument ones directly at `)` (02:DFB5h). The BFN/BFNN macros ([macros: numbers and expressions](macros.md#numbers-and-expressions)) handle this |
| Status | tested: SQR 16 = 4, 10 − 3 = 7, 2^10 = 1024, 5 < 3 = 0, unary − 3 = −3, `+` with an empty stack → 10h, LEN of a number → 90h |
| Example | `examples/asm/ex2_applyop.asm` |

### PRTVALF — 02:FF16 (EF47h): PRTVAL with an explicit format

| | |
|---|---|
| How to call | far call 02:FF16 |
| Inputs | X; the format in **7F0Eh** (flags: 08h exponent, 20h comma), **7F0Fh** (number of `#` before the point), **7F3Ch** (decimals + 1, 0 = free format), 7F3Dh. These have the same meaning as USING's 79F8h–79FBh |
| Outputs | 25 characters at 7A80h, decimal point at 7A8Bh, exactly as PRTVAL (chapter 5.8). 12345 free format → `12345.000000000`; π with 7F0Fh = 3, 7F3Ch = 3 → `  3.14` (truncated); with 7F0Eh = 08h → `3.14E 00` |
| Notes | PRTVAL (BF85h = 02:EF33h) copies 79F8h–79FBh into 7F0Eh/7F3Ch and continues here, so this entry formats without touching the USING setting. The RUN-mode calculator uses it with a zero format (00:A705h). The sticky exponent flag 79DFh bit 0 is honoured, so clear it first (chapter 5.8) |
| Pitfall | PRTVAL swaps IX with (7F38h) at both ends. This entry skips the first swap, so on return **IX = the old (7F38h)** and (7F38h) = the routine's internal pointer. Save IX yourself |
| Status | tested |
| Example | `examples/asm/ex2_prtfmt.asm` |

### HEXMANT — 02:FF1F (C15Ch): hex-digit mantissa to number

| | |
|---|---|
| How to call | far call 02:FF1F |
| Inputs | X in the form HEXVAL's digit loop builds it: 7F10h = 0; 7F11h high nibble = number of digits − 1; up to 10 hex digits as nibbles from the high nibble of 7F12h. **(7F38h)** = a text pointer (see Notes) |
| Outputs | packed X = the signed 40-bit value: FF → 255, ABCD → 43981, FFFFFFFFFF (10 digits) → −1. Cy = 0 |
| Notes | This is function token 85h and the second half of HEXVAL (BD42h). It swaps IX with (7F38h) and skips a `.` and the `0`s after it in that text, so `&HFF.00` reads as FF. (7F38h) is left after them. IX itself is restored. Point (7F38h) at harmless text such as a 0Dh. Also used by the evaluator (02:DBFAh) and the calculator (00:A8E8h) when 79D8h bit 4 marks a pending hex value. For text input, HEXVAL is simpler |
| Status | tested |
| Example | `examples/asm/ex2_hexmant.asm` |

### MANTRND — 02:FF37 (C45Ch): round the mantissa to 11 − A digits

| | |
|---|---|
| How to call | far call 02:FF37 |
| Inputs | X (packed or unpacked: only 7F12h–7F17h are used); A = 0–0Ah, keep 11 − A digits (A = 1: 10 digits) |
| Outputs | the 12-digit mantissa rounded half up (the sign is ignored) and the dropped digits zeroed: 1.2345678905\|6 with A = 1 → 1.234567891; A = 7 → 1.235. The exponent is not changed. **Cy = 1 if the rounding carries out of the first digit** (9.99…), and the mantissa is then 0: the caller must write 1 and add 1 to the exponent. ERRCODE is not used |
| Pitfall | It also zeroes 7 bytes after the last byte it keeps, which runs into Y (7F18h…) |
| Notes | The RUN-mode calculator uses it for exponent display with A = 0Bh − (79FAh) (00:AB2Fh). For ordinary rounding use ROUND10 (chapter 5.2) or FN_MDF |
| Status | tested |
| Example | `examples/asm/ex2_mantrnd.asm` |

### Variables

### ASSIGN — 02:FF22 (EC59h): evaluate and store into a variable

| | |
|---|---|
| How to call | far call 02:FF22 |
| Inputs | IY = value address − 1 and 7F33h as VARADDRP (BEA1h, chapter 5.13) leaves them; IX on the `=` (EVAL starts at IX + 1). For a dynamic string variable `AB$`, B = its capacity (16) |
| Outputs | the variable holds the value. A number is stored as 8 bytes. A fixed `A$`–`Z$` gets F5h + up to 7 characters. A dynamic string is copied up to B characters, with a 00h after it if shorter. IX on the last character evaluated |
| Errors | EVAL's errors; 90h on a type mismatch (`D="X"`) |
| Destroyed | all registers, X, Y, the string buffer; SAVEANS (BE47h) is called, so the result slots 79A0h (the ANS key's value) and 79C8h change |
| Notes | Uses 79EBh (IY) and 79EDh. LET and bank 0 (00:A4C9h, on text in the input buffer 7C00h) call it |
| Status | tested (`D=B+1` → 7; `D="X"` → 90h) |
| Example | `examples/asm/ex2_let.asm` |

### LETST — 02:FF6D (EC2Bh): LET statement, token 58h

| | |
|---|---|
| How to call | far call 02:FF6D; IX = text − 1 |
| What it does | Sets 7F33h bit 1 (create), runs VARADDRP, expects `=`, runs ASSIGN, and repeats after a `,`: `B=2*3,C$="HI"` |
| Outputs | Cy = 0; IX before the terminator |
| Errors | 10h no `=`; others as ASSIGN |
| Status | tested (B = 6, C$ = `F5 48 49 00…`) |
| Example | `examples/asm/ex2_let.asm` |

### Statements usable from custom code

### DEGREEST — 02:FF40 (EEB3h), RADIANST — 02:FF43 (EEABh), GRADST — 02:FF46 (EEAFh): tokens 26h, 27h, 28h

| | |
|---|---|
| How to call | far call; no argument (IX is not read) |
| What it does | ANGLE (7903h) bits 4–6 = 60h (DEGREE), 10h (RADIAN) or 30h (GRAD); the other bits are kept. Then SYMREDRAW (BFE8h) updates the DEG/RAD/GRAD symbol |
| Outputs | Cy = 0 |
| Notes | This is the safe way to change the angle unit for the trigonometric functions (chapter 5.5). Bank 08h calls these (bank 10h only has unused stubs) |
| Status | tested |
| Example | `examples/asm/ex2_stmts.asm` |

### WAITST — 02:FF49 (E9C2h): WAIT statement, token 2Ah

| | |
|---|---|
| How to call | far call 02:FF49; IX = text − 1 |
| What it does | No argument (only spaces before `:` or 0Dh): sets 79D8h bit 2 (PRINT waits for a key). With an expression: FTOUINT, GWAIT (79E5h) = n, clears 79D8h bit 2 |
| Errors | EVAL's; 33h out of 0–65535 |
| Status | tested (`300` → 79E5h = 012Ch; no argument → bit 2 set) |
| Example | `examples/asm/ex2_stmts.asm` |

### RANDOMST — 02:FF3D (EA26h): RANDOMIZE statement, token 25h

| | |
|---|---|
| How to call | far call 02:FF3D; IX is not read |
| What it does | Builds a new RND seed at **7A78h–7A7Fh** (8-byte BCD, used by RND 02:C14Ah) from the old seed and the 2-byte BCD counter at **7A9Ch** (GETKEY's tick event 7Ch advances it; it survives power-off) |
| Destroyed | X, Y, the math work registers |
| Notes | The result is deterministic: the same seed and counter give the same RND sequence. To get a repeatable sequence, write a fixed seed to 7A78h instead |
| Status | tested (same seed and counter → same RND 0.5; counter + 1 → different) |
| Example | `examples/asm/ex2_random.asm` |

### OUTST — 02:FF5B (FA10h): OUT statement, token 45h

| | |
|---|---|
| How to call | far call 02:FF5B; IX = text − 1 |
| `OUT n` | n = 0–7 (one digit, else 10h). Only when the 11-pin interface is in pin mode (port 60h bits 0–1 = 0, else error 72h). Port 18h = (18h AND 7Ch) + n bit 2 → bit 0, n bit 1 → bit 1, n bit 0 → bit 7. This is the same mapping as PINSET (chapter 4.9); bit 7 also drives the buzzer |
| `OUT p,v` | `OUT (C),A` with BC = p (FTOUINT) and A = v (0–255) |
| Status | tested (`OUT 6` → port 18h bits 0–1 set; `OUT 24,0` clears them; `OUT 8` → 10h) |
| Example | `examples/asm/ex2_out.asm` |

### RESTOREST — 02:FF82 (E841h): RESTORE statement, token 66h

| | |
|---|---|
| How to call | far call 02:FF82; IX = text − 1 |
| What it does | No argument: DATAPTR (79FEh) = (BASSTART) + 3, the length byte of the first line (its body starts one byte later). With a line reference: PARSELREF and GOTOLINE (chapter 8.3), DATAPTR = that line. Both set 79D8h bit 1, so the next READ searches for a DATA statement from there |
| Errors | 40h line not found, 10h |
| Status | tested without an argument |
| Example | `examples/asm/ex2_stmts.asm` |

### CALLR — 02:FEFB (FB39h): the end of `CALL #R,address`

| | |
|---|---|
| How to call | far call 02:FEFB; the routine address in **(7F18h)** |
| What it does | Saves IX in 79B5h. Sets port 19h = (19h AND 0Fh) OR 40h, which maps the **expansion ROM** over 8000h–BFFFh; then OUT 69h,2. Jumps to (7F18h) with a return address on the stack. When the routine returns, it writes port 19h = 02h (internal ROM back) and calls SETBANK (BB4Ah) with A = 2 |
| Notes | BASIC reaches it through an undocumented form of CALL: `CALL #R,address` (00:9555h: `#` followed by `R` = 52h instead of a bank number). The routine runs **without bank 0** on real hardware, so it must not call IOCS entries, far-call stubs or RST handlers in bank 0 |
| Status | tested on rt850 for the control flow only (rt850 has no expansion ROM): the routine runs, port 19h is written, 79B5h = IX |
| Example | `examples/asm/ex2_callr.asm` |

### Program control (not for custom code)

These handlers change the interpreter's run state: the jump request in RUNFLAGS (7F36h), the stop and end flags in 7F35h, the GOSUB stack and the current line (7F3Ah). The statement loop acts on that state after the handler returns. Called from custom code they set flags that nothing acts on, or that take effect when control is back in BASIC. Everything here is read from code. Error 12h means "RUN mode only" (7902h bit 6).

| Vector | Statement | Read from code |
|---|---|---|
| 02:FF4F (E768h) | RUN [line], token 10h | RUN mode only (12h). It finds the start line, then resets the run state: 79D8h/79D7h/79D9h flags, WAIT 0, IORESET (BD51h), USINGSAVE (BF8Bh), DATAPTR = first line. It then starts the program through the GOTO tail |
| 02:FF4C (E7CFh) | GOTO, token 2Bh | RUN mode only. PARSELREF + line lookup (02:EBB7h), then the GOTO tail 02:E7DEh. In a program it sets 7F36h bit 3 (jump to (7F3Ah)). In direct mode (7F36h bit 1) it sets bit 4, clears the stacks (79F3h = 50A6h), USINGEND and starts the program |
| 02:FF7F (E808h) | GOSUB, token 62h | as GOTO, and first pushes the return position on the GOSUB stack: 2 bytes at 7900h + (79F4h), 79F4h += 2, from 50h. More than 10 levels gives error 50h |
| 02:FF64 (E829h) | RETURN, token 65h | pops the GOSUB stack into 7F3Ah (empty, 79F4h = 50h: error 51h) and takes the GOTO tail |
| 02:FF67 (F243h) | ON expr GOTO/GOSUB, token 55h | EVAL + FTOBYTENZ (0 or > 255 falls through), expects `FE 2B` (GOTO, 7F36h bit 7 set) or `FE 62` (GOSUB), and skips to the n-th line reference |
| 02:FF70 (E8FEh) | CONT, token 12h | RUN mode only; error 13h unless a stopped program can continue (7F35h bit 4). It resumes from 7AA2h (7F38h = 7F3Ah = (7AA2h)) |
| 02:FF73 (E9AEh) | END, token 5Ah | no argument allowed. IORESET, 7F35h bit 4 cleared (no CONT), 7F36h bit 5 set (end request), PRTFLUSH (BE05h) |
| 02:FF76 (EEA4h) | STOP, token 5Ch | sets 7F35h bit 5 (stop request): the statement loop stops after this statement and CONT can continue |
| 02:FF79 (E863h) | READ var[,var…], token 5Dh | like LET (VARADDRP with create), but the value comes from DATAPTR (79FEh). When 79D8h bit 1 is set it first searches for the next `FE 5E` (DATA). Item parser 02:ECBAh; no more data gives error 53h |

### The `JP 0000h` entries

FF19, FF25, FF31, FF34, FF3A, FF55, FF58 and FFC7 contain `JP 0000h`. No far-call stub in any bank names them with bank 02h, and they are not in the statement table. The bank-0 direct calls to FF34h, FF55h and FFC7h (00:9FB1h, 00:950Dh, 00:AA77h) run with bank 01h mapped, where those vectors are TOKLINE, PINRESET and LPRTEXT. These eight are unused, and calling them restarts the machine.

### Complete table, bank 02h FEE3h–FFFDh

| Vector | Target | Name | Meaning | Status |
|---|---|---|---|---|
| FEE3 | C112 | DMS2DEG | dd.mmss → degrees, no checks | tested |
| FEE6 | C141 | DEG2DMS | degrees → dd.mmss, no checks | tested |
| FEE9 | C11B | DMS | DMS function (sets the DMS flag) | tested |
| FEEC | EC11 | SKIPEOL | skip to the end of the line (IOCS BBD7) | see ch. 5.15 |
| FEEF | F664 | HEX$ | HEX$ function | see ch. 5.10 |
| FEF2 | FB8C | PINSET | 11-pin outputs (IOCS BC91) | see ch. 4.9 |
| FEF5 | FB63 | PINGET | 11-pin inputs (IOCS BC97) | see ch. 4.9 |
| FEF8 | F98D | PRTBYTE | bit-banged printer byte (IOCS BCB2) | see ch. 6.5 |
| FEFB | FB39 | CALLR | `CALL #R,addr`: call (7F18h) with the expansion ROM mapped | tested (control flow) |
| FEFE | E0F0 | HEXVAL | hex text → X (IOCS BD42) | see ch. 5.8 |
| FF01 | F35D | VAL | VAL function | see ch. 5.10 |
| FF04 | C0F9 | DEG | DEG function (clears the DMS flag or converts) | tested |
| FF07 | F627 | GET2INT | parse `(x,y)` (IOCS BC3A) | see ch. 8.1 |
| FF0A | C093 | FCOS | COS (IOCS BBAA) | see ch. 5.4 |
| FF0D | E160 | I2F | 16-bit integer → X (IOCS BBB0) | see ch. 5.7 |
| FF10 | ED8C | FTOSINT | X → signed 16-bit (IOCS BBB6) | see ch. 5.14, 8.1 |
| FF13 | E4FB | APPLYOP | apply function token / operator code A | tested |
| FF16 | EF47 | PRTVALF | PRTVAL with format in 7F0Eh/7F3Ch | tested |
| FF19 | 0000 | — | `JP 0000h`, unused | read from code |
| FF1C | ED84 | NUM2INT | X → 0..255 (IOCS BD5A) | see ch. 5.7 |
| FF1F | C15C | HEXMANT | hex-digit mantissa → number (token 85h) | tested |
| FF22 | EC59 | ASSIGN | evaluate and store into variable IY+1 | tested |
| FF25 | 0000 | — | `JP 0000h`, unused | read from code |
| FF28 | EF25 | PRTVALP | PRTVAL for PRINT (IOCS BE3B) | see ch. 8.4 |
| FF2B | E078 | NUMLIT | number-literal parser (IOCS BE4D) | see ch. 8.1 |
| FF2E | EABE | FINDLINE | find a GOTO target (IOCS BE6E) | see ch. 8.3 |
| FF31 | 0000 | — | `JP 0000h`, unused | read from code |
| FF34 | 0000 | — | `JP 0000h`, unused | read from code |
| FF37 | C45C | MANTRND | round the mantissa to 11 − A digits | tested |
| FF3A | 0000 | — | `JP 0000h`, unused | read from code |
| FF3D | EA26 | RANDOMST | RANDOMIZE statement (25h) | tested |
| FF40 | EEB3 | DEGREEST | DEGREE statement (26h) | tested |
| FF43 | EEAB | RADIANST | RADIAN statement (27h) | tested |
| FF46 | EEAF | GRADST | GRAD statement (28h) | tested |
| FF49 | E9C2 | WAITST | WAIT statement (2Ah) | tested |
| FF4C | E7CF | GOTOST | GOTO statement (2Bh) | read from code, not for custom code |
| FF4F | E768 | RUNST | RUN statement (10h) | read from code, not for custom code |
| FF52 | F5D8 | POINT | POINT function (ADh) | see ch. 3.10 |
| FF55 | 0000 | — | `JP 0000h`, unused | read from code |
| FF58 | 0000 | — | `JP 0000h`, unused | read from code |
| FF5B | FA10 | OUTST | OUT statement (45h) | tested |
| FF5E | E987 | CLS | CLS statement (50h, IOCS BDAB) | see ch. 3.4 |
| FF61 | E930 | LOCATEST | LOCATE statement (51h) | see ch. 3.9 |
| FF64 | E829 | RETURNST | RETURN statement (65h) | read from code, not for custom code |
| FF67 | F243 | ONST | ON … GOTO/GOSUB (55h) | read from code, not for custom code |
| FF6A | EBC3 | CMD_IF | IF statement (IOCS BBD1) | see ch. 8.3 |
| FF6D | EC2B | LETST | LET statement (58h) | tested |
| FF70 | E8FE | CONTST | CONT statement (12h) | read from code, not for custom code |
| FF73 | E9AE | ENDST | END statement (5Ah) | read from code, not for custom code |
| FF76 | EEA4 | STOPST | STOP statement (5Ch) | read from code, not for custom code |
| FF79 | E863 | READST | READ statement (5Dh) | read from code, not for custom code |
| FF7C | E9F1 | SKIPSTMT | skip a statement; also DATA (5Eh) (IOCS BF2B) | see ch. 5.15 |
| FF7F | E808 | GOSUBST | GOSUB statement (62h) | read from code, not for custom code |
| FF82 | E841 | RESTOREST | RESTORE statement (66h) | tested (no argument) |
| FF85 | DB58 | FSTKLVL | evaluator stack index (IOCS BEF5) | see ch. 8.1 |
| FF88 | C005 | FADDP | X = X + Y packed (IOCS BE7A) | see ch. 5.4 |
| FF8B | EEC2 | CLRVARS | CLEAR, also the CLEAR statement (2Eh) (IOCS BE95) | see ch. 5.13 |
| FF8E | E1C6 | VARADDR | locate a parsed variable (IOCS BE9B) | see ch. 5.13, 8.2 |
| FF91 | E1C2 | VARADDRP | parse and locate a variable (IOCS BEA1) | see ch. 5.13 |
| FF94 | F30F | PREVLINE | line before (7F3Ah) (IOCS BC67) | see ch. 6.3 |
| FF97 | C54E | FSQR | X = X² unpacked (IOCS BEB9) | see ch. 5.4 |
| FF9A | C658 | FSQRT | X = √X unpacked (IOCS BEBF) | see ch. 5.4 |
| FF9D | CABE | FINT | INT (IOCS BEC5) | see ch. 5.4 |
| FFA0 | C5CB | FDIV | X = Y / X unpacked (IOCS BECB) | see ch. 5.4 |
| FFA3 | C551 | FMUL | X = X × Y unpacked (IOCS BED1) | see ch. 5.4 |
| FFA6 | C4D7 | FSUB | X = Y − X unpacked (IOCS BED7) | see ch. 5.4 |
| FFA9 | C4DA | FADD | X = X + Y unpacked (IOCS BEDD) | see ch. 5.4 |
| FFAC | E3E0 | ARRADDR | array element address (IOCS BEEF) | see ch. 5.13 |
| FFAF | E3B4 | FTOBYTE | X → 0..255 (IOCS BEFB) | see ch. 5.7 |
| FFB2 | DEA1 | EVALVAR | evaluator variable operand (IOCS BF01) | see ch. 8.1 |
| FFB5 | DC37 | BCDSHR | BCD shift right (IOCS BF07) | see ch. 5.7 |
| FFB8 | DDC3 | CHKSTR | is X a string? (IOCS BF0D) | see ch. 5.9 |
| FFBB | E37A | VARFIND | find a dynamic variable (IOCS BF13) | see ch. 5.13 |
| FFBE | E2DC | VARNAME | parse a variable name (IOCS BF19) | see ch. 5.13 |
| FFC1 | F973 | LPTSTR | B bytes to the printer (IOCS BF25) | see ch. 6.5 |
| FFC4 | FA04 | LPTCRLF | CR LF to the printer (IOCS BF1F) | see ch. 6.5 |
| FFC7 | 0000 | — | `JP 0000h`, unused | read from code |
| FFCA | ED9A | FTOINTM | X → integer, mode in 7F32h (IOCS BF31) | see ch. 5.7 |
| FFCD | ED90 | FTOUINT | X → 0..65535 (IOCS BF37) | see ch. 5.7 |
| FFD0 | E3CA | ZEROALLOC | zero a new variable body (IOCS BF3D) | see ch. 8.2 |
| FFD3 | E3A1 | VARHDR | start a variable entry (IOCS BF43) | see ch. 8.2 |
| FFD6 | E3BE | MEMCHK | memory check (IOCS BF49) | see ch. 6.2 |
| FFD9 | E443 | MUL16 | 16-bit multiply (IOCS BF4F) | see ch. 5.7 |
| FFDC | ED88 | FTOBYTENZ | X → 1..255 (IOCS BF55) | see ch. 5.7 |
| FFDF | EAD2 | LINEFIND | find a line by number (IOCS BF5B) | see ch. 6.3 |
| FFE2 | EAD6 | LINEFNDHL | as LINEFIND, from HL (IOCS BF61) | see ch. 6.3 |
| FFE5 | EBA5 | GOTOLINE | GOTO/GOSUB target lookup (IOCS BF67) | see ch. 8.3 |
| FFE8 | E6E7 | PARSELNUM | parse a line number (IOCS BF6D) | see ch. 8.3 |
| FFEB | E6DC | PARSELREF | parse a line reference (IOCS BF73) | see ch. 8.3 |
| FFEE | EC11 | SKIPLINE | skip to the end of the line; also REM (59h) (IOCS BF79) | see ch. 5.15 |
| FFF1 | ED7D | FTOLINE | X → line number (IOCS BF7F) | see ch. 5.7, 8.1 |
| FFF4 | EF33 | PRTVAL | X → fixed-format text (IOCS BF85) | see ch. 5.8 |
| FFF7 | D771 | OPEQ | `=` operator (IOCS BB4D) | see ch. 5.11 |
| FFFA | E073 | STR2NUM | decimal text → X (IOCS BF91) | see ch. 5.8 |
| FFFD | DA7C | EVAL | expression evaluator (IOCS BFBB) | see ch. 5.14 |

## 10.3 Banks 04h–0Ah (files, assembler, self-test, C)

These banks end with short `JP nnnn` tables. Bank 04h (file manager, BASE-N program, menus) has 14 vectors at FFD6h–FFFDh. Ten of them are IOCS far-call targets and are documented in chapter 6. Banks 05h, 06h, 09h and 0Ah have only one or two vectors: the mode entries and the links between the C-system banks. Bank 08h (C runtime) has six.

How the callers were found (the same method as chapter 9):
- **Far-call stubs** (`CALL BB6Bh/BB3Bh/BC85h/93CBh` + bank + address) in all banks. The C banks call each other through 6-byte `CALL BC85h` stubs: bank 08h at 08:CC79h–CC85h (to 09h and 0Ah), bank 09h at 09:C04Ah and C545h–C54Bh (to 08h). Bank 10h has a copy of bank 08h's stub table at 10:C072h–C07Eh, but nothing calls it.
- **The statement table** at 00:B039h + 3·token. LOAD (18h), FILES (1Ch), SAVE (23h), LFILES (3Bh) and KILL (3Ch) have flags 44h: bank 04h, bit 6 set (allowed in direct mode), bit 7 clear (not allowed in a program).
- **Direct `CALL FFxxh` from bank 0** after 94B6h (maps bank 4), 94BBh (bank 5) or 94C5h (bank 8).

All the vectors must be far-called with `FAR v` or an `FSTUB v` stub (chapter 2.7). The `V_xxx` names are defined in `g850.inc`.

### Summary

| Vector | Name | Meaning | Status |
|---|---|---|---|
| 04:FFD6 | ROMAKANA | romaji → katakana conversion (kana input) | tested |
| 04:FFEB | FILESST | FILES statement | tested |
| 04:FFEE | LOADST | LOAD statement | tested |
| 04:FFF7 | LFILESST | LFILES statement | tested (no printer) |
| 05:FFFD | ASMMENU | `*** ASSEMBLER ***` menu (Assembler / Casl / Pic) | tested |
| 06:FFFD | TESTMODE | factory self-test menu | read from code (not run) |
| 08:FFEE / FFF1 | CMALLOC / CFREE | C-runtime heap malloc / free | tested |
| 08:FFF4 | CTRSTEP | Trace pause before each C line | read from code |
| 08:FFF7 | CLIBCALL | C library function dispatcher | read from code |
| 08:FFFA | CMENU | C-mode menu loop (no setup) | tested |
| 09:FFFA | CTRVAR | Trace break: look up a variable | read from code |
| 09:FFFD | CRUN | run the compiled C program | read from code |
| 0A:FFFD | CCOMPILE | compile the C source in the TEXT area | read from code |

### Bank 04h: kana input and file statements

### ROMAKANA — 04:FFD6 (DC8Bh): romaji to katakana

| | |
|---|---|
| How to call | far call 04:FFD6 (`FAR V_ROMAKANA`) |
| Inputs | HL = buffer: 1–3 ASCII letters, then 00h. The buffer must be at least 4 bytes long, because the result is copied back with a 4-byte LDIR |
| Outputs | **Cy = 1, A = 0**: a complete syllable. The buffer holds the kana code(s) + 00h (`KA` → B6h, `KYA` → B7h ACh, `SHA` → BCh ACh, `A` → B1h). **Cy = 1, A = 1**: buffer[0] = small TSU AFh (doubled consonant, `KK`) or N DDh (`NN`, or N + consonant); buffer[1] is the letter that starts the next syllable, left in place for the caller. **Cy = 0, A = 0**: a valid prefix (`K`, `KY`): wait for more letters. **Cy = 0, A ≠ 0**: not romaji (`X`, …) |
| Notes | A lower-case vowel gives the small kana (`a` → A7h). Consonants ignore case |
| Destroyed / preserved | HL is kept. BC and DE are destroyed |
| RAM used | 7F18h–7F1Bh (REG_Y) as scratch: do not keep a math operand there |
| Caller | 00:B53Eh: the line-editor key input (EDGETKEY core, 00:B490h) in kana-lock mode collects the typed letters at 7906h–7908h and maps bank 4 (94B6h) to convert them |
| Status | tested: 8 cases |
| Example | `examples/asm/ex4_romaji.asm` |

**File statements.** These are called like the other statement handlers (chapter 9.1): IX = the byte before the argument text, which ends with 0Dh. On error they return Cy = 1 and set ERRCODE. In BASIC they are allowed in direct mode only (flags 44h). SAVE (04:FFF4h) and KILL (04:FFFAh) are the IOCS routines FILESAVE and FILEKILL (chapter 6.4).

### FILESST — 04:FFEB (C033h): FILES statement, token 1Ch

| | |
|---|---|
| Syntax | `FILES` or `FILES B`. B sets 7911h bit 0, so DIRFIRST starts at the **last** file. Without B the bit is cleared |
| What it does | runs FILESMENU (BDF9h): up/down move, BREAK or CLS leave, SHIFT+M (LOAD) loads the selected BAS file. Afterwards it clears 797Dh bit 0, and if the statement ends there (0Dh or `:` follows) it also clears 7965h bit 2, clears the screen and sets 7923h = FFh |
| Outputs | A and Cy from FILESMENU: A = 0 and Cy = 0 when a file was loaded or the browser was left |
| Errors | anything else after FILES: Cy = 1, ERRCODE = 10h |
| Status | tested: `FILES B` + SHIFT+M loads the last of two files; `FILES X` gives 10h |
| Example | `examples/asm/ex4_files.asm` |

### LOADST — 04:FFEE (C575h): LOAD statement, token 18h

| | |
|---|---|
| Syntax | `LOAD "NAME"` or `LOAD "NAME.BAS"`. The quotes are required: without them you get a syntax error |
| What it does | finds the file in the TXT/BAS list and replaces the BASIC program with it (the TEXT area in TEXT mode, 7902h bit 3). The area is resized with MEMINS or MEMDEL. After a BASIC load it clears 79D9h bit 4 (the password flag), then calls IORESET (BD51h) and CLRRUNFL (BE26h) |
| Outputs | Cy = 0 when loaded. A = (ERRCODE) on return, also on success, so A can hold an old error code: test Cy, not A |
| Errors | Cy = 1: 94h file not found, 10h syntax |
| Preserved | BC, DE, HL |
| Status | tested: SAVE, empty the program, LOAD gives back the 18h-byte program; a missing name gives 94h |
| Example | `examples/asm/ex4_load.asm` |

### LFILESST — 04:FFF7 (C649h): LFILES statement, token 3Bh

| | |
|---|---|
| Syntax | `LFILES` (nothing may follow) |
| What it does | calls PRTOPEN (BEB3h). Then, for each file of the current list (TXT/BAS, or DAT when 77ABh bit 0 is set), it copies the 12-character name `NAME    .EXT` + 0Dh to 7F10h and prints it with PRTLINE (BDE1h). ON/BREAK (BRKCHK) stops the list |
| Outputs / errors | **No printer: Cy = 0, no error.** 04:C681h turns PRTOPEN's Cy = 1 into Cy = 0. A print error from PRTLINE returns Cy = 1. An argument gives Cy = 1, ERRCODE = 10h |
| Status | tested without a printer (the emulator has none); the printing loop is read from code |
| Example | `examples/asm/ex4_lfiles.asm` |

### Bank 05h: ASMMENU — 05:FFFD (FF00h): the assembler menu

| | |
|---|---|
| How to call | far call or jump. **Never returns** |
| Callers | IOCS ASMMENU (BCACh → 00:9AC0h maps bank 5 and calls FFFDh), which is the ASMBL mode key |
| What it does | clears 7965h bit 2 and the kana, small-kana and 2ndF locks (7901h AND E3h); sets 7902h = 0, 7904h = 0 and 779Ah = 0; redraws the symbols (BFE8h); calls IORESET (BD51h); sets SP = 7FFEh. Then it shows `***  ASSEMBLER  ***` / `Assembler  Casl  Pic` and reads keys with GETCHR. **A**: the Z80 assembler (05:C000h). **C**: CASLMODE (BC7Fh). **P**: the PIC assembler (far 15:FFEEh). Other keys are ignored. When the assembler or the PIC tool ends, it goes to BASIC (BD48h) |
| Status | tested: the menu appears and the CPU waits for a key |
| Example | `examples/asm/ex4_asmmenu.asm` |

### Bank 06h: TESTMODE — 06:FFFD (C002h): factory self-test

| | |
|---|---|
| How to call | IOCS TESTMODE (BC73h, far 06:FFFDh). `OUT &H69,6` from BASIC also enters it. Never returns |
| What it does | writes RET (C9h) to 0038h (the interrupt vector, so interrupts do nothing). Clears 7901h, 7902h, 7903h and 7904h. Shows `* PC-G850V V1.02 CHECK *` with the RAM/ROM/11PIN/LCD/KEY/SHOCK/AGING/L.B,ESD/CURRENT tests |
| Status | read from code. Not run: the RAM test overwrites RAM, including your program and files. Not for custom code |

### Bank 08h: C runtime

Bank 08h holds the C-mode menu and the run-time library. The run-time RAM is at 7C00h–7DFFh, the BASIC input and token buffers, which are free while no C program runs. 7C00h = compiled flag, 7C01h = Stdout/Stdprn, 7C02h = Trace, 7C24h–7C38h = area pointers.

### CMALLOC — 08:FFEE (DE56h) and CFREE — 08:FFF1 (DECFh): the C heap

| | |
|---|---|
| How to call | far call 08:FFEE / 08:FFF1 (`FAR V_CMALLOC`, `FAR V_CFREE`) |
| Heap | 7C2Ah = base; 7C30h = top (the last used byte, or = base when the heap is empty); 7C32h = limit. Each block is a flag byte (1 = used, 0 = free), a size word, then the data. A running C program sets these up in CRUN. Outside C you can set them yourself |
| CMALLOC | HL → a word holding the size. The data address is written to the word at **7C3Ah**: 0 if the block does not fit below the limit, or if the size is 0. It is first fit: a free block is reused and split when the rest can hold a 3-byte header; otherwise the block goes on top |
| CFREE | HL → a word holding the data address. The block is marked free. Freeing the top block lowers 7C30h past it and past the free blocks below it. Addresses outside 7C2Ah…(7C30h) are ignored. 7C3Ah is not changed |
| Preserved | BC, DE |
| RAM used | 7DB5h–7DBEh (scratch), 7C2Ah–7C3Bh |
| Callers | bank 10h through its stubs 10:C859h/C85Fh: 10:D4DFh allocates 05A0h bytes (pointer in 7E32h), 10:D4C9h frees them |
| Status | tested: three allocations, a free in the middle, reuse with a split, an allocation that is too big, and a free of the top block |
| Example | `examples/asm/ex4_malloc.asm` |

### CTRSTEP — 08:FFF4 (CD15h): the Trace pause

Called by the C interpreter (09:C578h, through stub 09:C545h) when 7C02h ≠ 0 (Trace). It starts a new line if needed and prints `?`, the line number (7C45h, decimal) and that source line, which it finds in the TEXT area from 7C24h. Then it waits for a key. RETURN: 7C75h = 0, print a space, continue with the next line. BREAK (05h): go to the trace-break handling (08:C4B7h; there 09:FFFA reads variable names). Read from code. Not for custom code: it needs a running C program.

### CLIBCALL — 08:FFF7 (D109h): the C library dispatcher

The interpreter's call-library instruction (09:C580h) stores the function number in 7C47h and reaches this vector through `JR 09:C54Bh`. The vector jumps through the word table at 08:D11Dh (entry (7C47h) − 1) with HL = (7C34h), the C argument stack. Read from code. Not for custom code: the functions take their arguments from the interpreter's stack and state.

### CMENU — 08:FFFA (C01Bh): back to the C menu

| | |
|---|---|
| How to call | far call or jump. **Never returns** |
| What it does | SP = 7FFEh. Clears the screen and draws `*** C ***` / `Compile Trace Go Stdout` (`Stdprn` when 7C01h ≠ 0). Then it loops on keys: **C** compile (bank 0Ah), **T**/**G** run with or without Trace (7C02h = 1/0, bank 09h), **S** switches Stdout/Stdprn after checking the printer (PRTINIT BEADh). RETURN, 05h, 0Bh and 0Ch redraw the menu. The mode keys leave (table at 08:C5ACh) |
| Difference from 08:FFFD | 08:FFFDh (C000h) is the cold entry used by CMODE (chapter 7.1). It also clears 7C00h/7C01h and 779Ah, resets the lock flags and initialises the run-time (08:D46Fh, C48Dh, C384h). CMENU skips all that |
| Callers | the BREAK checks of the C interpreter (09:C04Ah) and of the compiler front-ends (0A/0B/0C/11:D459h, 11:E52Ch) |
| Status | tested: with 7C01h = 1 the menu shows `Stdprn` (the flag is kept) |
| Example | `examples/asm/ex4_cmenu.asm` |

### Banks 09h and 0Ah: interpreter and compiler

| Vector | Name | Description |
|---|---|---|
| 09:FFFD (C000h) | CRUN | Runs the compiled program (Go/Trace, from 08:C215h through stub 08:CC7Fh). Saves SP in 7C2Eh and clears 7C26h…(7C2Ah), the global data. Sets heap 7C30h = (7C2Ah), stack pointers 7C32h/7C34h/7C36h = (7C2Ch), code pointer 7C38h = (7C28h); the intermediate code is read downward. Executes until the program ends; BREAK (BRKCHK) goes to CMENU. Read from code. Not for custom code: it needs a compiled program and the pointers set by CCOMPILE |
| 09:FFFA (F666h) | CTRVAR | Trace break: after the prompt `ﾍﾝｽｳ>` ("variable>", 08:CE35h) the typed name is at 7D3Ch, optionally with a leading `&` (address, flag 7D31h). Cy = 1 when the variable was found; 08:D07Bh/EC00h then show its value. Caller 08:CE66h through stub 08:CC79h. Read from code. Not for custom code: it uses the compiler's symbol tables |
| 0A:FFFD (DAD7h) | CCOMPILE | Compiles the C source in the TEXT area. The caller (08:C080h, Compile) sets 7C24h = TEXT start (7973h), 7C26h = (79E3h) + 1 (the code goes after the BASIC area) and 7C28h = (79FCh) − 1 − F0h. CCOMPILE saves SP in 7C2Eh, clears 7C03h and 7EFBh–7EFEh, and runs the passes. It shows `missing main` or `if nestig error` (sic) when needed. On return 7C03h = 0 means success: bank 08h sets 7C00h = 1 and shows `complete !`. Other values: errors. BREAK goes to CMENU. Banks 0Bh, 0Ch and 11h are near-copies. Read from code. Not for custom code: it uses all of the C-mode state and the free RAM |

### The complete vector tables

**Bank 04h** (FFD6h–FFFDh, 14 vectors)

| Vector | Target | Name | Meaning | Status |
|---|---|---|---|---|
| FFD6 | DC8B | ROMAKANA | romaji → katakana | tested (this chapter) |
| FFD9 | C14F | DIRPREV | file menu: previous file | see ch. 6.4 (IOCS BDB1) |
| FFDC | C179 | DIRNEXT | file menu: next file | see ch. 6.4 (IOCS BDB7) |
| FFDF | C53C | FILEALLDEL | delete all files of a list | see ch. 6.4 (IOCS BDC3) |
| FFE2 | C233 | MEMDEL | delete bytes, adjust pointers | see ch. 6.2 (IOCS BDC9) |
| FFE5 | C07B | DIRFIRST | file menu: first page | see ch. 6.4 (IOCS BDD5) |
| FFE8 | C562 | FILELOADS | load the selected file | see ch. 6.4 (IOCS BDDB) |
| FFEB | C033 | FILESST | FILES statement | tested (this chapter) |
| FFEE | C575 | LOADST | LOAD statement | tested (this chapter) |
| FFF1 | C008 | ISFNCHR | file-name character test | see ch. 6.4 (IOCS BD60) |
| FFF4 | C28B | FILESAVE | SAVE statement (token 23h) | see ch. 6.4 (IOCS BDCF) |
| FFF7 | C649 | LFILESST | LFILES statement | tested (this chapter) |
| FFFA | C4CB | FILEKILL | KILL statement (token 3Ch) | see ch. 6.4 (IOCS BDBD) |
| FFFD | C1A8 | MEMINS | open a gap, adjust pointers | see ch. 6.2 (IOCS BD3C) |

**Bank 05h**

| Vector | Target | Name | Meaning | Status |
|---|---|---|---|---|
| FFFD | FF00 | ASMMENU | assembler menu (IOCS BCAC via 00:9AC0) | tested (this chapter) |

**Bank 06h**

| Vector | Target | Name | Meaning | Status |
|---|---|---|---|---|
| FFFD | C002 | TESTMODE | factory self-test (IOCS BC73) | read from code; not run |

**Bank 08h**

| Vector | Target | Name | Meaning | Status |
|---|---|---|---|---|
| FFEE | DE56 | CMALLOC | C heap malloc | tested (this chapter) |
| FFF1 | DECF | CFREE | C heap free | tested (this chapter) |
| FFF4 | CD15 | CTRSTEP | Trace pause per line | read from code |
| FFF7 | D109 | CLIBCALL | C library dispatcher | read from code |
| FFFA | C01B | CMENU | C menu loop re-entry | tested (this chapter) |
| FFFD | C000 | CSTART | C-mode cold entry | see ch. 7.1 (CMODE BC9D = IORESET + this) |

**Bank 09h**

| Vector | Target | Name | Meaning | Status |
|---|---|---|---|---|
| FFFA | F666 | CTRVAR | Trace break variable lookup | read from code |
| FFFD | C000 | CRUN | run the compiled program | read from code |

**Bank 0Ah**

| Vector | Target | Name | Meaning | Status |
|---|---|---|---|---|
| FFFD | DAD7 | CCOMPILE | compile the TEXT-area source | read from code |

### Second table, bank 04h FFADh–FFD1h

Bank 04h has a second run of 13 `JP` vectors at FFADh–FFD1h, just below the font pointer word at FFD4h (chapter 3). It ends 2 bytes before the first table at FFD6h. Twelve of the vectors are IOCS far-call targets: the RAM-file routines (chapter 6.4), FSAVETXT (chapter 7.2), STAT and BRKPT (chapter 7.1). The only new entry is FFD1h. Its one caller is BASEN (00:A218h → `CALL 94B6h`, `CALL FFD1h`).

### BASENLOAD — 04:FFD1 (C743h): load the BASE-N program

| | |
|---|---|
| How to call | far call 04:FFD1 (`FAR V_BASENLOAD`) |
| Inputs | none |
| What it does | Sets 7901h = 02h (CAPS only), 7902h = 40h (RUN mode), 7903h AND 7Dh, 7904h = 0, and redraws the symbols (BFE8h). If a BASIC program exists, it clears the screen and asks `BASIC DELETE OK? (Y)` on row 3 (CLRBAS BCF1h). Then it runs **LOAD "BASE_N"** (LOADST 04:C575h): if a RAM file BASE_N.BAS exists, **it is loaded instead of the built-in program**. Otherwise the built-in program (0AEAh bytes at 04:C7B2h, starting with line 100 `*INIT`) is copied to (BASSTART)+1 and BASEND is set. Finally it calls 13:FFF4h with A = 0 and clears 79D9h bit 4 (the password flag) |
| Outputs | Cy = 0: the program is in place. Cy = 1: the question was refused (program kept), or there are fewer than 0AEAh free bytes below (79FCh) |
| Notes | It does not run the program. BASEN then resets SP, sets up the input line `G.100` and enters the main loop. The program is copied, not merged: your BASIC program is replaced |
| Status | tested: built-in program with no program present (0AEBh bytes incl. the start marker, 7901h = 02h, 7902h = 40h); N refused (Cy = 1); with a BASE_N.BAS file, Y loads that file |
| Examples | `examples/asm/ex4_basen.asm`, `examples/asm/ex4_basenf.asm` |

**Complete second table (bank 04h)**

| Vector | Target | Name | Meaning | Status |
|---|---|---|---|---|
| FFAD | F440 | FPEEKC | peek the next byte of an open file | see ch. 6.4 (IOCS BB5F) |
| FFB0 | F7D1 | FLOADTXT | DAT file → TEXT lines | see ch. 6.4 (IOCS BC01) |
| FFB3 | F1C4 | FINIT | create or initialise a DAT file | see ch. 6.4 (IOCS BC07) |
| FFB6 | F6EC | FSAVETXT | TEXT area → DAT file | see ch. 7.2 (IOCS BC0D) |
| FFB9 | F2EC | FOPEN | open a DAT file | see ch. 6.4 (IOCS BC13) |
| FFBC | F42C | FGETC | read a byte | see ch. 6.4 (IOCS BC19) |
| FFBF | F54F | FPUTC | write a byte | see ch. 6.4 (IOCS BC1F) |
| FFC2 | F5DF | FCLOSE | close a file | see ch. 6.4 (IOCS BC25) |
| FFC5 | F696 | FEOF | end-of-file test | see ch. 6.4 (IOCS BC2B) |
| FFC8 | F917 | FLOF | length of file | see ch. 6.4 (IOCS BC31) |
| FFCB | E82F | STAT | STAT mode entry | see ch. 7.1 (IOCS BCBE) |
| FFCE | D29C | BRKPT | monitor breakpoints | see ch. 7.1 (IOCS BCD0) |
| FFD1 | C743 | BASENLOAD | load the BASE-N BASIC program | tested (this chapter) |

### Examples in this section

| File | Shows |
|---|---|
| ex4_romaji.asm | ROMAKANA on 8 letter sequences |
| ex4_files.asm | FILES B + LOAD key; FILES X → error 10h |
| ex4_load.asm | LOAD "P1" after SAVE; missing file → 94h |
| ex4_lfiles.asm | LFILES without a printer (Cy = 0); LFILES X → 10h |
| ex4_asmmenu.asm | the assembler menu (never returns) |
| ex4_cmenu.asm | CMENU keeps the Stdprn flag (never returns) |
| ex4_malloc.asm | CMALLOC / CFREE on a heap at 1800h |
| ex4_basen.asm | BASENLOAD with no program: the built-in BASE-N program |
| ex4_basenf.asm | BASENLOAD: question refused; a BASE_N.BAS file overrides the built-in program |

## 10.4 Banks 10h–15h (C graphics, DMS, PIC tools)

Banks 10h, 12h, 14h and 15h also end with a run of `JP nnnn` vectors. Disassembly corrected the bank roles given in earlier notes (now fixed in `research/850VS_DISCOVERY.md` 1.5):
- **Bank 10h** holds the **graphics functions of the C library**: pset, preset, line, point, gcursor, gprint, circle and paint. The C interpreter reaches them by number. It does not hold compiler internals.
- **Bank 12h** holds the **DMS (degrees-minutes-seconds) code** used by DEG, DMS, DMS$ and VDEG, plus DATBOOT. The "SHELL ver 1.1 Chip Drive OS" text is only data: the 2 KB factory C source that DATBOOT copies.
- **Bank 14h** holds the **PIC assembler, disassembler and ICSP writer**.
- **Bank 15h** holds the **PIC menu and its messages**, the status-symbol drawing and INSLN.

Call every vector with `FAR v` or an `FSTUB v` stub (chapter 2.7), where v = bank × 10000h + address. The `V_xxx` names are defined in `g850.inc`.

**How the callers were found.** No bank-0 helper maps these banks: 94A1h–94D4h stop at bank 0Fh. So the raw `CALL FFxxh` instructions in bank 0 never reach banks 10h–15h. The only exceptions are the trampolines at 00:8553h, 85A1h and 868Bh, which go to bank 15h. The callers are far-call stubs:
- **10:FFE8–FFFD**: stubs 08:CC8Bh–CCB5h (`CALL BC85h`), reached through 08:DAB6h–DAD5h. They are entries of the C built-in function table at 08:D11Dh, indexed by (7C47h) − 1. Table word k (counting from 0) belongs to the k-th C function name in alphabetical order (the names are stored at 0A:F78Bh–F9C3h): word 0 = abort, word 1 = abs, word 13 = circle. Arguments are 16-bit words at HL, in C order. The result goes to **7C3Ah**: 0 means done, FFFFh means a bad argument.
- **12:FFE8/FFEB**: 02:FEA3h/FEA9h, used by FN_DEG (02:C0F9h) and FN_DMS (02:C11Bh); also 13:E5EEh/E5E8h, used by CALCRES (13:CC24h). **12:FFF7**: 02:FEAFh, called from 02:FDD8h, which is the entry for DMS$ (token F3h) in the function table at 02:E5DCh. **12:FFF4**: 02:FEB5h, called from 02:FDE0h, the entry for VDEG (token D3h; table word 7DE0h, with the top bit stripped). **12:FFF1**: IOCS BB35h (DATBOOT). 12:FFEE, FFFA and FFFD have no caller.
- **14:FFFD/FFFA**: 15:C887h/C88Dh, used by the PIC menu for the A and L keys. 14:FFF1, FFF4 and FFF7 have no caller.
- **15:FFDF–FFEB, FFF4**: stubs 14:FE68h–FE86h, called from the assembler, the disassembler and the loader. **15:FFEE**: 05:FF65h, used by the assembler menu (ASMMENU BCACh) for key P. **15:FFF1**: 01:C27Bh, called by the bank-01h start-up code at 01:C20Ah. **15:FFF7/FFFA/FFFD**: bank-0 trampolines 868Bh (INSLN), 85A1h (SYM0ON/SYM0OFF) and 8553h (SYMDISP).

### Summary

| Vector | Name | Meaning | Status |
|---|---|---|---|
| 10:FFE8 | CPSET | C `pset(x,y,mode)` | tested |
| 10:FFEB | CPRESET | C `preset(x,y)` | tested |
| 10:FFEE | CLINE | C `line(x1,y1,x2,y2,mode,mask,type)`: line, box or filled box | tested |
| 10:FFF1 | CPOINT | C `point(x,y)` | tested |
| 10:FFF4 | CGCURSOR | C `gcursor(x,y)` | tested |
| 10:FFF7 | CGPRINT | C `gprint(hexstring)` | tested |
| 10:FFFA / FFFD | CCIRCLE / CPAINT | C `circle(…)` / `paint(…)` | tested: they fail without a C heap. Not for custom code |
| 12:FFE8 | DMSCHK | Cy = 1 if X (dd.mmss) ≥ 10000 | tested |
| 12:FFEB | DMSNORM | carry seconds/minutes ≥ 60 in a dd.mmss X | tested |
| 12:FFEE | CALCDMS | calculator →DMS key (unused copy) | read from code |
| 12:FFF4 | VDEG | VDEG body: DMS text → degrees | tested |
| 12:FFF7 | DMSSTR | DMS$ body: degrees → d°m′s″ text | tested |
| 12:FFFA | DMSSHOW | show a dd.mmss X as d°m′s″, calculator style | tested |
| 12:FFFD | CALCDMSANS | show the answer as DMS if the line starts with DMS (unused) | read from code |
| 14:FFFD / FFFA | PICASM / PICLOAD | PIC assembler / loader (menu A / L) | tested (error returns only) |
| 14:FFF1 / FFF4 / FFF7 | PICERASE / PICDIS / PICREAD | ICSP erase, disassemble, read the chip (unused) | read from code |
| 15:FFDF–FFE8 | PASMMSG, PDISMSG, PREADMSG, PLOADMSG | row-5 progress messages | tested |
| 15:FFEB | PDELASK | "TEXT DELETE OK? (Y)" prompt | tested |
| 15:FFEE | PICMODE | PIC menu (mode entry, never returns) | tested |
| 15:FFF1 / FFF4 | PICINIT / PICCLR | reset the PIC work words 7732h–7737h | tested |

### Bank 10h: C-library graphics

These are the C functions themselves. They work when called from assembler, without a running C program. The exceptions are circle and paint, which allocate their work area from the C heap. Coordinates are checked, not clipped: x must be 0–143 and y 0–47, both as unsigned 16-bit values. pset and preset silently skip other points ((7C3Ah) = 0); point returns FFFFh for them. The C interpreter's dispatcher (08:D109h) jumps to the stubs with B = 0.

### CPSET — 10:FFE8 (C090h): C pset

| | |
|---|---|
| How to call | far call 10:FFE8 |
| Inputs | HL → three words: x, y, mode. Mode 0 = set, 1 = XOR |
| Outputs | the dot is drawn; (7C3Ah) = 0 (also for an off-screen point, which is skipped), or FFFFh for any other mode |
| Destroyed | AF BC DE HL |
| RAM used | 7F0Fh (draw mode, 1 = set, 2 = XOR), 7C3Ah |
| Status | tested |
| Example | `examples/asm/ex5_cgfx.asm` |

### CPRESET — 10:FFEB (C0D5h): C preset

| | |
|---|---|
| How to call | far call 10:FFEB |
| Inputs | HL → x, y |
| Outputs | the dot is cleared; (7C3Ah) = 0 (off-screen points are skipped) |
| Status | tested |
| Example | `examples/asm/ex5_cgfx.asm` |

### CLINE — 10:FFEE (C0F5h): C line

| | |
|---|---|
| How to call | far call 10:FFEE |
| Inputs | HL → seven words: x1, y1, x2, y2, mode, mask, type. Mode 0 = set, 1 = reset, 2 = XOR. Mask = dash pattern (FFFFh = solid). Type 0 = line, 1 = box, 2 = filled box |
| Outputs | (7C3Ah) = 0, or FFFFh for mode or type > 2 |
| RAM used | GLINEX/GLINEY (7967h/7969h) = x2, y2; 7F0Ch, 7F0Dh (mask), 7F0Fh |
| Notes | The second point is stored in GLINEX/GLINEY, as BASIC's LINE does |
| Status | tested (a line, a box and a filled box) |
| Example | `examples/asm/ex5_cgfx.asm` |

### CPOINT — 10:FFF1 (C191h): C point

| | |
|---|---|
| How to call | far call 10:FFF1 |
| Inputs | HL → x, y |
| Outputs | (7C3Ah) = 1 if the dot is set, 0 if clear, FFFFh if off screen |
| Status | tested |
| Example | `examples/asm/ex5_cgfx.asm` |

### CGCURSOR — 10:FFF4 (C1B7h) and CGPRINT — 10:FFF7 (C1CEh): C gcursor and gprint

| | |
|---|---|
| How to call | far call 10:FFF4 / 10:FFF7 |
| Inputs | gcursor: HL → x, y; they are stored as-is in GCURX/GCURY (79DBh/79DDh). gprint: HL → one word, a pointer to a NUL-terminated string of **upper-case** hex pairs; **B = 0** |
| Outputs | gcursor: (7C3Ah) = 0. gprint: each pair is one 8-dot column (bit 7 at the top) at GCURX, with its bottom dot at GCURY, and GCURX moves right by one per column |
| Errors | gprint reads pairs B times (B = 0 means 256) and then reads one more digit. With B = 0 it stops at the terminator and returns **Cy = 1, ERRCODE = 10h, with 7C3Ah unchanged**, after drawing every column. Ignore that error. A lower-case or non-hex digit stops it the same way |
| Pitfalls | Any other B draws garbage. An empty string sets GCURX to 0 (read from code) |
| Status | tested |
| Example | `examples/asm/ex5_cgfx.asm` (FF 81 81 FF: a 4 × 8 square) |

### CCIRCLE — 10:FFFA (C2ABh) and CPAINT — 10:FFFD (C326h): C circle and paint

| | |
|---|---|
| Inputs (read from code) | circle: HL → x, y, r (1–7FFFh), then three 8-byte BCD doubles (start angle, end angle, ratio), then mode (0 set, 1 reset, 2 XOR) and tile (0–6). This is copied as a 32-byte block to 7DC5h, in the same layout as the CIRCLE block of 0D:FFC4 (CB_xxx in g850.inc). paint: HL → x, y, pattern 1–6 |
| What they do | Their own copies of the bank-0Dh CIRCLE and PAINT engines. They allocate the 5A0h-byte (1440-byte) work area through the C runtime allocator 08:FFEEh (at 7E2Ah–7E32h) and free it afterwards |
| Status | tested: without a running C program the allocation fails. (7C3Ah) = FFFFh and nothing is drawn. **Not for custom code: it needs the C heap.** Use V_CIRCBLK / V_PAINT (chapter 3.8) |

### Bank 12h: DMS helpers

X is the packed number at 7F10h. "dd.mmss" means X written as degrees.minutes-seconds digits (30.5230 = 30°52′30″). "Decimal degrees" means an ordinary value (30.875).

### DMSCHK — 12:FFE8 (C20Fh): DMS range check

| | |
|---|---|
| How to call | far call 12:FFE8 |
| Inputs | X (dd.mmss) |
| Outputs | Cy = 1 if \|X\| ≥ 10000. This includes 9999.99… values that would carry to 10000, which are checked through a normalised copy in Y. Otherwise Cy = 0. X is not changed |
| Errors | only the flag. The callers (FN_DEG, DMS$) turn Cy = 1 into error 33h |
| Status | tested (1234.5678 → Cy = 0, 12345 → Cy = 1) |
| Example | `examples/asm/ex5_dmschk.asm` |

### DMSNORM — 12:FFEB (C26Ah): normalise dd.mmss

| | |
|---|---|
| How to call | far call 12:FFEB |
| Inputs | X (dd.mmss), any sign or DMS flag |
| Outputs | X with seconds ≥ 60 carried into the minutes and minutes ≥ 60 into the degrees, then rounded to 10 digits. The flag nibble is kept. Examples: 1234.5678 → 1234.5718, 59.7959 → 60.1959, −12.6075 → −13.0115. **\|X\| ≥ 10000 gives X = 0** (check with DMSCHK first) |
| Destroyed | AF BC DE HL |
| Status | tested |
| Example | `examples/asm/ex5_dmschk.asm` |

### DMSSTR — 12:FFF7 (C04Dh): DMS$

| | |
|---|---|
| How to call | far call 12:FFF7 |
| Inputs | X = decimal degrees; STRPOS (79F7h) = free offset in STRBUF (7E00h) |
| Outputs | Cy = 0. The text `d°m′s″` (° = DFh, ′ = 27h, ″ = F8h) is at STRBUF + (STRPOS), with no terminator. X = its string descriptor (7F14h = D0h, 7F15h = address, 7F17h = length). STRPOS is **not** advanced. Zero fields are omitted: 12.5 → `12°30'`, 30.875 → `30°52'30″` |
| Errors | Cy = 1, ERRCODE = 33h if the converted value is ≥ 10000. ERRCODE = 55h if the text would cross the end of the buffer page (read from code) |
| Status | tested |
| Example | `examples/asm/ex5_dmsstr.asm` |

### VDEG — 12:FFF4 (C307h): VDEG

| | |
|---|---|
| How to call | far call 12:FFF4 |
| Inputs | X = string descriptor of DMS text such as `12°30'15″` |
| Outputs | X = decimal degrees, flag nibble 0 (12.5041666666). The text byte after the string is set to 0Dh during the parse and then restored |
| Errors | Cy = 1 and ERRCODE for text that is not a DMS number (tested with "AB") |
| Status | tested |
| Example | `examples/asm/ex5_dmsstr.asm` |

### DMSSHOW — 12:FFFA (C019h): show a DMS answer

| | |
|---|---|
| How to call | far call 12:FFFA |
| Inputs | X **already in dd.mmss form**: there is no conversion, so 30.5230 shows `30°52'30″`. Display as SHOWANS (BE68h): 79DAh bit 0 set, (7923h) = row − 1 |
| Outputs | the text is right-aligned in 24 characters at 7E00h and printed through SHOWANS. X is left as its string descriptor. 79CDh/79CFh are restored |
| Status | tested |
| Example | `examples/asm/ex5_dmsstr.asm` |

### CALCDMS — 12:FFEE (C1B6h) and CALCDMSANS — 12:FFFD (C000h)

Read from code; neither has a caller.
- **FFEE** is the RUN-mode calculator's →DMS action. It does decimal → dd.mmss (02:C141h), DMSCHK (on failure X = 0, then SAVEANS, error 33h) and DMSNORM. Then it shows the DMS text through SHOWANS, sets the DMS flag, calls SAVEANS (BE47h) and returns A = 0.
- **FFFD** checks whether the line at 7A00h (after any `(`) and TOKBUF both start with the DMS token 9Ch. If they do, it shows X with DMSSHOW and returns Cy = 0. Otherwise it returns Cy = 1.

Version 1.02 does both through CALCRES (13:FFA6). **Not for custom code: they are calculator internals that depend on its state.**

12:FFF1 is DATBOOT (IOCS BB35h, chapter 7.2).

### Bank 14h: PIC assembler and writer

All five entries return a **result code in A**. The PIC menu turns it into a message on row 5:

| A | Message | A | Message |
|---|---|---|---|
| 0, 1 | Complete! (1: with a word count) | 0Bh | Out of memory! |
| 2 | File not exist! | 0Ch | Multi define! |
| 3 | No USER AREA! | 0Dh | Connection error! |
| 4 | Not PIC data! | 0Eh | Verify error! |
| 5 | Not \_\_CONFIG data! | 0Fh–11h | Syntax error / Undefined line / Out of memory, at a hex address |
| 6–0Ah | Syntax error / Out of range / Undefined label / Undefined line / Label too long, at line DE | 12h | Break! |
| 13h | Not include file! | 14h / 15h | Illegal PIC data! / Low battery! |

The object image lives in the USER area at (7734h) + 256·(7930h). That is 0100h after PICINIT. The USER area must be at least 400h bytes long. The image holds 14-bit words; offset 3FCh holds the configuration word and offset 3FEh the word count. The chip is driven through the 11-pin port (port 18h; port 60h is also written), which the emulator does not model.

| Vector | Target | What it does (read from code unless stated) |
|---|---|---|
| 14:FFFD | C000h | **assembler**: assembles the TEXT area (pointer 7973h) into the image and shows "Assembling..." (15:FFDF). Tested: with an empty TEXT area it returns A = 2 |
| 14:FFFA | C68Ah | **loader**: checks the image (count at +3FEh, top bits of each word) and writes it to the PIC with verify ("Loading... n words", 15:FFE8). Tested: with no image it returns A = 4 |
| 14:FFF1 | C7ABh | **erase**: sends ICSP commands: load configuration 3FFFh, 7 × increment to 2007h, then commands 01h, 07h, 08h (the PIC16F84 code-protect / bulk-erase sequence). Returns 0, 0Dh, 12h or 15h. No caller |
| 14:FFF4 | C338h | **disassembler**: turns the image into TEXT source ("Disassembling...", 15:FFE2; asks "TEXT DELETE OK?" if TEXT is not empty). No caller |
| 14:FFF7 | C355h | **read**: reads the chip's program memory and configuration word into the image ("Reading... n words", 15:FFE5), then disassembles it as FFF4 does. No caller |

**Not for custom code**: they need a PIC on the 11-pin port, or TEXT source in their own syntax, and they report only through A. Enter them through PICMODE instead.

### Bank 15h: PIC menu and messages

### PASMMSG, PDISMSG, PREADMSG, PLOADMSG — 15:FFDF, FFE2, FFE5, FFE8 (C38Eh, C397h, C3A0h, C3A9h)

| | |
|---|---|
| How to call | far call |
| Inputs | FFE5/FFE8: DE = the count (unsigned 0–65535) |
| Outputs | SYM0ON (BUSY symbol on, 7901h bit 0), then row 5 is overwritten with 24 characters (BFF1h): `Assembling...`, `Disassembling...`, `Reading...  nnnnnwords`, `Loading...  nnnnnwords`. The number sits in columns 11–15, right-aligned, with leading zeros shown as spaces |
| RAM used | 7EE8h–7EFFh (text is built there) |
| Notes | The display does not scroll. Turn BUSY off yourself with SYM0OFF (BE44h) |
| Status | tested |
| Example | `examples/asm/ex5_picmsg.asm` |

### PDELASK — 15:FFEB (C452h): "TEXT DELETE OK? (Y)"

| | |
|---|---|
| How to call | far call 15:FFEB |
| Outputs | row 5 = `  TEXT DELETE OK? (Y)`. Waits for one key through GETCHRC (BCCAh). Y or y → Cy = 0; any other key → Cy = 1 |
| Notes | A mode key goes through the line-editor key input. If 7903h bit 1 is clear it can leave the program |
| Status | tested |
| Example | `examples/asm/ex5_picmsg.asm` |

### PICMODE — 15:FFEE (C258h): the PIC menu

| | |
|---|---|
| How to call | `@jump`-style: far call or JP. **Never returns** |
| What it does | PICINIT, SP = 7FFEh, clears the screen and draws ` *** PIC ASSEMBLER ***` / ` Assembler   Loader`. Then it waits (GETCHRC): A/a marks the choice (glyph 13h) and runs 14:FFFD; L/l runs 14:FFFA. The result code chooses a message: "Complete!" uses SYM0OFF, the errors show a line or address. It waits for CLS or SHIFT+CLS and goes back to the menu. Mode keys leave |
| Status | tested: the menu, then key A with an empty TEXT area → "File not exist!" |
| Example | `examples/asm/ex5_picmode.asm` |

### PICINIT — 15:FFF1 (C356h) and PICCLR — 15:FFF4 (C35Eh)

| | |
|---|---|
| Outputs | PICINIT: 7734h = 0100h (image offset in the USER area), then falls into PICCLR. PICCLR: 7732h = 0 and 7736h = 0 (assembler state words). HL is preserved, A is not touched |
| Callers | PICINIT: bank-01h start-up (01:C20Ah) and PICMODE. PICCLR: the assembler (14:CE72h) |
| Status | tested |
| Example | `examples/asm/ex5_picmsg.asm` (PICCLR), `examples/asm/ex5_picmode.asm` (PICINIT through PICMODE) |

### The complete tables

Status column: **tested**, **read from code**, or **see ch. N / IOCS name**.

Bank 10h, JP table at FFE8h–FFFDh:

| Vector | Target | Name | Meaning | Status |
|---|---|---|---|---|
| FFE8 | C090 | CPSET | C pset(x,y,mode): 0 set, 1 XOR | tested |
| FFEB | C0D5 | CPRESET | C preset(x,y) | tested |
| FFEE | C0F5 | CLINE | C line(x1,y1,x2,y2,mode,mask,type 0/1/2 line/box/filled) | tested |
| FFF1 | C191 | CPOINT | C point(x,y) → 7C3Ah 1/0/FFFFh | tested |
| FFF4 | C1B7 | CGCURSOR | C gcursor(x,y) → GCURX/GCURY | tested |
| FFF7 | C1CE | CGPRINT | C gprint(hex string), B = 0 | tested |
| FFFA | C2AB | CCIRCLE | C circle; needs the C heap | tested (fails without C heap), not for custom code |
| FFFD | C326 | CPAINT | C paint; needs the C heap | tested (fails without C heap), not for custom code |

Bank 12h, JP table at FFE8h–FFFDh:

| Vector | Target | Name | Meaning | Status |
|---|---|---|---|---|
| FFE8 | C20F | DMSCHK | Cy = 1 if dd.mmss X ≥ 10000 | tested |
| FFEB | C26A | DMSNORM | carry ss/mm ≥ 60, round to 10 digits | tested |
| FFEE | C1B6 | CALCDMS | calculator →DMS key (no caller) | read from code, not for custom code |
| FFF1 | CE6C | DATBOOT | factory DAT-file loader (IOCS BB35) | see ch. 7.2 |
| FFF4 | C307 | VDEG | VDEG: DMS text → decimal degrees | tested |
| FFF7 | C04D | DMSSTR | DMS$: decimal degrees → d°m′s″ text | tested |
| FFFA | C019 | DMSSHOW | show dd.mmss X as DMS text via SHOWANS | tested |
| FFFD | C000 | CALCDMSANS | DMS answer if the line starts with DMS (no caller) | read from code, not for custom code |

Bank 14h, JP table at FFF1h–FFFDh:

| Vector | Target | Name | Meaning | Status |
|---|---|---|---|---|
| FFF1 | C7AB | PICERASE | ICSP bulk erase / code-protect clear (no caller) | read from code, not for custom code |
| FFF4 | C338 | PICDIS | disassemble the image into TEXT (no caller) | read from code, not for custom code |
| FFF7 | C355 | PICREAD | read the chip, then disassemble (no caller) | read from code, not for custom code |
| FFFA | C68A | PICLOAD | write the image to the PIC (menu L) | tested (A = 4 without image), not for custom code |
| FFFD | C000 | PICASM | assemble TEXT into the image (menu A) | tested (A = 2 with empty TEXT), not for custom code |

Bank 15h, JP table at FFDFh–FFFDh:

| Vector | Target | Name | Meaning | Status |
|---|---|---|---|---|
| FFDF | C38E | PASMMSG | BUSY on, row 5 "Assembling..." | tested |
| FFE2 | C397 | PDISMSG | BUSY on, row 5 "Disassembling..." | tested |
| FFE5 | C3A0 | PREADMSG | BUSY on, row 5 "Reading... DE words" | tested |
| FFE8 | C3A9 | PLOADMSG | BUSY on, row 5 "Loading... DE words" | tested |
| FFEB | C452 | PDELASK | "TEXT DELETE OK? (Y)", Cy = 0 if Y | tested |
| FFEE | C258 | PICMODE | PIC assembler menu, never returns | tested |
| FFF1 | C356 | PICINIT | 7734h = 0100h, then PICCLR | tested |
| FFF4 | C35E | PICCLR | 7732h = 7736h = 0 | tested |
| FFF7 | C1CE | INSLN | insert a blank line (IOCS BE65/BC5E) | see ch. 3 |
| FFFA | C07A | SYMROW5 | redraw symbol row 5 from 7901h (00:85A1h, used by SYM0ON BFCA / SYM0OFF BE44) | see ch. 3.6 |
| FFFD | C02B | SYMDISP | draw the status symbols from the block at HL (IOCS BC7C) | see ch. 3.6 |

### Examples in this section

| File | Shows |
|---|---|
| `examples/asm/ex5_cgfx.asm` | C pset, preset, point, line/box/filled box, gcursor and gprint from assembler |
| `examples/asm/ex5_dmschk.asm` | DMS range check and dd.mmss normalisation |
| `examples/asm/ex5_dmsstr.asm` | DMS$, VDEG and the DMS answer display |
| `examples/asm/ex5_picmsg.asm` | PIC progress messages, the Y/N prompt, PICCLR |
| `examples/asm/ex5_picmode.asm` | the PIC menu: key A with an empty TEXT area |
