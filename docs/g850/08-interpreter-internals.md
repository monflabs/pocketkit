# 8. BASIC interpreter internals

This chapter covers the IOCS entries that belong to the BASIC interpreter itself: the argument
parsers and the evaluator's helpers, variable lookup, program lines and line references, the
formatting of results, and the run state. Several of these entries had names that
guessed at a bigger job than the code does, so they were renamed. `g850.inc` still defines the
old names as aliases, so older code keeps assembling:

| New name | Old name | New name | Old name |
|---|---|---|---|
| FTOSINT (BBB6) | EVALINT | USINGREST (BDF3) | RESTPTR |
| NUMLIT (BE4D) | OPPOP | USINGEND (BE86) | CLRCONT |
| USINGSET (BEA7) | EVALINIT | RUNLOOP (BFB8) | BASRUN |
| PRTVALP (BE3B) | RUNPROG | PWCHECK (BE8C) | TSTFLAG |
| PRTVALNU (BDEA) | EXECSTMT | SHOWANS (BE68) | CALCLINE |
| USINGSAVE (BF8B) | SAVEPTRS | CONSTCALC (BCD9) | CALCANS |

Chapter 7 renamed seven more: MODEKEY (was KEYDISP), BATTCHK2 (PRNHAND), EDGETKEYD (KANAKEY),
FILESMENU (UNKNOWN BDF9), TXTCSAVE / TXTCLOAD / TXTCLOADV (BSAVE / BLOAD / BLOADV).

What a machine-code program can use:
- **arguments after `CALL`**: `CALL 259,(x,y)` with GET2INT. FTOSINT converts X to a signed
  integer (section 8.1);
- **variables by name** without parsing text: VARADDR (8.2);
- **line references**: `*label`, `"label"` or a number. FINDLINE and GOTOLINE find the line,
  LN2BUF lists it and RENUM renumbers the program (8.3);
- **result display**: USING formats from a string (USINGSET), and the RUN-mode calculator
  display (SHOWANS, 8.4).

**Can machine code run a BASIC statement or the whole program?** None of the entries in this
chapter does it.
- PRTVALNU (BDEAh) and PRTVALP (BE3Bh) are number formatters (8.4).
- RUNLOOP (BFB8h) enters the RUN-mode command loop. It does not start the program (8.5).

To use a statement from machine code, call its handler with IX on the argument text, as the
GSTMT macro does for the graphics statements ([Helper macros](macros.md)). The statement loop itself (00:A26Eh,
chapter 3.10) is not an IOCS entry. A routine started by CALL from a running program can still run
a BASIC subroutine: the BGOSUB macro ([macros: arguments of BASIC CALL and return values](macros.md#arguments-of-basic-call-and-return-values)) jumps into the statement loop at A3FEh with
its own `:GOSUB ref:CALL resume` text. Statement-loop facts it relies on (read from code,
confirmed by its tests):
- a statement handler is called from 00:A357h, so its return address is A35Ah;
- a BASIC error only sets Cy and ERRCODE, and the loop reports it (A763h) and then returns
  (A3B7h);
- GOSUB frames are 2-byte text pointers at 79xxh indexed by 79F4h (50h…64h, 10 levels), and
  RETURN loads the pointer into 7F3Ah and sets 7F36h bit 3 ("jump");
- the error report finds the line by walking the program from its start up to the error
  address (02:F30Fh).

**How to call these entries.** Call each entry with a plain `CALL`, as for any IOCS entry. The
name in `g850.inc` gives the address: `CALL FTOSINT` is `CALL BBB6h`. Most of these entries are
far-call stubs: the code at BBB6h is `CALL 93CBh / DEFB 02h / DEFW FF10h`. It maps bank 02h,
calls the vector 02:FF10h, then maps the previous bank back. Vector 02:FF10h is a `JP ED8Ch`, the
routine itself. The tables give the routine's address ("far call 02:ED8Ch") so that you can find
it in a disassembly. The vectors themselves are listed in chapters 9 and 10. The entries marked
"bank 0" are ordinary bank-0 code.

Status words, as in the other chapters: **tested** = run on the emulator (an example, or a raw
rt850 probe where noted); **read from code** = disassembled only.

All the examples are tested.

## Summary

| Address | Name | What it really does | Status |
|---|---|---|---|
| **8.1 Arguments and evaluator helpers** | | | |
| BBB6 | FTOSINT | X → signed 16-bit integer (−32768..32767). It does **not** evaluate | tested |
| BC3A | GET2INT | parse `(expr,expr)` → HL, DE as signed integers | tested |
| BF7F | FTOLINE | X → line number 1..65279 | tested |
| BE4D | NUMLIT | number-literal parser; 7F33h bit 1 = digits only | tested |
| BF01 | EVALVAR | evaluator operand: variable name at IX → X | tested |
| BEF5 | FSTKLVL | B = evaluator stack index, Z = empty | tested (raw) |
| **8.2 Variables** | | | |
| BE9B | VARADDR | find or create a variable whose name is in 7F0Ah/7F0Bh | tested |
| BF43 | VARHDR | write a new variable's name at IY, set 79FCh | tested (raw) |
| BF3D | ZEROALLOC | zero (7F08h) bytes after IY | tested (raw) |
| **8.3 Line references and program lines** | | | |
| BF73 | PARSELREF | parse `*label`, `"label"`, digits or `1Fh hi lo` | tested |
| BF6D | PARSELNUM | the same without labels; A = first character | tested |
| BE6E | FINDLINE | find a line by number or label in X | tested |
| BF67 | GOTOLINE | FINDLINE for GOTO: (7F3Ah) = line + 2, IX kept | tested |
| BBC8 | LN2BUF | line → 7C00h as "number space text" | tested |
| BB98 | RENUM | the RENUM command on argument text | tested |
| BB9E | LISTCMD | the LIST command: show the program from a line | tested |
| BBD1 | CMD_IF | the one-line IF statement handler | tested (raw) |
| BE80 | NEXTSTMT | store a pointer to the next statement | tested |
| **8.4 Result formatting and USING** | | | |
| BEA7 | USINGSET | USING format string in X → 79F8h–79FBh | tested |
| BE3B | PRTVALP | PRTVAL after clearing the sticky exponent flag | tested |
| BDEA | PRTVALNU | PRTVAL with USING suspended | tested |
| BF8B | USINGSAVE | save the USING format in 79D2h, then USINGCLR | tested |
| BDF3 | USINGREST | restore the USING format from 79D2h | tested |
| BE86 | USINGEND | end a direct-mode USING (7964h bit 0) | tested |
| BE68 | SHOWANS | display X right-aligned, like the RUN-mode calculator | tested |
| BE47 | SAVEANS | store X as the result: 79A0h (recalled by the ANS key) and 79C8h | tested |
| BCD9 | CONSTCALC | apply CONST, then SAVEANS | tested |
| **8.5 Run state and mode** | | | |
| BE26 | CLRRUNFL | reset the run state: USING, WAIT, DATA pointer, flags | tested |
| BFF7 | MODERESET | reset the BASIC state, clear the screen, ">" prompt | tested |
| BFB8 | RUNLOOP | RUN-mode command loop; never returns | tested |
| BE8C | PWCHECK | NZ if in direct mode with a password set | tested |

### Interpreter RAM used in this chapter

| Address | Meaning |
|---|---|
| 7F0Ah/7F0Bh | variable name: first character, second character + type bits (see 5.13) |
| 7F08h | element size / byte count for the variable routines |
| 7F33h | parser flags: bit 1 create variable / line-number literal, bit 2 string, bit 3 array, bit 4 fixed A–Z, bit 5 "reading" (missing variable reads as 0) |
| 7F36h | run flags: **bit 1 = direct mode** (a command typed at the prompt), bit 6 = a statement follows IF |
| 7F37h | evaluator state: bit 1 operand seen, bit 5 closing `)` seen (GET2INT tests it) |
| 7F38h | saved text pointer (several routines swap IX with it and back) |
| 7F3Ah / 7F3Ch | line pointer / line number (chapter 6.3) |
| 79B5h/79B6h | BASIC `CALL`: saved text pointer, reloaded into IX after the routine returns |
| 79A0h | last numeric result, which the ANS key recalls (tested on rt850 with different values in 79A0h and 79C8h: ANS shows the one at 79A0h) |
| 79C8h | a second copy of the result, written by SAVEANS; XSWAPM exchanges X with it |
| 7990h / 796Dh | CONST constant / CONST operator character |
| 79D2h–79D5h | saved USING format (USINGSAVE / USINGREST) |
| 79DAh | display flags: bit 0 = show direct-mode results (set at the RUN prompt) |
| 7923h | cursor row of the RUN-mode output |
| 79E5h | WAIT value; 79FEh DATA (READ) pointer |

---

## 8.1 Arguments and evaluator helpers

### Arguments after BASIC `CALL`

The BASIC CALL handler (00:9555h, chapter 4.10) evaluates the address and saves the text
pointer in **79B5h/79B6h**. It enters the routine with IX = the last character of the address,
so (IX+1) is the next character of the statement. After `RET` it reloads IX from 79B5h, and
BASIC continues from there. So a routine can read more arguments after the address: parse them
from IX, then store the new IX in 79B5h. `CALL 259,(x,y)` works like this:

```asm
handler: ld   a, (ix+1)
         cp   ','
         ret  nz            ; no arguments
         inc  ix            ; IX on ',' = the byte before '('
         call GET2INT       ; HL = x, DE = y
         ret  c
         ...                ; use HL, DE
         ld   (79B5h), ix   ; BASIC goes on after the ')'
         ret
```

The CALL handler clears Cy on return, so the routine cannot report an error to BASIC. A
syntax error in the arguments shows up when BASIC parses the text the routine did not consume.
Tested: `examples/asm/exi_callargs.asm` runs the CALL handler on the text `259,(-5,A*2)`.
The macros `ARGINT`, `ARGUINT`, `ARGNUM`, `ARGSTR` and `ARGXY` ([macros: arguments of BASIC CALL and return values](macros.md#arguments-of-basic-call-and-return-values)) do this parsing for each argument type, `ARGARRAY` passes a whole array, and `RETNUM` / `RETSTR` / `STXVAR` return results in BASIC variables.

### FTOSINT — BBB6

| | |
|---|---|
| What it is | **X → signed 16-bit integer.** It does not evaluate text. It is FTOINTM (BF31h, chapter 5.7) with the mode fixed to 0Ah (far call 02:ED8Ch) |
| How to call | direct CALL |
| Inputs | packed X |
| Outputs | HL = DE = (7F18h) = −32768..32767 (two's complement); the fraction is truncated toward zero. 7F32h = 0Ah, bit 7 set for a negative value |
| Errors | Cy = 1: 7F34h = 33h out of range (32768, −32769); 90h if X is a string |
| Destroyed | AF, BC, DE, HL; X |
| Notes | Graphics statements use it for coordinates. 15 calls: bank 0Dh (7, graphics statements), 0Fh (4, SPOUT/SPINP arguments), 10h (4, C-library graphics) |
| Status | tested (−1234.7 → FB2Eh, 32767, −32768 → 8000h, 40000 → 33h, string → 90h) |
| Example | `exi_callargs.asm` |

### GET2INT — BC3A

| | |
|---|---|
| What it is | parse `(expr1,expr2)` and return both as signed integers (far call 02:F627h). The graphics statements use it for `(x,y)` |
| Inputs | IX = the byte before `(`; spaces are skipped. The text may be plain ASCII or tokenised |
| Outputs | HL = expr1, DE = expr2, both −32768..32767. A = the first non-space character after `)`, IX = the byte before it (the `)` itself when no space follows) |
| Errors | Cy = 1 and 7F34h: 10h if `(`, `,` or `)` is missing; 33h out of range; 90h a string argument |
| Destroyed | AF, BC, DE, HL, IY; X, Y and the evaluator stacks (each expression goes through EVAL, BFBBh) |
| Notes | The expressions are full BASIC expressions with variables and functions. The second must end with `)`: GET2INT checks 7F37h bit 5, which EVAL sets when it stops at an unmatched `)` |
| Status | tested (`(3,4)`, `( 3 , 4 )`, `(-5,A*2)`, `(3,4` → 10h, `(3,"A")` → 90h) |
| Example | `exi_callargs.asm` |

### FTOLINE — BF7F

| | |
|---|---|
| What it is | X → line number (FTOINTM mode 01h; far call 02:ED7Dh). Chapter 5.7 lists it among the integer conversions |
| Outputs | DE = HL = (7F18h) = 1..65279, fraction truncated |
| Errors | Cy = 1, 7F34h = 33h for 0, negative or > 65279 |
| Notes | No string check: a string in X is read as a number |
| Status | tested (12.5 → 12, 65279 → FEFFh, 0 / 65280 / −10 → 33h) |
| Example | `exi_parse.asm` |

### NUMLIT — BE4D

| | |
|---|---|
| What it is | **the number-literal parser**, not an operator-stack pop. It is STR2NUM (BF91h, 02:E073h) entered after its `LD HL,7F33h / RES 1,(HL)` (02:E078h), so 7F33h bit 1 is **not** cleared. The far call goes to the bank-02h vector 02:FF2Bh, which jumps to 02:E078h |
| Inputs | IX = text − 1. 7F33h bit 1 = 1: line-number literal, digits only; 0: a full decimal literal as STR2NUM |
| Outputs | packed X; IX on the last character used |
| Notes | With bit 1 set, `12.5` gives 12 and IX stops on the `2`; `1E3` gives 1. PARSELNUM uses this entry |
| Status | tested |
| Example | `exi_parse.asm` |

The real operator-stack pop is the code right after it (02:E082h). It takes a byte from page
7Ah at index (79D6h) into 7F0Bh, and is not an IOCS entry.

### EVALVAR — BF01

| | |
|---|---|
| What it is | the evaluator's operand handler for a variable (far call 02:DEA1h) |
| Inputs | IX **on** the first letter of the name (not text − 1). 7F37h bits 1 and 5 clear (otherwise error 10h: "operand where an operator is expected") |
| Outputs | simple variable: X = its value; a missing dynamic variable reads as 0 (or an empty string) and is not created. IY = value − 1, IX on the last character of the name, 7F37h bit 1 set. Array name: the name is pushed on the operator stack for the index expression that follows |
| Errors | Cy = 1, 7F34h = 10h |
| Notes | Inside an expression, EVAL calls it. For custom code, VARADDRP (BEA1h) or EVAL are the documented ways in (chapter 5) |
| Status | tested for simple variables (B = 7 → X = 7; missing AB → 0); the array path is read from code |
| Example | `exi_parse.asm` |

### FSTKLVL — BEF5

| | |
|---|---|
| What it is | read the evaluator stack index (chapter 5.6), far call 02:DB58h |
| Outputs | B = (79F5h). Flags from `CP 10h`: Z = 1 when the stack is empty, Cy = 1 if below 10h. A is kept; C = A, HL = 79F5h |
| Status | tested (79F5h = 18h → NZ; 10h → Z) |
| Example | `exi_parse.asm` |

## 8.2 Variables

Chapter 5 part 3 covers the variable formats, VARNAME, VARFIND, VARADDRP and ARRADDR. These
three are the pieces below VARADDRP.

### VARADDR — BE9B

| | |
|---|---|
| What it is | VARADDRP (BEA1h) without the name parsing (far call 02:E1C6h) |
| Inputs | 7F0Ah = first character; 7F0Bh = second character with the type bits of chapter 5.13 (0 for A–Z, +40h for a two-letter string). 7F33h: bit 4 = fixed variable A–Z, bit 2 = string, **bit 1 = create if missing**, bit 3 = array (goes to the array path), bit 6 must be 0 |
| Outputs | found or created: IY = HL = address of the value − 1 (78C7h for A, 78B7h for C); for a dynamic variable A = (7F08h) = element size (08h / 10h). Missing with bit 1 clear: **Z = 1, A = 0**, IY not changed |
| Errors | Cy = 1: 10h (bit 6 set), 60h no memory to create the variable |
| Creating | the new entry goes below (79FCh): 2 name bytes, length, element size, 8 or 16 zero bytes (via VARHDR + ZEROALLOC) |
| Destroyed | AF, BC, DE, HL, IY. IX is kept (the routine swaps it with 7F38h and back) |
| Status | tested (create XY, write 12.5, read back with EVAL "XY*2" = 25; C → 78B7h; missing QQ → Z) |
| Example | `exi_varaddr.asm` |

Fixed variables need no ROM call (78C8h − 8·(v − 'A')). VARADDR is for dynamic names such as
XY or AB$, which machine code can thus create and fill for a BASIC program.

### VARHDR — BF43 and ZEROALLOC — BF3D

| | |
|---|---|
| What they are | two steps of creating a variable or array (DIM, VARADDR). VARHDR (02:E3A1h): (79FCh) = IY, (IY) = (7F0Ah), (IY+1) = (7F0Bh), IY + 1. ZEROALLOC (02:E3CAh): writes (7F08h) zero bytes at IY+1… and returns IY = HL = the last byte written |
| Notes | VARHDR moves the start of the variable table to IY without checking memory or writing the length bytes |
| Status | tested (raw probe); **not for custom code**: they write a half-built entry; use VARADDR, which checks memory and writes a complete entry |

## 8.3 Line references and program lines

A line reference in a statement (GOTO, GOSUB, RESTORE, RENUM, LIST…) is one of the following:
- `*label`;
- `"label"`;
- a line number in ASCII digits;
- the token `1Fh hi lo`, which TOKENIZE writes for a GOTO target followed by `:` or the end
  of the line (chapter 6.3).

A label belongs to the line that **starts** with `*label` or `"label"`.

### PARSELREF — BF73

| | |
|---|---|
| What it is | parse a line reference (far call 02:E6DCh) |
| Inputs | IX = text − 1 (spaces are skipped) |
| Outputs | `*label` or `"label"`: X = string descriptor of the label, copied to the string buffer 7E00h (79F7h reset first); A = FFh. Digits: X = the number (digits only, 7F33h bit 1 set); A = FFh. `1Fh hi lo`: **(7F18h)** = the number, X untouched, A = 0, Z = 1. IX = the last character used |
| Errors | Cy = 1, 7F34h = 10h for anything else (a variable name, for example) |
| Status | tested (`*AB:` → "AB", `"XY"`, `30`, `1F 00 1E`, `12.5` → 12, `A` → 10h) |
| Example | `exi_findline.asm` |

### PARSELNUM — BF6D

| | |
|---|---|
| What it is | the numeric half of PARSELREF (02:E6E7h): it starts after PARSELREF has read the first character |
| Inputs | **A = the first character and IX on it** (not text − 1) |
| Outputs | as PARSELREF for digits and `1Fh hi lo`; anything else → Cy, 10h |
| Status | tested (A = '3' on "30" → X = 30; A = 1Fh → (7F18h) = 30; `*` → 10h) |
| Example | `exi_parse.asm` |

### FINDLINE — BE6E

| | |
|---|---|
| What it is | find the target of GOTO/GOSUB/RESTORE given in X (far call 02:EABEh) |
| Inputs | X = a line number (number) or a label (string descriptor) |
| Outputs | Cy = 0: IX = HL = (7F3Ah) = the line (its number high byte), (7F3Ch) = BC = its number |
| Errors | Cy = 1, 7F34h = 40h if not found. A number search then leaves (7F3Ah)/(7F3Ch) = the next higher line, as LINEFIND does, or the end marker and 0. 33h for a bad number (FTOLINE) |
| Number search | if **7F36h bit 1** (direct mode) is set, it searches from the program start, like LINEFIND. Otherwise it starts at the line after the one containing **(7F38h)** (the interpreter's current text pointer) and restarts from the beginning when the target is lower. It finds the scan start by looking for 0Dh from (7F38h) onward, so (7F38h) must point into a program line. With (7F38h) = 0 it scanned RAM from 0001h (slow, correct only by luck) |
| Label search | always from the program start; whole-label match (`"A"` does not find `*AB`) |
| Destroyed | AF, BC, DE, HL, IX, IY; Y and the evaluator stack slot 7A10h |
| Notes | For numbers from machine code, LINEFIND (BF5Bh) is simpler. FINDLINE is the way to find **labels** |
| Status | tested (number with 7F36h bit 1; labels `*AB` and `"XY"`; missing → 40h) |
| Example | `exi_findline.asm` |

### GOTOLINE — BF67

| | |
|---|---|
| What it is | the GOTO/GOSUB target lookup (02:EBA5h): (7F38h) = IX, FINDLINE, IX restored |
| Inputs | X as FINDLINE. IX = the current text pointer (used as the start of a relative number search) |
| Outputs | Cy = 0: **(7F3Ah) = line + 2**, the length byte (the "byte before the first statement" where the statement loop continues), (7F3Ch) = number, IX unchanged, HL = line + 2 |
| Errors | as FINDLINE |
| Notes | Setting (7F3Ah) alone does not jump: the statement loop must take it up. For custom code it is FINDLINE with the address in the form the interpreter wants |
| Status | tested (label "XY" → line 50 + 2; number 30 with 7F36h bit 1; IX preserved) |
| Example | `exi_findline.asm` |

### LN2BUF — BBC8

| | |
|---|---|
| What it is | LISTLINE (BD6Fh, chapter 6.3) with a space instead of `:` after the number (far call 01:D898h) |
| Inputs | (7F3Ah) = line (number high byte) |
| Outputs | 7C00h = `number space text` + 0Dh (`30 GOTO 10`), and the rest of 7C00h–7CFFh = 0Dh. On the end marker (FFh) it writes just 0Dh. No space in TEXT mode (7902h bit 3) |
| Destroyed | AF, BC, DE, HL, IX, IY |
| Notes | This is the form the line editor shows a program line in |
| Status | tested |
| Example | `exi_findline.asm`, `exi_renum.asm` |

### RENUM — BB98

| | |
|---|---|
| What it is | the RENUM command (far call 01:E053h) |
| Inputs | IX = text − 1 of the arguments `[new][,[old][,step]]`, 0Dh at the end (empty = 10, first line, 10). Numbers in ASCII or as `1Fh hi lo`; `old` may also be a label |
| Outputs | Cy = 0: lines renumbered from `old` on; every `1Fh hi lo` reference is updated. Then CLRRUNFL (BE26h) |
| Errors | Cy = 1, 7F34h: 41h a number would exceed 65279, or a bad argument; 43h `new` is not above the line before `old`; 40h `old` does not exist; 10h syntax. **The program is unchanged on error**. An empty program returns at once |
| Notes | `old` is looked up with FINDLINE: set 7F36h bit 1 first (as in direct mode), otherwise (7F38h) is used (see FINDLINE). Sets 7F36h bit 5 during the work |
| Destroyed | AF, BC, DE, HL, IX, IY; 7A60h–7A65h |
| Status | tested (defaults; `100,,5` → 100/105/110 and `GOTO 100`; `100,20`; `15,20`; `100,25` → 40h; `65000,,1000` → 41h) |
| Example | `exi_renum.asm` |

### LISTCMD — BB9E

| | |
|---|---|
| What it is | the PRO-mode LIST command (far call 01:C8D8h) |
| Inputs | IX = text − 1 of the argument: a line reference, or nothing (0Dh) for the first line. 7F36h bit 1 set (direct mode), as for RENUM |
| Outputs | the screen is redrawn with the program from the first line ≥ the argument, in the editor's layout (`20:PRINT A`, one line per row). (7F3Ah) = that line, IX = 7DFEh, Cy = 0. Empty program: nothing shown, Cy = 0 |
| Side effects | 79DAh bit 2 set and bit 5 cleared: editor state. The caller (0F:C78Eh) then enters the editor unless bit 2 is set |
| Errors | Cy = 1: 40h if the argument is above the last line; 10h for text after the argument |
| Status | tested (LIST 20, LIST 25 → from line 30, LIST alone, `20 A` → 10h). Usable to show a page of the program; the editor state flags are left behind |
| Example | `exi_state.asm` |

### CMD_IF — BBD1

| | |
|---|---|
| What it is | the one-line IF statement handler (far call 02:EBC3h; the block IF is in bank 0Eh, chapter 3.10) |
| Inputs | IX = text − 1 after the IF token |
| What it does | evaluates the condition; a string is true if not empty, a number if not 0. **False**: skips to the matching ELSE (`FEh 76h`, counting nested IFs `FEh 56h`) or to the end of the line; returns NC, IX before 0Dh. **True** with a statement keyword next: sets 7F36h bit 6 and returns with IX before it. **True** with THEN (`FEh 54h`): a line reference does a GOTO (sets (7F3Ah) for the statement loop); `THEN var=…` assigns |
| Errors | Cy = 1: 10h if neither a keyword nor THEN follows |
| Status | tested (raw: A=5 true and false; `1 THEN 30` → (7F3Ah) = line 30 + 2). **Not for custom code**: it hands control back to the statement loop through 7F36h and 7F3Ah |

### NEXTSTMT — BE80

| | |
|---|---|
| What it is | store where execution continues after the current statement (far call 0E:C6E7h). FOR and GOSUB use it to remember their return point |
| Inputs | IX = the byte before the scan (spaces are skipped); DE = address of a 2-byte cell |
| Outputs | next character `:` → (DE) = address of the `:`; 0Dh followed by another line → (DE) = that line's length byte; 0Dh at the end of the program → (DE) = address of the 0Dh; anything else → nothing stored. Both stored forms are "byte before the next statement". IX is returned unchanged when there are no spaces |
| Status | tested |
| Example | `exi_parse.asm` |

## 8.4 Result formatting and USING

### USINGSET — BEA7

| | |
|---|---|
| What it is | **the USING format parser** (far call 0F:C3C3h): turns a format string into the USING variables of chapter 5.8 |
| Inputs | X = string descriptor of the format (7F15h/7F16h address, 7F17h length). No type check: a number in X is read as a descriptor |
| Outputs | 79F8h flags (20h `,`, 08h `^`), 79F9h `#` before the point, 79FAh decimals + 1, 79FBh number of `&` (string field width). Length 0 → USINGCLR (USING off) |
| Errors | Cy = 1, 7F34h = 71h (bad format: `#Q`, or `,` combined with `^`); USING is then off |
| Status | tested (`###.##` → 00 03 03; `####,###.##` → 20 07 03; `##.##^` → 08 02 03; `&&&` → 79FBh = 3) |
| Example | `exi_using.asm` |

So `USING "fmt"` from machine code is: X = string descriptor, USINGSET, then PRTVAL (or
FN_MDF + PRTVAL, chapter 5.8), then USINGCLR.

### PRTVALP — BE3B

| | |
|---|---|
| What it is | **PRTVAL for PRINT** (far call 02:EF25h): clears bits 0–1 of 79DFh (the sticky exponent flags of chapter 5.8) and sets 7964h bit 6, then joins PRTVAL (02:EF33h = BF85h) just after its `RES 6,(7964h)`. It runs no program |
| Outputs | as PRTVAL: 25 characters at 7A80h, point at 7A8Bh; 7964h bit 6 cleared again |
| Status | tested (1234.5 with 79DFh bit 0 set → normal format `1234.500000000`) |
| Example | `exi_using.asm` |

### PRTVALNU — BDEA

| | |
|---|---|
| What it is | **PRTVAL without USING** (bank 0, A91Ch): USINGSAVE (save and clear USING), 7F33h = 2, 79E7h = 0, 79DFh bit 0 cleared and bit 1 set, PRTVAL, 79DFh bit 1 cleared, USINGREST. It executes nothing |
| Outputs | 7A80h as PRTVAL with all digits; the USING format is unchanged afterwards. Returns with **bank 1** mapped |
| Status | tested (1234.5 with USING `####,###.##` → `1234.500000000`, USING kept) |
| Example | `exi_using.asm` |

### USINGSAVE — BF8B and USINGREST — BDF3

| | |
|---|---|
| What they are | save / restore the USING format. USINGSAVE (far call 0F:C3B7h): copies 79F8h–79FBh to 79D2h–79D5h, then USINGCLR. USINGREST (bank 0, A943h): copies 79D2h–79D5h back. STR$ uses the pair to format without USING |
| Outputs | USINGSAVE: HL = 0. USINGREST: HL = (79D4h) |
| Status | tested |
| Example | `exi_state.asm` |

### USINGEND — BE86

| | |
|---|---|
| What it is | end a direct-mode USING (far call 01:C47Ch): if 7964h bit 0 is set, clear it, USINGCLR, and return NZ with A = 1; otherwise return Z with A unchanged |
| Notes | 7964h bit 0 marks a USING format in force for a direct command; SHOWANS rounds with it (read from code). GOTO from direct mode calls USINGEND |
| Status | tested |
| Example | `exi_state.asm` |

### SHOWANS — BE68

| | |
|---|---|
| What it is | **show a result as the RUN-mode calculator does** (bank 0, A9D1h) |
| Inputs | numeric X. To display: 79DAh bit 0 set (it is at the RUN prompt) and (7923h) = the cursor row |
| Outputs | X is formatted right-aligned into 24 characters at 7A60h and copied to **7F10h–7F27h** (X, Y and Z are overwritten by the text). With 79DAh bit 0 it is printed at column 0 of row (7923h) + 1, scrolling at row 5; (7922h) = column 23, row. If 7904h bit 6 (PRINT=LPRINT) the line also goes to the printer. A DMS value (7F11h bit 2) goes to the DMS display path |
| Errors | Cy = 1 from the formatting or the printer |
| Notes | Integers come out with a point: `4115.` (same as typing `4115` at the RUN prompt on the emulator). If 7964h bit 0 is set, X is first rounded to the USING decimals. A string in X takes another path that prints the text at (79CDh) with length (79CFh) and uses IX (read from code) |
| Status | tested for numbers |
| Example | `exi_calcline.asm` |

### SAVEANS — BE47

| | |
|---|---|
| What it is | store the ANS value (bank 0, A8C5h) |
| Outputs | Y = X. For a number: 79A0h = X and Cy = 1 (and, with 79D8h bit 4, a bank-2 adjustment at 02:FF1Fh, read from code). Always: **79C8h = X**. The ANS key recalls 79A0h (tested on rt850 with different values in 79A0h and 79C8h: ANS shows the one at 79A0h) |
| Notes | XSWAPM (BDE7h, chapter 5) exchanges X with this slot |
| Status | tested |
| Example | `exi_calcline.asm` |

### CONSTCALC — BCD9

| | |
|---|---|
| What it is | the CONST step of a direct calculation (bank 0, A67Fh) |
| What it does | if X is a number and CONST is on (7903h bit 3): X = X op constant, using the constant at 7990h and the operator character at 796Dh (`+ - * /`) through CALCOP 13:FFA3h, then SAVEANS; with 7904h bit 6 it also prints. Otherwise just SAVEANS |
| Errors | Cy = 1 and 7F34h from the arithmetic |
| Status | tested (CONST `*3`, X = 5 → 15, ANS = 15; CONST off → only SAVEANS) |
| Example | `exi_calcline.asm` |

## 8.5 Run state and mode

### CLRRUNFL — BE26

| | |
|---|---|
| What it is | reset the run state (bank 0, ADC6h); RENUM, DELLINES, file loading and MODERESET call it |
| What it does | 7F35h &= C0h, 7F37h &= 3Fh, 7965h &= E1h, 797Dh = 0, 7931h = 0, 79D7h &= F3h, 79D8h = (79D8h & CAh) \| 02h, **79E5h/79E6h = 0 (WAIT)**, 79D9h &= F9h, 79DAh bit 6 cleared, **USINGCLR**, **79FEh = (79E1h) + 3 (DATA pointer to the first line)** |
| Destroyed | AF, HL |
| Status | tested (raw probe, and inside MODERESET in `exi_basrun.asm`) |

### MODERESET — BFF7

| | |
|---|---|
| What it is | reset the BASIC state (bank 0, AD88h) |
| What it does | 7F36h bit 2 cleared; 7964h, 77ABh, 779Ah and 7980h–7987h = 0; clears the screen and prints the `>` prompt at 0,0 (A950h; the input buffer 7C00h is filled with 0Dh); 7901h &= 06h, 7902h &= 78h, 7903h &= 7Dh (unlocks the mode keys), 7904h &= 60h; redraws the status symbols; then CLRRUNFL |
| Returns | yes |
| Status | tested |
| Example | `exi_basrun.asm` |

### RUNLOOP — BFB8

| | |
|---|---|
| What it is | the entry of the RUN-mode command loop (bank 0, 961Ah). BASMODE (BD48h) maps bank 1 and jumps to 01:FFCDh (C289h), which ends with `LD SP,7FFEh / JP BFB8h` |
| What it does | MODERESET, (7F3Ah) = first program line, shows `RUN MODE` and the `>` prompt, then waits for keys in the command loop. **It does not run the program** |
| Returns | never. It does **not** reset SP, so the caller's stack is lost |
| Notes | Use BASMODE (BD48h) to leave machine code; it sets SP first |
| Status | tested (`@jump`: halts in the key wait with `RUN MODE` / `>`) |
| Example | `exi_basrun.asm` |

### PWCHECK — BE8C

| | |
|---|---|
| What it is | password guard (far call 0E:D241h): NZ only if 7F36h bit 1 (direct mode) **and** 79D9h bit 4 (password set) are set; otherwise Z |
| Notes | POKE and other statements refuse with error 93h on NZ (chapter 3.10) |
| Status | tested |
| Example | `exi_state.asm` |

---

## Examples

| File | Shows |
|---|---|
| `exi_callargs.asm` | arguments after BASIC CALL with GET2INT; FTOSINT |
| `exi_varaddr.asm` | create and find variables by name with VARADDR |
| `exi_findline.asm` | PARSELREF, FINDLINE and GOTOLINE with labels and numbers; LN2BUF |
| `exi_renum.asm` | RENUM from machine code, error case, listing with LN2BUF + NEXTLINE |
| `exi_using.asm` | USINGSET (USING from a string), PRTVAL, PRTVALP, PRTVALNU |
| `exi_calcline.asm` | SHOWANS, SAVEANS (ANS), CONSTCALC (CONST) |
| `exi_parse.asm` | NUMLIT, FTOLINE, PARSELNUM, EVALVAR, NEXTSTMT, FSTKLVL |
| `exi_state.asm` | USINGSAVE, USINGREST, USINGEND, PWCHECK, LISTCMD |
| `exi_basrun.asm` | MODERESET, CLRRUNFL, RUNLOOP (never returns) |
