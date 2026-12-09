# Helper macros (g850mac.inc)

This page is about the kit, not the ROM. `inc/g850mac.inc` wraps the most common call sequences of the guide's chapters 2–6 in macros for z88dk-z80asm; [2.7](02-basics.md#27-the-include-files-and-helper-macros) introduces it with the other include files. A macro only produces code where it is used, so including the file costs nothing. Every macro on this page is run by the `exm_*.asm` examples (and by `ex_macros.asm`), and all of them are tested.

```asm
        include "g850.inc"      ; constants: always first
        include "g850mac.inc"   ; macros
        org     0100h
```

## Summary

| Macro | Purpose | Bytes | Example |
|---|---|---|---|
| `FAR v` | inline call to a routine in another bank | 11 | `exm_far.asm` |
| `label: FSTUB v` | body of a far-call stub | 6 | `exm_far.asm` |
| `MAPBANK n` / `UNMAPBANK` | map a ROM bank to read its data, then restore | 13 / 8 | `exm_bank.asm` |
| `CLRSCR` | clear the text screen | 10 | `exm_text.asm` |
| `PRINTAT row, col, "text"` | print a string literal | 13 + length | `exm_text.asm` |
| `PUTCAT row, col, char` | print one character | 8 (7 with a register) | `exm_text.asm`, `exm_math.asm` |
| `GINIT mode` | drawing mode and solid pattern | 11 | `exm_graph.asm` |
| `GPSET x, y` | plot a point | 17 | `exm_graph.asm` |
| `GLINE x1, y1, x2, y2` | line | 29 | `exm_graph.asm` |
| `GBOX x1, y1, x2, y2` | rectangle outline | 29 | `exm_graph.asm` |
| `GBOXF x1, y1, x2, y2` | filled rectangle | 29 | `exm_graph.asm` |
| `GPAINT x, y, pattern` | flood fill | 19 | `exm_graph.asm` |
| `GPOINT x, y` / `GPOINTHL` | read a dot (BASIC POINT) | 76 / 70 | `exm_point.asm` |
| `GSTMT v, "args"` | run a BASIC graphics statement | 18 + length | `exm_graph.asm`, `exm_gstmt.asm` |
| `SOUND tone, cycles, count` | beep | 19 | `exm_sound.asm`, `exm_soundbrk.asm` |
| `LDX addr` / `STX addr` | copy a number into / out of X | 11 | `exm_math.asm` |
| `EVALSTR "expr"` | evaluate a BASIC expression | 23 + length | `exm_math.asm` |
| `FNBEGIN` / `FNARG` | start a function call / push X as an argument | 9 / 19 | `exm_bfn.asm` |
| `BFN token` / `BFNN token, n` | call a BASIC function or operator by its token | 33 | `exm_bfn.asm` |
| `LDXSTR` | X = the string at HL, length A | 11 | `exm_bfn.asm` |
| (`EVALSTR` for PI, FRE, INKEY$, INP) | the functions BFN cannot call | — | `exm_bfn.asm`, `exm_evalfn.asm` |
| `WAITCHAR` | wait for a character, mode keys ignored | 13 | `exm_keys.asm` |
| `WAITKEYCODE` | wait for a key, raw key code | 3 | `exm_keys.asm` |
| `WAITRELEASE` | wait until no key is down | 5 | `exm_keys.asm` |
| `INPUTLINE row` | read a line of text | 69 | `exm_keys.asm` |
| `INPUTNUM row` | read a number or expression | 91 | `exm_keys.asm` |
| `PRINTNUM row, col` | print X as BASIC does | 47 | `exm_numprint.asm` |
| `PRINTINT row, col` | print HL, signed | 53 | `exm_numprint.asm` |
| `PRINTUINT row, col` | print HL, unsigned | 83 | `exm_numprint.asm` |
| `PRINTHEX8 row, col` | print A in hex | 31 | `exm_numprint.asm` |
| `PRINTHEX16 row, col` | print HL in hex | 30 | `exm_numprint.asm` |
| `TOBASIC` | leave the program for the BASIC prompt | 3 | `exm_exit.asm` |
| `ARGINT` / `ARGUINT` | next BASIC CALL argument as a signed / unsigned integer in HL | 34 | `exm_callargs.asm` |
| `ARGNUM` / `ARGSTR` | next CALL argument as a number in X / a string (HL, B) | 40 / 47 | `exm_callargs.asm` |
| `ARGXY` | next CALL argument `(x,y)`: HL, DE | 29 | `exm_callargs.asm` |
| `ARGARRAY` | next CALL argument `X()`: a whole DIMed array, in place | 118 | `exm_callarr.asm`, `exm_callarrs.asm` |
| `RETARRAY` | like ARGARRAY, but creates (DIMs) the array if needed: return a whole array | 313 | `exm_retarr.asm`, `exm_retarrerr.asm` |
| `BGOSUB "ref"` | run a BASIC subroutine (GOSUB) from a CALLed routine and come back | 269 + length of ref | `exm_bgosub.asm`, `exm_bgosubfor.asm`, `exm_bgosubforret.asm`, `exm_bgosuberr.asm` |
| `RETNUM` / `RETSTR` | return X / a text (HL, B) to BASIC in the variable named by the next CALL argument | 59 / 85 | `exm_callret.asm` |
| `STXVAR c` | store X into the fixed variable c (A–Z) | 11 | `exm_callret.asm` |
| `AUTOSTART addr` / `AUTOSTOP` | start code by itself at the BASIC prompt / cancel | 32 / 4 | `exm_autostart.asm` |

The sizes were measured by assembling each macro alone with z88dk-z80asm. A text argument adds its length. `HEXDIGITS_` (25 bytes) is an internal helper of PRINTHEX8 and PRINTHEX16, not meant to be used on its own.

`inc/math.inc` is not a macro file: it holds the far-call stubs `FN_xxx` and five helper subroutines. Section [The math.inc routines](#the-mathinc-routines) lists them.

**General rules**
- **Registers.** Unless the entry says otherwise, a macro destroys AF, BC, DE and HL, like the ROM routine it calls. The alternate registers may be destroyed by the ROM routines too.
- **Arguments.** An argument may be any assembler expression: a number, a name from g850.inc, or a label. Arguments become immediate operands (`ld hl, x`), so **they cannot be registers**. The exceptions are the 8-bit arguments loaded with `ld a, …`: `PUTCAT`'s `char` (`PUTCAT 2, 6, a` works), `GINIT`'s `mode`, `SOUND`'s `tone` and `GPAINT`'s `pattern` (for GPAINT not H, L, D or E, which are loaded first). For computed positions, call the ROM routine directly (see `exm_text.asm`).
- **Strings.** PRINTAT, GSTMT and EVALSTR keep their text inline and jump over it with `JR`. The text is therefore limited to 127 characters for PRINTAT, 126 for GSTMT and 117 for EVALSTR. A longer text gives the assembler error `integer range`.
- **Far-call vectors.** `V_xxx` names hold `bank × 10000h + address` (for example `V_SQR equ 13FF82h`). Only FAR, FSTUB and GSTMT accept them.
- **Local labels.** Labels inside the macros are declared `LOCAL`, so a macro can be used any number of times.
- **Size.** The larger macros (INPUTLINE, INPUTNUM, the number printers) are 30–91 bytes each; BGOSUB and RETARRAY are much larger (see their entries). If you use one in several places, put it in a subroutine once (`readnum: INPUTNUM 2` followed by `ret`) and `CALL` that.

## Far calls

### FAR v

```asm
        FAR     V_SQR           ; X = SQR X, through bank 13h
```

| | |
|---|---|
| Argument | `v` = a far-call vector (`V_xxx`, or any `bank × 10000h + address`) |
| Expands to | `CALL stub / JR skip / stub: CALL FARCALL / DEFB bank / DEFW addr / skip:` |
| Registers | AF, BC, DE, HL and the flags pass unchanged in both directions, as with a direct `CALL` (the trampoline is BB6Bh, chapter 2.4) |
| Cost | 11 bytes per use |

Use FAR for a routine called once or twice. The target must not take arguments from the stack, because the trampoline's frame is in the way.

### FSTUB v

```asm
sqr:    FSTUB   V_SQR           ; 6 bytes, once
        ...
        call    sqr             ; 3 bytes per call
```

FSTUB generates the three-line stub of chapter 2.4. Put a label in front of it and `CALL` the label. Never run into the stub by falling through: place it after a `RET`. `math.inc` builds its 51 `FN_xxx` routines this way.

**Example `exm_far.asm`** — the same call made three ways, then the error convention:

```asm
        LDX     two
        FAR     V_SQR           ; 1. inline: 11 bytes here
        STX     1F00h

        LDX     two
        call    sqr             ; 2. stub made by FSTUB: 3 bytes per call
        STX     1F08h

        LDX     two
        call    sqr2            ; 3. the same stub written by hand
        STX     1F10h

        LDX     minus2
        FAR     V_SQR           ; SQR -2: Cy = 1, ERRCODE = 22h
        ld      a, 0
        adc     a, 0            ; A = Cy
        ld      (1F18h), a
        ld      a, (ERRCODE)
        ld      (1F19h), a
        ret

sqr:    FSTUB   V_SQR
sqr2:   call    FARCALL
        defb    V_SQR >> 16     ; 13h
        defw    V_SQR & 0FFFFh  ; FF82h

two:    defb    00h, 00h, 20h, 00h, 00h, 00h, 00h, 00h      ; 2
minus2: defb    00h, 08h, 20h, 00h, 00h, 00h, 00h, 00h      ; -2 (sign nibble 8)
```

Tested results:
- 1F00h, 1F08h and 1F10h all hold `00 00 14 14 21 35 62 37` (√2 with 12 digits).
- 1F18h–1F19h hold `01 22`: Cy = 1, error 22 (illegal operation).

## Reading another ROM bank

### MAPBANK n … UNMAPBANK

```asm
        MAPBANK 04h
        ...                     ; read C000h-FFFFh of bank 04
        UNMAPBANK
```

| | |
|---|---|
| MAPBANK | `DI`, pushes the current bank (from BANKSHADOW, 7900h), writes `n` to 7900h, maps it with SETBANK (BB4Ah). Keeps BC, DE, HL; destroys AF |
| UNMAPBANK | pops the saved bank, writes it to 7900h, maps it, `EI`. Keeps BC, DE, HL |
| Stack | MAPBANK leaves one word on the stack. Every `PUSH` between the two must be matched by a `POP`, and you must not `RET` between them |
| Rules | Do not call ROM routines that live in C000h–FFFFh, or far calls, while your bank is mapped. Interrupts are off, so nothing that waits for a key or the timer will work in between |

**Example `exm_bank.asm`** — copy the font pattern of `A` from bank 04h, then draw it:

```asm
        CLRSCR
        MAPBANK 04h             ; bank 04 at C000h, interrupts off
        ld      hl, (0FFD4h)    ; font base (bank 04 pointer)
        ld      de, ('A' - 10h) * 5
        add     hl, de          ; 5 bytes per character from code 10h
        ld      de, 1F00h
        ld      bc, 5
        ldir                    ; copy while the bank is mapped
        UNMAPBANK               ; previous bank back, interrupts on
        ld      a, (BANKSHADOW)
        ld      (1F05h), a      ; 01h again

        ld      hl, 1F00h
        ld      b, 5
        ld      de, 0000h       ; row 0, column 0
        call    GPF             ; raw columns -> the letter A
        ret
```

Tested: the screen shows `A`, and 7900h is back to 01h.

## Text

### CLRSCR

Clears the 24 × 6 text screen: RPTCHR (BFEEh) with A = space, B = 144, DE = 0. Use it instead of CLS (BDABh), which is the BASIC statement handler: it needs IX on the byte before a 0Dh or `:` and otherwise returns error 10h (chapter 3). It does not reset the hardware scroll (LCDTOP) or the BASIC print position (PRTCOL/PRTROW). Out: DE = 0517h (the last cell), B = 0, C = 20h.

### PRINTAT row, col, "text"

| | |
|---|---|
| Arguments | `row` 0–5, `col` 0–23 (constants), `text` a string literal of up to 127 characters |
| Calls | PUTSTR (BFF1h) with HL = text, B = length, DE = row·256 + col |
| Behaviour | Wraps at column 24. Past row 5 the screen scrolls up (LCDTOP changes) |
| Out | DE = position of the last character |

### PUTCAT row, col, char

| | |
|---|---|
| Arguments | `row`, `col` constants; `char` a constant (`'>'`) or a register (`a`, `b`, …) |
| Calls | PUTCHR (BE62h) |
| Registers | keeps DE (PUTCHR does); AF, BC, HL destroyed |
| Notes | Codes below 20h are shown as blanks; use PUTCHRS for the symbol glyphs. No range check: column 24 writes into the status-symbol column |

**Example `exm_text.asm`** — a menu screen, plus a loop with computed positions:

```asm
        CLRSCR
        PRINTAT 0, 0, "*** MAIN MENU ***"
        PRINTAT 2, 2, "1 START"
        PRINTAT 3, 2, "2 QUIT"
        PUTCAT  2, 0, '>'

        ; row and column must be constants; for computed positions call PUTCHR
        ld      b, 10
        ld      e, 0            ; column
digit:  push    bc
        ld      a, e
        add     a, '0'
        ld      d, 5            ; row 5
        call    PUTCHR          ; keeps DE
        inc     e
        pop     bc
        djnz    digit
        ret
```

Tested screen:

```
*** MAIN MENU ***

> 1 START
  2 QUIT

0123456789
```

## Graphics

The drawing macros (GPSET, GLINE, GBOX, GBOXF, GPAINT) call the bank-0Dh primitives of chapter 3.8 through FAR; GPOINT calls POINT in bank 02h, and GSTMT the statement handlers of banks 0Dh and 0Eh. The screen is 144 × 48 dots, with (0,0) at the top left. Coordinates are signed 16-bit numbers and everything is clipped to the screen, so lines may start or end off screen.

### GINIT mode

Sets GMODE (777Fh) = `mode` and GPATTERN (777Dh) = FFFFh (solid). **Use it before the first drawing.** After a cold boot GPATTERN is 0 and the primitives draw nothing. The modes are GM_SET (1, draw), GM_RESET (0, erase) and GM_XOR (2, invert). Use GINIT again to change the mode. To draw dashed lines, write your own pattern to GPATTERN after GINIT: each point uses the next bit, from bit 15 down.

### GPSET x, y

Plots one point in the current mode. Keeps HL = x and DE = y.

### GLINE x1, y1, x2, y2 — GBOX — GBOXF

| Macro | Draws |
|---|---|
| `GLINE` | a line from (x1,y1) to (x2,y2) |
| `GBOX` | the outline of the rectangle with corners (x1,y1) and (x2,y2), in any order |
| `GBOXF` | the filled rectangle (one line per row, so large ones are slow) |

All three store the end point in GLINEX/GLINEY (7967h/7969h), which BASIC also uses as its "last point".

### GPAINT x, y, pattern

Flood-fills the area around (x,y), bounded by set dots. The pattern is 1–6: 1 horizontal lines, 2 vertical lines, 3 and 4 diagonals, 5 checkerboard, 6 solid. It is not range-checked. PAINT needs 1440 bytes of free memory after the BASIC program; if there are fewer it returns **Cy = 1** and ERRCODE = 60h without drawing. It also uses 7C00h–7C6Fh, and IX is destroyed.

### GPOINT x, y / GPOINTHL

Reads one dot, the way the BASIC function POINT does (02:FF52h; chapter 3.10).

| | |
|---|---|
| Inputs | `GPOINT x, y`: constants or expressions. `GPOINTHL`: HL = x, DE = y, for computed coordinates |
| Out | **A = 1** if the dot is set, **0** if clear, **FFh** if it is off screen (negative coordinates included; no error). Cy = 1 and ERRCODE only on an internal error |
| Destroys | all registers including IX; X and Y; the evaluator stack is reset to empty (EVALSP = 10h), so do not use it inside an EVAL; EVALARGC (79F2h) is left at 2 |
| Notes | X keeps POINT's own result (1, 0 or −1). For a faster test without BCD, read the LCD byte with LCDRDPIX (BC40h) and AND it with the mask in A (chapter 3.7) |

**Example `exm_point.asm`**:

```asm
        CLRSCR
        GINIT   GM_SET
        GPSET   100, 5
        GPOINT  100, 5          ; set
        ld      (1F00h), a
        GPOINT  101, 5          ; clear
        ld      (1F01h), a
        GPOINT  144, 0          ; x off screen
        ld      (1F02h), a
        GPOINT  -1, 0           ; negative
        ld      (1F03h), a

        ld      hl, 99          ; computed coordinates: x in HL, y in DE
        inc     hl
        ld      de, 5
        GPOINTHL                ; (100,5) -> 1
        ld      (1F04h), a
        ret
```

Tested: 1F00h–1F04h hold `01 00 FF FF 01`.

### GSTMT v, "args"

Runs a BASIC graphics statement handler on an argument text, exactly as BASIC would after the keyword. Use it for what has no primitive macro: circles, arcs and ellipses, a LINE with a pattern or with the `B`/`BF` options, GPRINT, PSET and PRESET.

| `v` | Statement | Argument text, as after the keyword in BASIC |
|---|---|---|
| `V_CIRCLE` | CIRCLE | `"(x,y),r[,start,end,ratio,mode,fill]"` |
| `V_LINEST` | LINE | `"(x1,y1)-(x2,y2)[,mode][,pattern][,B/BF]"` |
| `V_PAINTST` | PAINT | `"(x,y),pattern"` |
| `V_PSETST`, `V_PRESETST`, `V_GCURST`, `V_GPRINTST` | PSET, PRESET, GCURSOR, GPRINT | as in BASIC |

Numbers can be decimal or `&H` hex. Since the handlers evaluate expressions, BASIC variables also work (`exm_gstmtvar.asm`: `"(30,30),R*4"` with R = 3). On error, **Cy = 1** and ERRCODE holds the BASIC code (10h syntax, 33h value out of range, 60h out of memory). IX, IY and the evaluator stack are used. All seven handlers in the table are tested through GSTMT (`exm_graph.asm`, `exm_gstmtvar.asm`, `exm_gstmt.asm`).

**GPRINT changes the drawing state.** The GPRINT handler sets GMODE = 0 (it replaces whole 8-dot columns), and leaves it that way. Unless its text ends with `;`, it also sets GCURX back to 0; with a final `;`, GCURX is the next column. **Use GINIT again after GPRINT**: otherwise the next GBOX, GLINE or GPSET erases instead of drawing, and a following PAINT has no border and fills the whole screen. Both effects are tested.

**Example `exm_graph.asm`**:

```asm
        CLRSCR
        GINIT   GM_SET          ; draw, solid pattern
        GBOX    0, 0, 143, 47   ; frame round the screen
        GLINE   0, 47, 50, 0    ; diagonal
        GBOXF   60, 6, 80, 16   ; filled box
        GINIT   GM_XOR
        GBOXF   70, 11, 90, 21  ; XOR: the overlap 70-80 x 11-16 is cleared
        GINIT   GM_SET
        GBOX    100, 6, 130, 26
        GPAINT  115, 16, 5      ; checkerboard inside the box
        ret     c               ; Cy = 1: not enough free memory
        GPSET   140, 3
        GPSET   142, 3
        GSTMT   V_CIRCLE, "(30,30),12"
        ret     c
        GSTMT   V_LINEST, "(60,40)-(130,40),&HF0F0"
        ret
```

Resulting screen (144 × 48 dots, read from the emulator's LCD memory):

```
################################################################################################################################################
#................................................#.............................................................................................#
#...............................................#..............................................................................................#
#..............................................#............................................................................................#.##
#.............................................#................................................................................................#
#............................................#.................................................................................................#
#...........................................#...............#####################...................###############################............#
#..........................................#................#####################...................##.#.#.#.#.#.#.#.#.#.#.#.#.#.##............#
#........................................##.................#####################...................#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#............#
#.......................................#...................#####################...................##.#.#.#.#.#.#.#.#.#.#.#.#.#.##............#
#......................................#....................#####################...................#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#............#
#.....................................#.....................##########...........##########.........##.#.#.#.#.#.#.#.#.#.#.#.#.#.##............#
#....................................#......................##########...........##########.........#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#............#
#...................................#.......................##########...........##########.........##.#.#.#.#.#.#.#.#.#.#.#.#.#.##............#
#..................................#........................##########...........##########.........#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#............#
#.................................#.........................##########...........##########.........##.#.#.#.#.#.#.#.#.#.#.#.#.#.##............#
#................................#..........................##########...........##########.........#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#............#
#...............................#.....................................#####################.........##.#.#.#.#.#.#.#.#.#.#.#.#.#.##............#
#..........................#######....................................#####################.........#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#............#
#........................##...#...##..................................#####################.........##.#.#.#.#.#.#.#.#.#.#.#.#.#.##............#
#......................##....#......##................................#####################.........#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#............#
#.....................#.....#.........#...............................#####################.........##.#.#.#.#.#.#.#.#.#.#.#.#.#.##............#
#....................#.....#...........#............................................................#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#............#
#...................#.....#.............#...........................................................##.#.#.#.#.#.#.#.#.#.#.#.#.#.##............#
#..................#....##...............#..........................................................#.#.#.#.#.#.#.#.#.#.#.#.#.#.#.#............#
#..................#...#.................#..........................................................##.#.#.#.#.#.#.#.#.#.#.#.#.#.##............#
#.................#...#...................#.........................................................###############################............#
#.................#..#....................#....................................................................................................#
#.................#.#.....................#....................................................................................................#
#.................##......................#....................................................................................................#
#.................#.......................#....................................................................................................#
#................##.......................#....................................................................................................#
#...............#.#.......................#....................................................................................................#
#..............#..#.......................#....................................................................................................#
#.............#...#.......................#....................................................................................................#
#............#.....#.....................#.....................................................................................................#
#...........#......#.....................#.....................................................................................................#
#..........#........#...................#......................................................................................................#
#.........#..........#.................#.......................................................................................................#
#.......##............#...............#........................................................................................................#
#......#...............##...........##......................####....####....####....####....####....####....####....####....####...............#
#.....#..................##.......##...........................................................................................................#
#....#.....................#######.............................................................................................................#
#...#..........................................................................................................................................#
#..#...........................................................................................................................................#
#.#............................................................................................................................................#
##.............................................................................................................................................#
################################################################################################################################################
```

The test checks 17 pixels: the frame, the diagonal, the filled box and its XOR hole, the checkerboard, the two points, the circle's edge and centre, and the 4-on/4-off dashes.

**Example `exm_gstmt.asm`**: the other handlers (PSET, PRESET, GCURSOR, GPRINT, PAINT):

```asm
        CLRSCR
        GINIT   GM_SET
        GSTMT   V_PSETST, "(10,10)"
        ret     c
        GSTMT   V_PSETST, "(12,10)"
        ret     c
        GSTMT   V_PSETST, "(12,10),X"       ; XOR: clears it again
        ret     c
        GBOX    20, 5, 40, 20
        GSTMT   V_PRESETST, "(20,10)"       ; a gap in the box edge
        ret     c
        GSTMT   V_GCURST, "(60,20)"         ; y = lowest dot of the column
        ret     c
        GSTMT   V_GPRINTST, "16;40;18;253;18;40;16"
        ret     c
        ld      a, (GMODE)
        ld      (1F00h), a                  ; GPRINT left GMODE = 0 (reset)
        ld      hl, (GCURX)
        ld      (1F02h), hl                 ; and GCURX = 0 (no ';' at the end)
        GSTMT   V_GCURST, "(110,40)"
        GSTMT   V_GPRINTST, "255;129;255;"  ; ends with ';'
        ld      hl, (GCURX)
        ld      (1F04h), hl                 ; GCURX = 113: next column
        GINIT   GM_SET                      ; GPRINT left GMODE = 0: set it again
        GBOX    80, 5, 100, 20
        GSTMT   V_PAINTST, "(90,12),6"      ; solid fill
        ld      a, 0
        adc     a, 0
        ld      (1F01h), a                  ; Cy after PAINT
        ret
```

Tested:
- PSET sets (10,10); PSET with `X` clears (12,10) again; PRESET cuts a gap at (20,10) in the box edge.
- The GPRINT arrow is drawn at x = 60–66 with its lowest dot on y = 20.
- 1F00h–1F05h hold `00 00 00 00 71 00`:
  - GMODE = 0 after GPRINT;
  - Cy = 0 after PAINT;
  - GCURX = 0 after `GPRINT` without `;`, and 113 (= 110 + 3) after `"255;129;255;"`.
- PAINT with pattern 6 fills the inside of the second box.

## Sound

### SOUND tone, cycles, count

| | |
|---|---|
| Arguments | `tone` 0–255 (0 = highest; BASIC's default is 7), `cycles` = length of one beep in cycles of the tone (BASIC default 1400), `count` = number of beeps (0 = none) |
| Calls | BEEP core 0E:FF9A (V_BEEP), the same routine as BASIC `BEEP count, tone, cycles` |
| Out | **Cy = 0 always**, even when ON/BREAK stopped the sound early. BREAK is still down when the macro returns: read port 1Fh bit 7 to know (`exm_soundbrk.asm`). BC, DE, HL kept |
| Timing | one cycle lasts about 1017 + 136·tone T-states; there is a pause of about 0.1 s between beeps |

**Example `exm_sound.asm`**: two sounds, skipping the second if BREAK stopped the first.

```asm
        SOUND   60, 300, 1      ; tone 60, 300 cycles, once
        in      a, (1Fh)
        rlca                    ; Cy = BREAK down
        jr      c, stopped
        SOUND   5, 200, 3       ; tone 5 (high), 200 cycles, three times
        xor     a
        ld      (1F00h), a      ; 0 = played to the end
        ret
stopped:
        ld      a, 1
        ld      (1F00h), a
        ret
```

Tested: the buzzer bits of port 18h toggle, and with no key pressed both sounds play to the end (1F00h = 00).

**Example `exm_soundbrk.asm`**: detecting BREAK.

```asm
        SOUND   60, 30000, 5    ; tone 60, 30000 cycles, five times
        ld      a, 0
        adc     a, 0
        ld      (1F00h), a      ; Cy: 0 even after BREAK
        in      a, (1Fh)
        rlca                    ; bit 7 -> bit 0
        and     1
        ld      (1F01h), a      ; 1 = BREAK stopped it
        ret
```

Tested with ON/BREAK pressed while the sound plays: it stops after about 1,050,000 T-states (the full sound would take over a billion), and 1F00h–1F01h hold `00 01`.

## Numbers and expressions

### LDX addr / STX addr

They copy 8 bytes from `addr` to X (7F10h), or from X to `addr`, with LDIR. A BASIC fixed variable is a valid address: variable c is at `VAR_A - 8*(c-'A')`, so A is at `VAR_A` (78C8h) and B at `VAR_A - 8`. Storing a number there gives the variable to BASIC, and BASIC values can be read the same way. The number format is in chapter 5.

### EVALSTR "expr"

| | |
|---|---|
| Argument | a BASIC expression as text, up to 117 characters. Keywords may be typed (`SQR`, `CHR$`, `MID$`); the macro tokenises the text first |
| Calls | TOKENIZE (BEE3h) into TOKBUF (7D00h), then EVAL (BFBBh) |
| Out | X = the result, rounded to 10 digits. For a string result X is a descriptor: byte 4 = D0h, bytes 5–6 = address, byte 7 = length, and the text is in STRBUF (7E00h). On error **Cy = 1** and ERRCODE holds the BASIC code; X is undefined |
| Registers | all, including IX and IY. STRBUF is reset (STRPOS = 0), so an earlier string result is overwritten |
| Notes | BASIC variables can be used (`A*A+1`). To accept angles in degrees–minutes–seconds, set DMSFLAG (773Eh) = 1 first. Write a double quote inside the text as `\"`: `EVALSTR "LEN \"ABC\""` gives 3 (tested) |

**Example `exm_math.asm`** (BASIC variable A = 5 before the call; PRINTX and PRINTS come from `math.inc`):

```asm
        CLRSCR
        EVALSTR "A*A+1"         ; A = 5 (set by BASIC) -> X = 26
        ret     c
        STX     VAR_A - 8       ; B = 26: BASIC sees it as variable B
        ld      de, 0000h
        call    PRINTX          ; row 0 (math.inc)

        EVALSTR "CHR$ 65+STR$ 7"
        ret     c               ; X is a string descriptor now
        ld      de, 0100h
        call    PRINTS          ; row 1: "A7"

        EVALSTR "1/0"
        jr      nc, done        ; no error?
        ld      hl, err
        ld      de, 0200h
        ld      b, 6
        call    PUTSTR          ; row 2: "ERROR "
        ld      a, (ERRCODE)    ; 21h: division by zero (BCD)
        call    hex2            ; print the two BCD digits
done:   LDX     VAR_A - 8       ; reload B into X (unchanged by the error)
        ret

hex2:   push    af
        rrca
        rrca
        rrca
        rrca
        and     0Fh
        add     a, '0'
        PUTCAT  2, 6, a
        pop     af
        and     0Fh
        add     a, '0'
        PUTCAT  2, 7, a
        ret
err:    defm    "ERROR "

        include "math.inc"
```

Tested:
- The screen shows `26`, `A7` and `ERROR 21`.
- Variable B (78C0h) holds `00 10 26 00 00 00 00 00`, which is 26.

### Calling BASIC functions: FNBEGIN, FNARG, BFN, BFNN, LDXSTR

These macros call any built-in BASIC function or operator by its **token**, with arguments already in binary form. No text is built or parsed, unlike EVALSTR. The token names `TK_xxx` are in g850.inc: `TK_SQR`, `TK_LEN`, `TK_MID` (MID$), `TK_CHR` (CHR$), `TK_NCR`, `TK_MOD`… For string functions the `$` is dropped, and `TK_DMSS` is DMS$. Operators that are plain characters are given as such: `'+'`, `'-'`, `'*'`, `'/'`, `'^'`, `'<'`…

| Macro | Does |
|---|---|
| `FNBEGIN` | empties the evaluator stack (EVALSP = 10h) and the string buffer (STRPOS = 0). Use it before each call that pushes arguments, and before string functions, because the buffer holds only 256 bytes |
| `FNARG` | pushes X as an argument: every argument but the last, in order |
| `BFN token` | X = function(X) for one-argument functions, or X = (pushed left operand) op X for operators. It goes through APPLYOP (02:FF13h, chapter 10.2) |
| `BFNN token, n` | a function with n arguments: the first n − 1 pushed with FNARG, the last one in X. MID$, LEFT$, RIGHT$, NCR and NPR are called at their own addresses (see below); REC, POL and the rest go through APPLYOP. EVALARGC is set to n and back to 1 afterwards |
| `LDXSTR` | X = a string descriptor for the text at HL, length A, as input for LEN, MID$, VAL… |

| | |
|---|---|
| Results | in X. Numbers are packed BCD (STX, PRINTNUM) and are **not** rounded to 10 digits as EVAL's results are: SQR 2 gives 1.41421356237. Strings are descriptors: the text is at (REG_X + 5), its length at (REG_X + 7), in the string buffer |
| Errors | Cy = 1, A = ERRCODE: 90h wrong type (LEN of a number), 10h unknown token or missing operand, and the function's own errors |
| Not with BFN | PI, FRE, INKEY$ and INP take no argument and are not dispatched by APPLYOP (10h). Use EVALSTR: `EVALSTR "PI"` gives X = 3.141592654 (rounded to 10 digits, tested). The others were tested the same way (`exm_evalfn.asm`): `EVALSTR "FRE"` = (VARBOTTOM) − (BASEND) − 1, the free bytes between the program and the variables (22243 on the test snapshot); `EVALSTR "INP 23"` = `IN A,(17h)` (0Fh); `EVALSTR "INKEY$"` = "" with no key down and `A` while A is held (it does not wait) |
| Destroyed | all registers, Y, the evaluator stack |
| Status | tested (below) |

**Why BFNN calls five functions directly.** APPLYOP finds its target in a table at 02:E4DCh. For MID$, LEFT$, RIGHT$, NCR and NPR the entry is the marker 0200h, which makes APPLYOP return error 10h. PI and FRE have the same marker, and INKEY$ and INP have 0000h. BASIC instead dispatches the multi-argument functions when it reaches the closing `)` (02:DFB5h):

| Function | Address |
|---|---|
| LEFT$ | F53Dh |
| RIGHT$ | F5AFh |
| MID$ | F565h |
| NCR | D89Dh |
| NPR | D896h |
| REC | C17Eh |
| POL | C197h |
| POINT | F5D8h |

It then sets EVALARGC back to 1. BFNN uses `V_MID`, `V_LEFT`, `V_RIGHT`, `V_NCR` and `V_NPR` for those five; it chooses at assembly time, with `IF` inside the macro.

**Example `exm_bfn.asm`** (part):

```asm
        FNBEGIN
        LDX     two
        BFN     TK_SQR          ; X = SQR 2
        PRINTNUM 0, 0

        FNBEGIN
        ld      hl, hello       ; MID$("HELLO", 2, 3)
        ld      a, 5
        LDXSTR
        FNARG                   ; 1st argument
        LDX     two
        FNARG                   ; 2nd argument
        LDX     three           ; last argument in X
        BFNN    TK_MID, 3
        ld      hl, (REG_X + 5) ; result text
        ld      a, (REG_X + 7)  ; and length
        ld      b, a
        ld      de, 0100h       ; row 1, column 0
        call    PUTSTR

        FNBEGIN
        LDX     seven           ; 7 MOD 3: left operand pushed
        FNARG
        LDX     three
        BFN     TK_MOD          ; X = 1
```

Tested:
- SQR 2 = 1.41421356237 (the screen shows `1.414213562`), LEN "HELLO" = 5, MID$("HELLO",2,3) = `ELL`, NCR(5,2) = 10, 7 MOD 3 = 1, CHR$ 65 = `A`, POL(3,4) = 5.
- Errors: LEN of a number gives 90h, and PI through BFN gives 10h. `EVALSTR "PI"` then gives 3.141592654 (row 2 of the screen).

## Keyboard input

Key codes and character codes are listed in chapter 4.1; g850.inc names them `K_xxx` and `CH_xxx`. All these macros except WAITRELEASE (which polls) wait in `HALT`, so interrupts must be enabled (they are when a program starts).

### WAITCHAR

Waits for a key and returns its **character** in A, through GETCHR (BCC4h). CAPS, 2ndF, kana and DRG are applied: their lock flags are toggled and the macro waits again. The **mode keys** (BASIC, TEXT, C, STAT, ASMBL, BASE-N, contrast) would normally leave your program for that mode. WAITCHAR sets the mode-key lock (SYSFLAGS 7903h bit 1) for the duration of the call, so they are ignored. OFF still powers the machine off (PWROFF2); at power-on the machine restarts in BASIC, so your program does not continue (chapter 4.8).

| | |
|---|---|
| Out | A = character: letters (upper case while CAPS is on, the state after boot), digits, symbols; or control codes such as `CH_RETURN` (0Dh), `CH_BS`, `CH_LEFT`, `CH_BREAK` (05h); FEh for a keyword key (B = token) |
| Destroys | assume every register except A |

### WAITKEYCODE

Waits for a key press and returns its **key code** in A (GETKEY, BCFDh): `K_xxx`, plus 80h when SHIFT is held. There is no lock-key or mode-key handling, so every key, including BASIC and CAPS, is just a code. It returns as soon as the key goes down. Use it for games and menus that react to physical keys.

### WAITRELEASE

Polls INKEY (BE53h) until no key is down; out: A = 0, Cy = 0. Put it after WAITKEYCODE when each press should trigger exactly one action.

### INPUTLINE row

Reads one line of text with the ROM line editor, as BASIC `INPUT` does, on screen row `row` (0–5, a constant).

| | |
|---|---|
| Screen | The row starts with the `>` prompt. The typed text is shown from column 0 and replaces the prompt; long lines continue on the next rows and scroll |
| Editing | ← → move the cursor; BS and DEL delete; INS toggles insert; CAPS, 2ndF and kana work and are shown in the status line; ↑ ↓ are ignored |
| RETURN | Cy = 0; the text is in INBUF (7C00h) and ends with 0Dh; B = its length; HL points to the 0Dh |
| BREAK | Cy = 1; whatever was typed so far is in INBUF |
| Destroys | all registers; INBUF and the editor variables (7913h–7929h) |
| Notes | The `_` cursor stays on screen after RETURN. Built from INPROMPT, EDGETKEY, EDKEY and LOCKKEY (chapter 4.4) |

### INPUTNUM row

INPUTLINE, followed by TOKENIZE and EVAL of the typed text. The user can type a number or any BASIC expression. Tested: `2*3+1`. The evaluation is the same as EVALSTR, so functions and BASIC variables work there too.

| | |
|---|---|
| Out | Cy = 0: X = the value. A string expression gives a string descriptor, as with EVALSTR |
| Errors | Cy = 1 on BREAK (ERRCODE unchanged) or when the expression is wrong (ERRCODE = BASIC code, for example 10h syntax error or 21h division by zero). To tell them apart, clear ERRCODE before the call |
| Destroys | all registers, IX and IY; TOKBUF, STRBUF |

**Example `exm_keys.asm`**:

```asm
        CLRSCR
        WAITCHAR                ; BASIC is ignored, A -> 'A' (CAPS is on after boot)
        ld      (1F00h), a
        PUTCAT  0, 0, a
        WAITKEYCODE             ; S -> key code 0Ah
        ld      (1F01h), a
        PRINTHEX8 0, 2
        WAITRELEASE

        INPUTLINE 1             ; "HI" -> INBUF, B = 2
        ld      a, 0
        adc     a, 0
        ld      (1F02h), a      ; Cy = 0
        ld      a, b
        ld      (1F03h), a      ; length 2

        INPUTNUM 2              ; "2*3+1" -> X = 7
        ld      a, 0
        adc     a, 0
        ld      (1F04h), a      ; Cy = 0
        STX     1F10h           ; FTOUINT changes X: keep a copy
        call    FTOUINT
        ld      a, e
        ld      (1F05h), a      ; 7
        LDX     1F10h
        PRINTNUM 3, 0

        INPUTNUM 4              ; "2*" -> syntax error
        ld      a, 0
        adc     a, 0
        ld      (1F06h), a      ; Cy = 1
        ld      a, (ERRCODE)
        ld      (1F07h), a      ; 10h

        INPUTLINE 5             ; BREAK -> Cy = 1
        ld      a, 0
        adc     a, 0
        ld      (1F08h), a
        ret
```

Tested, with these keys queued: BASIC, A; S; `H I` RETURN; `2*3+1` RETURN; `2*` RETURN; BREAK.
- 1F00h–1F08h hold `41 0A 00 02 00 07 01 10 01`:
  - `A` (BASIC was ignored);
  - key code 0Ah for S;
  - INPUTLINE: Cy = 0, length 2;
  - INPUTNUM: Cy = 0, value 7;
  - the syntax error: Cy = 1, ERRCODE = 10h;
  - BREAK: Cy = 1.
- Screen:

```
A 0A
HI_
2*3+1_
7
2*_
>
```

## Printing numbers

All these macros print at a constant row and column, and destroy all registers.

### PRINTNUM row, col

Prints the number in X exactly as BASIC `PRINT` shows it:
- 10 significant digits;
- no trailing zeros;
- `0.5`, `-0.333333333`;
- large and small values in the machine's exponent form, such as `1.E 20`.

It rounds X to 10 digits, as BASIC does, and calls STR$ (02:F4BC). X must hold a number, and afterwards it holds the string descriptor. STRBUF is overwritten. Unlike math.inc's PRINTX, it needs no other file.

**Pitfall found while writing it.** STR$ sets bit 0 of **FMTFLAGS (79DFh)** when it chooses exponent format, and does not clear it. The ROM clears bits 0–1 only on the entry used by PRINT (02:EF25h). After one exponent result, **every following STR$ uses exponent form**: −0.5 becomes `-5.E-01`. PRINTNUM, and PRINTX in math.inc, clear the two bits first. Do the same if you call STR$ (V_STR) yourself.

### PRINTINT row, col / PRINTUINT row, col

Print HL as a decimal integer: PRINTINT as signed (−32768…32767), PRINTUINT as unsigned (0…65535). Both convert with I2F (BBB0h) and print with PRINTNUM. PRINTUINT adds 65536 (FADDP) when bit 15 is set. Both use X and Y.

### PRINTHEX8 row, col / PRINTHEX16 row, col

Print A as two, or HL as four, upper-case hex digits with plain Z80 code (no BCD routines, X untouched). Out: DE = the position after the last digit. HL is shifted out: PRINTHEX16 leaves HL = 0; PRINTHEX8 (which sets H = A first) leaves H = the old L and L = 0. Both expand the internal macro `HEXDIGITS_` (print the top B hex digits of HL at DE).

**Example `exm_numprint.asm`**:

```asm
        CLRSCR
        EVALSTR "SQR 2"
        PRINTNUM 0, 0

        ld      hl, -12345
        PRINTINT 1, 0

        ld      hl, 40000
        PRINTUINT 2, 0
        ld      hl, 40000
        PRINTINT 3, 0           ; the same bits read as signed

        ld      hl, 40000
        PRINTHEX16 4, 0         ; 9C40
        ld      a, 7Fh
        PRINTHEX8 4, 5
        xor     a
        PRINTHEX8 4, 8

        EVALSTR "10^20"         ; shown as 1.E 20, like BASIC PRINT
        PRINTNUM 5, 0
        ld      hl, 0
        PRINTUINT 5, 10
        EVALSTR "-1/2"          ; -0.5 (correct only because PRINTNUM clears FMTFLAGS)
        PRINTNUM 5, 12
        ret
```

Tested screen:

```
1.414213562
-12345
40000
-25536
9C40 7F 00
1.E 20    0 -0.5
```

The last `-0.5` appears in the right format only because PRINTNUM clears FMTFLAGS. Without that, it printed `-5.E-01`.

## Leaving the program

### TOBASIC

`JP BASMODE` (BD48h). It clears the screen, shows `RUN MODE` and the `>` prompt (it always switches to RUN mode, even from PRO mode), and never returns. It resets SP, so it is safe from any stack depth. Use it instead of `JP 0` or `JP BFF4h`: those go to the restart entry, which may ask "MEMORY CLEAR O.K.?" (chapter 2.2). To end a program normally, `RET` is enough: it goes back to BASIC after `CALL` and to the monitor after `G`.

**Example `exm_exit.asm`**:

```asm
        CLRSCR
        PRINTAT 0, 0, "PRESS A KEY"
        call    GETCHR          ; waits (needs interrupts on)
        TOBASIC                 ; never returns; SP is reset by BASMODE
```

Tested with a key press queued: the program ends at the BASIC prompt, with `RUN MODE` on row 0 and `>` on row 1. The test starts this example with a jump instead of a call (no return address), because the program never returns.

### AUTOSTART addr / AUTOSTOP

Each time BASIC shows its RUN-mode prompt, RUNLOOP calls 01:FF23h (AUTOSTART, chapter 10.1). That routine looks in RAM for the text `MACHINE LANGUAGE` at 0040h–004Fh. If it is there, it jumps to 0050h, where a `JP addr` (C3h lo hi) must follow. `AUTOSTART addr` writes these 19 bytes (constants `AUTOSIG` = 0040h and `AUTOJP` = 0050h in g850.inc). `AUTOSTOP` clears the first byte, which is enough to disable it.

| | |
|---|---|
| When it fires | whenever RUNLOOP starts the RUN-mode prompt: `TOBASIC`/BASMODE, the BASIC mode key, power on (tested with TOBASIC; the other paths are read from code) |
| Entry state | entered by a **jump**, not a call: no return address. Bank 01h is mapped, SP is near 7FFEh, interrupts are as RUNLOOP left them |
| Ending | end with `TOBASIC`, never `RET` |
| AUTOSTOP | put it first in the started code, or the code runs again at every prompt. Leave the signature in place only for a program that should take over the machine for good |
| Destroyed | AUTOSTART: BC, DE, HL and flags (A kept); AUTOSTOP: A, flags |
| Pitfalls | the signature survives in RAM after the program ends. If the code at `addr` is overwritten or the USER area is freed, the next prompt jumps into garbage; clear it with AUTOSTOP before reusing that memory. A second, ROM-cartridge form (`MACHINE LANGUAGE` at 8000h with port 19h bit 6 set, entry 8010h) is described in chapter 10.1 |

**Example `exm_autostart.asm`**:

```asm
        AUTOSTART hook
        TOBASIC                 ; BASIC prompt -> signature found -> hook

hook:   AUTOSTOP                ; else it would run again at every prompt
        CLRSCR
        PRINTAT 0, 0, "STARTED BY ITSELF"
        halt                    ; stop here for the test; a real program ends
        TOBASIC                 ; with TOBASIC (never RET: entered by a jump)
```

Tested: after TOBASIC the program restarts at `hook`, prints the text with bank 01h mapped and SP = 7FFEh, and 0040h is 00h afterwards (the rest of the signature and the C3h at 0050h are still there).

## Arguments of BASIC CALL and return values

BASIC's `CALL addr` can pass arguments after the address: `CALL 259,-5,A*2,"HI",(3,A)`. The CALL handler enters the routine with IX on the last character of the address and, after `RET`, continues the statement from the pointer stored in CALLIX (79B5h) (chapter 8.1). Each `ARGxxx` macro reads the next `,argument` at IX + 1, moves IX past it and stores IX in CALLIX, so BASIC skips everything that was read. Each argument is a full BASIC expression, so variables, functions and string operations all work.

| Macro | Argument | Result |
|---|---|---|
| `ARGINT` | number −32768…32767 | HL, two's complement, fraction truncated (FTOSINT) |
| `ARGUINT` | number 0…65535 (an address, for example) | HL (FTOUINT) |
| `ARGNUM` | any number | X, packed BCD: use STX, PRINTNUM, the `FN_xxx` math |
| `ARGSTR` | string | HL = address of the text, B = length (0–255), not 0-terminated |
| `ARGXY` | `(x,y)` | HL = x, DE = y, signed (GET2INT, as for the graphics statements) |

| | |
|---|---|
| Result flags | **Cy = 0**: argument read. **Cy = 1, Z = 1**: no more arguments ((IX + 1) is not `,`), A = 0, IX unchanged. **Cy = 1, Z = 0**: bad argument, A = ERRCODE (33h out of range, 90h wrong type `E_TYPE`, 10h syntax…) |
| After an error | CALLIX is not advanced. After `RET`, BASIC parses the argument text itself and stops with **ERROR 10**, not the code in A: the CALL handler clears Cy, so a routine cannot pass its own error code back |
| Destroyed | AF, BC, DE, HL, IY, X, Y and the evaluator stacks. IX = the new text pointer |
| ARGSTR text | the text is in the string buffer (7E00h), which the next EVAL frees. Copy it before the next `ARGxxx` |
| Optional arguments | test Cy and Z: `ARGINT` / `jr nc, given` / `jr z, absent` / otherwise an error |
| Status | tested by typing two lines at the RUN-mode prompt (below) |

**Example `exm_callargs.asm`** (the handler is at 0103h = 259; A = 7):

```asm
handler:
        ARGINT                  ; x
        jp      c, fail
        ld      (1F00h), hl
        ARGUINT                 ; unsigned
        ret     c
        ld      (1F02h), hl
        ARGNUM                  ; any number -> X
        ret     c
        STX     1F10h
        ARGSTR                  ; HL = text, B = length
        ret     c
        ...                     ; copy B bytes from HL to 1F20h
        ARGXY                   ; (x,y)
        ret     c
        ld      (1F06h), hl
        ld      (1F08h), de
        ARGINT                  ; no more arguments: Cy = 1, Z = 1
        ...
```

Tested: `CALL 259,-5,40000,A*2,"HI",(3,A)` typed at the prompt gives −5, 40000 (9C40h), 14 in X, `HI` (B = 2), (3, 7), then Cy = 1 and Z = 1 for the missing sixth argument. `CALL 259,40000` makes ARGINT fail with Cy = 1, Z = 0, A = 33h, and BASIC then shows `ERROR 10`.

### Arrays: ARGARRAY

`ARGARRAY` gives the routine a whole DIMed array. The caller writes the name with empty brackets: `CALL 259,M(),K`, also `N$()`, `AB()` or `AB$()`. The macro does not copy anything. It returns where the elements are, so the routine can read them, sort them or fill them in place, and BASIC sees the changes.

| | |
|---|---|
| Outputs | **HL** = address of element (0) or (0,0); **B** = first dimension (n of `DIM X(n)` or `DIM X(n,m)`); **C** = second dimension m (0 for 1-D); **A** = element size (8 for numbers, 16 for strings, or the `*len` of `DIM X$(n)*len`); **DE** = number of elements, (B+1)·(C+1) |
| Element address | X(i) at HL + i·A; X(i,j) at HL + (i·(C+1) + j)·A. Rows follow each other: the **last** index varies fastest |
| Element format | numbers are packed BCD (LDX/STX, the math stubs); strings are the text padded with 00h to the element size, with no marker byte. Writing an element in place is seen by BASIC |
| Result flags | as the `ARGxxx` macros. Errors (Cy = 1, Z = 0): A = 10h if the argument is not `name()`; A = 31h (`E_NODIM`) if the array was never DIMed |
| Destroyed | AF, BC, DE, HL, IY |
| Notes | the name is parsed with VARNAME (BF19h) and found with VARFIND (BF13h), chapter 5.13. `DIM X(0,n)` has the same layout as `DIM X(n)` and is reported as 1-D (B = n, C = 0) |
| Status | tested by typing at the RUN-mode prompt (below) |

**Example `exm_callarr.asm`** (CALL 259 = `handler`):

```asm
handler:                        ; CALL 259,array(),var
        ARGARRAY                ; HL = first element, DE = count
        jp      c, fail
        ...                     ; (store B, C, A, DE; copy the elements)
        pop     hl              ; HL = count
        dec     hl
        add     hl, hl
        add     hl, hl
        add     hl, hl          ; (count - 1) * 8
        pop     de
        add     hl, de          ; address of the last element
        ld      de, REG_X
        ld      bc, 8
        ldir                    ; X = last element
        RETNUM                  ; -> var
        ret
```

Tested: after `DIM M(1,2)`, `M(1,0)=5`, `M(0,1)=6` and `M(1,2)=9` (one per line: a `:` after DIM on a direct line gives ERROR 10), `CALL 259,M(),K` returns B = 1, C = 2, A = 8, DE = 6. The elements in memory are 0, 6, 0, 5, 0, 9, which puts M(0,1) second and M(1,0) fourth. `PRINT K` then shows 9. After `DIM C(3)`, `CALL 262,C()` returns B = 3, C = 0, DE = 4. `CALL 259,Q()` (no DIM) fails with A = 31h, and BASIC shows `ERROR 10`.

String arrays (`exm_callarrs.asm`): after `DIM N$(2)` and `N$(1)="AB"`, `CALL 259,N$()` returns B = 2, C = 0, A = 16, DE = 3. Element 1 holds `41 42` followed by 14 zero bytes. The routine writes `QQ` into element 2 in place, and `PRINT N$(2)` then shows `QQ`. After `DIM P$(1)*5` and `P$(1)="XYZ"`, `CALL 262,P$()` returns A = 5 (the `*len`) and DE = 2, and the two elements are `00 00 00 00 00` and `58 59 5A 00 00`.

### Returning an array: RETARRAY

`RETARRAY` lets a routine hand a whole array back to BASIC. The caller names the array, `CALL 259,R()`. If it does not exist yet, the macro creates it with the dimensions the routine asks for. It then returns the same registers as ARGARRAY, and the routine fills the elements.

| | |
|---|---|
| Inputs | **B** = first dimension, **C** = second dimension (0 for 1-D), **A** = string length for a string array (0 = the default 16; must be 0 for a numeric array). Example: B = 1, C = 2 creates `M(1,2)`; B = 1, A = 3 creates `Q$(1)*3` |
| How it creates | it builds the DIM text (`M(1,2)`, `Q$(1)*3`) at `TMPTEXT` (7EE0h, the end of the string buffer) and runs BASIC's own DIM handler (01:FFC4h, chapter 10.1). The new array is zero-filled, exactly as after DIM |
| Existing array | returned unchanged, with **its own** dimensions, so check B, C or DE if the size matters. To get a new size, the BASIC program can run `ERASE R` first: it deletes that array alone (tested by typing: after `DIM R(4)` and `ERASE R`, VARBOTTOM is back to 7700h and `PRINT R(1)` gives ERROR 31) |
| Outputs, flags | as ARGARRAY: Cy = 1, Z = 1, A = 0 when there is no argument. DIM's errors come back as Cy = 1, Z = 0, A = code: **60h** when the array does not fit in memory, also when its size overflows 64 KB (Y(255,255)). Nothing is created on failure. After an error, BASIC stops on the unread argument with its own error message |
| Destroyed | AF, BC, DE, HL, IY; the end of the string buffer |
| Size | 313 bytes, because it contains ARGARRAY and a decimal converter. Put it in a subroutine once (`getarr: RETARRAY` / `ret`) and CALL that |
| Status | tested by typing at the RUN-mode prompt (below) |

**Example `exm_retarr.asm`** (shortened):

```asm
handler:                        ; CALL 259,R(),M(),Q$()
        ld      b, 4            ; R(4), numeric
        ld      c, 0
        xor     a
        call    getarr
        ret     c
        ...                     ; copy 5 packed numbers to HL: 0, 1, 4, 9, 16
        ld      ix, (CALLIX)    ; continue after R()
        ld      b, 1            ; M(1,2)
        ld      c, 2
        xor     a
        call    getarr
        ...                     ; element (1,2) = HL + 5*8: store 7
        ld      ix, (CALLIX)
        ld      b, 1            ; Q$(1)*3
        ld      c, 0
        ld      a, 3
        call    getarr
        ...                     ; "AB",0 and "CDE"
        ret

getarr: RETARRAY
        ret
```

Between two calls to `getarr` the routine reloads IX from CALLIX. The macros advance IX as they parse, but the routine's own code may use IX for other things in between.

Tested: none of the three arrays exists before `CALL 259,R(),M(),Q$()`. Afterwards `PRINT M(1,2)` shows 7 and `PRINT Q$(1)` shows `CDE`. For M the macro returned B = 1, C = 2, A = 8, DE = 6; for Q$, B = 1, C = 0, A = 3, DE = 2. A second identical CALL finds the arrays: there is no DIM error, R is returned as B = 4, DE = 5, and `PRINT R(3)` still shows 9.

Error paths (`exm_retarrerr.asm`): `CALL 259` with no argument returns Cy = 1, Z = 1, A = 0. Asking for X(255,15) (32 KB) or Y(255,255) (512 KB) returns Cy = 1, Z = 0, A = 60h. The start of the variable table (79FCh) stays at 7700h, so nothing is half-created, and BASIC works normally afterwards.

### Returning values: RETNUM, RETSTR, STXVAR

BASIC `CALL` has no return value, so a routine returns its results in BASIC variables. The caller names the variable as an argument, for example `CALL 259,A*3,R,S$` or `CALL 259,X,AB$`.

| Macro | Stores | Into |
|---|---|---|
| `RETNUM` | X (a number) | the numeric variable named by the next `,name` argument |
| `RETSTR` | the text at HL, length B | the string variable named by the next `,name` argument |
| `STXVAR c` | X | the fixed variable c, `'A'`…`'Z'`, at 78C8h − 8·(c − 'A'); no argument is parsed |

| | |
|---|---|
| Variables | simple variables: fixed `A`–`Z`, `A$`–`Z$`, or two-letter dynamic ones (`XY`, `AB$`), **created if they do not exist** (VARADDRP, chapter 5.13). For array elements, use ARGARRAY and write the element directly |
| Strings | `A$`–`Z$` hold F5h + 7 characters, `AB$` holds 16. A longer text is cut, a shorter one is padded with 00h |
| Result flags | as the `ARGxxx` macros: Cy = 0 stored; Cy = 1, Z = 1 no more arguments; Cy = 1, Z = 0 error with A = 90h (`E_TYPE`, a string variable for RETNUM or the reverse), 10h (bad name) or 60h (no memory to create it) |
| Destroyed | AF, BC, DE, HL, IY. RETNUM keeps X, so the same value can also go to `STXVAR` or a second RETNUM |
| Fixed variables share memory | `R` and `R$` are the same 8 bytes: whichever is written last wins |
| Pitfall found on the way | VARADDRP reads the flag bits that the last evaluation left in 7F33h (VFLAGS), such as "read the value" and "fixed variable". With stale bits, it loaded R's old value into X, and it took `AB$` for `S$`. The macros set 7F33h = 02h (create if missing) just before the call; do the same when you call VARADDRP yourself |
| Status | tested by typing at the RUN-mode prompt (below) |

**Example `exm_callret.asm`**:

```asm
handler:                        ; CALL 259,x,numvar,strvar,strvar
        ARGNUM                  ; X = x
        ret     c
        RETNUM                  ; X -> numeric variable
        jp      c, fail
        STXVAR  'Z'             ; and into Z, no argument needed
        ld      hl, text
        ld      b, textlen
        RETSTR                  ; text -> string variable
        jp      c, fail
        ld      hl, text
        ld      b, textlen
        RETSTR
        jp      c, fail
        ret
        ...
text:   defm    "HELLO WORLD"
textlen equ     $ - text
```

Tested with A = 7: after `CALL 259,A*3,R,S$,AB$`, `PRINT Z` shows 21, `PRINT S$` shows `HELLO W`, `PRINT R+1` shows 22 and `PRINT AB$` shows `HELLO WORLD` (AB$ did not exist before). `CALL 259,1,S$` makes RETNUM fail with Cy = 1, Z = 0, A = 90h, and BASIC then shows `ERROR 10`.

### Running a BASIC subroutine: BGOSUB

`BGOSUB "ref"` runs a subroutine of the BASIC program, as `GOSUB ref` would, and continues after the macro when the subroutine RETURNs. `ref` is written as in BASIC: `BGOSUB "100"`, `BGOSUB "*DRAW"`. Values go both ways through variables (RETNUM, STXVAR, or reading 78C8h − 8·(c − 'A') for A–Z).

No ROM routine runs BASIC code for machine code, so the macro borrows the interpreter itself. It holds a small tokenised text, `:GOSUB ref:CALL nnnnn`, where nnnnn is the address of its own resume code. It saves the stack pointer and the interpreter's pointers, then jumps into the statement loop (00:A3FEh, the point where the loop continues after a jump) with IX on that text. The interpreter runs the GOSUB and the subroutine. Its RETURN comes back into the text, and the `CALL` there enters the resume code. That code restores the stack pointer, the line pointers (7F3Ah, 7F3Ch, 7F38h), CALLIX, 7AA0h/7AA2h and the mapped bank, and goes on.

| | |
|---|---|
| Where | only in a routine started by `CALL` from a **running program**. In direct mode it returns at once with Cy = 1, A = 12h, the error GOSUB itself gives there |
| Result | Cy = 0: the subroutine has returned. Cy = 1, A = 40h: the line or label does not exist, and nothing was run. The macro checks this first, with PARSELREF and LINEFIND/FINDLINE (chapter 8.3) |
| Errors, END, STOP | inside the subroutine they end the program as they would in BASIC: `ERROR 21 IN 100` or `BREAK IN 400` is shown, or END stops quietly, and **the code after the macro is not reached**. To get there, the statement loop returns to the macro's `ended` code. That code finds the CALL statement's return address (A35Ah) on the stack, drops the machine code's frames above it, and leaves the way the statement loop does after an error. BASIC works normally afterwards, and RUN starts again |
| CONT after STOP | the rest of the subroutine runs, and its RETURN comes back into the macro's text. The machine code's stack frame is gone by then, so the macro does not resume: a flag, cleared when the program ended, makes it restore BASIC's pointers and return to BASIC, which goes on **after the original CALL statement**. The code after the macro still does not run |
| Nesting | the subroutine may use GOSUB, FOR and so on, and the routine may use BGOSUB several times. It is **not re-entrant**: the subroutine must not CALL the same routine again, because the saved state is stored inside the macro |
| Memory | the machine code must be below the BASIC program (the USER area from 0100h, as usual) |
| Destroyed | AF, BC, DE, HL, X, Y; IX and IY are kept |
| Size | 269 bytes + the length of `ref` per use (272 for `"100"`). For several calls, put it in subroutines |
| Status | tested by typing programs in PRO mode and running them (below) |

**Example `exm_bgosub.asm`**, called from line 10 of:

```
10 A=5:CALL 259:PRINT A;B:END
100 A=A*2:RETURN
200 *DBL:B=B+1:GOSUB 100:RETURN
```

```asm
handler:
        ld      (1F11h), sp
        BGOSUB  "100"           ; A = A * 2
        ...                     ; copy A (78C8h) to 1F00h
        BGOSUB  "100"           ; again
        ...
        BGOSUB  "*DBL"          ; by label; it does GOSUB 100 itself
        ...
        ld      (1F13h), sp
        ret
```

Tested:
- A is 10 and 20 after the first two calls. After `*DBL`, which runs its own GOSUB, A is 40 and B is 1.
- SP is the same (7FF8h) before and after, and BASIC goes on with `PRINT A;B` (shows `40.1.`) and END.

`exm_bgosubfor.asm` uses FOR loops on both sides:

```
10 S=0:FOR J=1 TO 3:CALL 259:NEXT J:PRINT S;I;J:END
100 FOR I=1 TO 4
110 S=S+I:NEXT I:RETURN
```

Tested:
- The routine at 259 runs `BGOSUB "100"`. The subroutine's FOR loop spans two lines, and the CALL itself is inside the J loop.
- S is 10, 20 and 30 after the three calls. SP is the same before and after each call, and the GOSUB index (79F4h) is back to 50h at the end.
- BASIC prints `30.5.4.`, so both loops finished normally: I = 5, J = 4.

`exm_bgosubforret.asm` has the subroutine RETURN from inside its unfinished FOR loop, 30 times:

```
10 S=0:FOR J=1 TO 30:CALL 259:NEXT J:PRINT S;I;J:END
100 FOR I=1 TO 4
110 S=S+I:IF I=2 THEN RETURN
120 NEXT I:RETURN
```

Tested:
- All 30 calls came back, and S = 90. SP is unchanged, and the GOSUB index is back to 50h.
- BASIC prints `90.2.31.`, the same as with a plain `GOSUB 100` in line 10 (also run). The unfinished I loops do not pile up, and the J loop goes on normally.

`exm_bgosuberr.asm` covers the failure cases:
- `BGOSUB "300"` (no line 300) returns Cy = 1, A = 40h, and the program goes on.
- A direct-mode `CALL 259` gets Cy = 1, A = 12h.
- `BGOSUB "200"` with `200 END`: the program ends quietly, with no message, and the code after the macro does not run.
- `BGOSUB "100"` with `100 A=1/0:RETURN`: BASIC shows `ERROR 21 IN 100` and the code after the macro does not run. This RUN comes after the END case, so a new RUN works after a subroutine has ended the program.
- `BGOSUB "400"` with `400 STOP:RETURN`: BASIC shows `BREAK IN 400` and the code after the macro does not run. CONT then finishes the program: line 10 (`CALL 259:C=C+1:END`) goes on after its CALL, as `PRINT C` shows. The code after the macro still does not run, and the GOSUB index (79F4h) is back to 50h.

## Writing your own macros

z88dk-z80asm syntax, as used in g850mac.inc:

```asm
MACRO ASK row, col, prompt            ; name, then comma-separated parameters
        LOCAL   txt, end               ; labels unique to each expansion
        ...
ENDM
```

- **Parameters** are replaced as text, so put parentheses around them in expressions: `(row) * 256 + (col)`.
- **Macros can call macros.** GLINE uses FAR, for example. A macro must be defined before the line that expands it; inside another macro's body the order does not matter (PRINTHEX8 uses HEXDIGITS_, which is defined after it).
- **Labels.** Declare every label inside a macro `LOCAL`. Otherwise the second use of the macro fails with a duplicate label.
- **Inline data.** Keep it short when it is jumped over with `JR` (127 bytes at most), or use `JP`.
- **Names.** Macro names share the namespace of labels and constants. Avoid names from g850.inc (CLS, EVAL and GETKEY, for example, are taken), and avoid assembler keywords.
- **Listings.** z80asm's `.lis` listing shows addresses before linking, so the CALL targets in it may look wrong. Disassemble the `.bin` (`z80dasm -g 0x100`) to see the real code.

## The math.inc routines

`inc/math.inc` is code, not macros. It is 385 bytes: 51 far-call stubs of 6 bytes each (made with FSTUB) and five helper subroutines. Include it **at the end** of the program, after the final `RET`, because it would otherwise be run as code. It needs `g850.inc` and `g850mac.inc` at the top:

```asm
        include "g850.inc"
        include "g850mac.inc"
        org     0100h
        ...
        ret
        include "math.inc"
```

Chapter 5 describes the functions themselves (sections 5.5, 5.6, 5.10 and 5.11) and the number format.

### The helpers

| Routine | Does | Inputs → outputs | Destroys |
|---|---|---|---|
| `LOADX` | copy a number into X | HL = address of 8 bytes → X | BC, DE, HL (A kept) |
| `PUSHX` | push X onto the evaluator stack, as BASIC does with a left operand | X → slot 7A00h + (EVALSP); EVALSP + 8 | AF, BC, DE, HL |
| `STRX` | make X a string descriptor | HL = text, A = length → X (byte 4 = D0h) | A; HL kept |
| `PRINTS` | print the string whose descriptor is in X | D = row, E = column | as PUTSTR; nothing printed for an empty string |
| `PRINTX` | print the number in X as BASIC PRINT does: rounded to 10 digits, through STR$, with the sticky exponent flag cleared ([Printing numbers](#printing-numbers)) | D = row, E = column | all registers, IX too, and X; uses STRBUF from offset 0 |

Before the first PUSHX, empty the evaluator stack: `ld a, 10h` / `ld (EV_SP), a` (or the FNBEGIN macro).

### The stubs

Each stub is `CALL FARCALL / DEFB bank / DEFW address`. AF, BC, DE and HL pass through FARCALL in both directions, and the caller's bank is restored; treat them as destroyed by the function. Errors come back as Cy = 1 with the code in ERRCODE (7F34h). Numbers are packed BCD, and the results are **not** rounded to 10 digits (12 digits are kept).

| Stubs | Operation | Tested in |
|---|---|---|
| `FN_SQR`, `FN_SQU`, `FN_RCP` | √x, x², 1/x | `exn_sqrtpi.asm`, `exn_error.asm` |
| `FN_CUR`, `FN_CUB`, `FN_TEN` | ∛x, x³, 10^x | `exn_funcs.asm`, `exm_mathinc.asm` |
| `FN_LOG`, `FN_LN`, `FN_EXP` | log₁₀, ln, eˣ | `exn_funcs.asm`, `exm_mathinc.asm` |
| `FN_SIN`, `FN_COS`, `FN_TAN`, `FN_ASN`, `FN_ACS`, `FN_ATN` | trigonometry in the unit of SYSFLAGS bits 4–6 (60h DEG) | `exn_trig.asm`, `exm_mathinc.asm` |
| `FN_HYP` | HSN…AHT, chosen by the token in 7F0Ah | `exn_funcs.asm` |
| `FN_FACT` | x! | `exn_funcs.asm` |
| `FN_MDF` | round to the active USING format | `exn_using.asm` |
| `FN_POWSTK`, `FN_DIVSTK`, `FN_MULSTK` | X = (stack top) ^, /, × X; pops | `exn_stack.asm`, `exm_mathinc.asm` |
| `FN_SUBP` | X = Y − X (Y at 7F18h, no stack) | `exm_mathinc.asm` |
| `FN_CALCOP` | X = Y op X, op character in 796Dh | `exn_sqrtpi.asm` |
| `FN_ABS`, `FN_INT`, `FN_SGN`, `FN_NOT` | \|x\|, INT, sign, NOT | `exn_funcs.asm`, `exm_mathinc.asm` |
| `FN_RND` | random number; the seed advances on each call | `exm_mathinc.asm` |
| `FN_DEG` | dd.mmss → degrees | `ex5_dmschk.asm` |
| `FN_AND`, `FN_OR`, `FN_XOR`, `FN_MOD`, `FN_IDIV` | X = (stack top) op X; pops | `exn_stack.asm`, `exm_mathinc.asm` |
| `FN_REC`, `FN_POL` | EV_ARGC = 2; first argument on the stack; results also in variables Y and Z | `exn_stack.asm`, `exm_mathinc.asm` |
| `FN_LEN`, `FN_ASC`, `FN_VAL` | string X → number | `exn_strfn.asm`, `exm_mathinc.asm` |
| `FN_CHR`, `FN_STR`, `FN_HEX` | number X → string in STRBUF | `exn_strfn.asm`, `exn_int2txt.asm` |
| `FN_LEFT`, `FN_RIGHT`, `FN_MID` | substrings; EV_ARGC = 2 or 3 | `exn_strfn.asm` |
| `FN_CONCAT` | (stack top) + X for strings that follow each other in memory | `exn_strcmp.asm` |
| `FN_LT`, `FN_GT`, `FN_GE`, `FN_LE`, `FN_NE` | (stack top) compared with X → X = −1 (true) or 0 | `exn_strcmp.asm`, `exm_mathinc.asm` |

There is no stub for `=`: call OPEQ (BB4Dh) directly.

**Example `exm_mathinc.asm`** (part): every stub that the chapter-5 examples do not call, plus the helpers. Each result is copied to 1F00h + 8·i.

```asm
        ld      hl, n2
        ld      ix, FN_TEN      ; 10^2
        call    un
        ...
        ld      hl, n7
        ld      de, n2
        ld      ix, FN_DIVSTK   ; 7 / 2
        call    bin
        ...
        ld      hl, n10         ; X = Y - X: the left operand in Y, no stack
        ld      de, FP_Y
        ld      bc, 8
        ldir
        ld      hl, n3
        ld      ix, FN_SUBP     ; 10 - 3
        call    un

        ld      a, 2            ; REC(2, 60): argument count 2
        ld      (EV_ARGC), a
        ld      hl, n2
        ld      de, n60
        ld      ix, FN_REC
        call    bin
        ld      a, 1
        ld      (EV_ARGC), a

        ld      hl, txt         ; VAL "12.5": a descriptor made with STRX
        ld      a, 4
        call    STRX
        ld      ix, FN_VAL
        call    callix
        call    store
        ...

; un: X = (HL), then call the stub at IX and store X
un:     call    LOADX
        call    callix
        jr      store
; bin: push (HL), X = (DE), call the stub at IX and store X
bin:    push    de
        call    LOADX
        call    PUSHX
        pop     hl
        call    LOADX
        call    callix
store:  ld      de, (dest)
        ld      hl, FP_X
        ld      bc, 8
        ldir
        ld      (dest), de
        ret
callix: jp      (ix)
```

Tested results (angle unit DEG):

| Call | Result | Call | Result |
|---|---|---|---|
| TEN 2 | 100 | 7 / 2 (DIVSTK) | 3.5 |
| CUB 3 | 27 | 6 × 7 (MULSTK) | 42 |
| ACS 0.5 | 59.9999999996 | 12 AND 10 | 8 |
| ASN 0.5 | 30.0000000004 | 12 OR 10 | 14 |
| TAN 45 | 1 | 17 \ 5 (IDIV) | 3 |
| COS 60 | 0.500000000001 | 5 >= 5 | −1 |
| EXP 0 | 1 | 3 <= 2 | 0 |
| LN 1 | 0 | 3 <> 2 | −1 |
| ABS −3 | 3 | 10 − 3 (SUBP) | 7 |
| INT 2.7 | 2 | REC(2,60) | 1; variable Y = 1, Z = 1.732050808 |
| RND 6 | 2 (on the test snapshot) | VAL "12.5" | 12.5 |
| NOT 5 | −6 | | |

- The evaluator stack is empty again at the end (EVALSP = 10h): every two-operand stub popped its left operand.
- PRINTX shows variable Z as `1.732050808`, and PRINTS shows `12.5`.
- **RND:** in a separate run, `RND 2` and `RND 6` gave integers (1 and 2), while `RND 1` and `RND 1.5` gave fractions between 0 and 1 (0.178…, 0.0823…). So `RND 1` is not "an integer from 1 to 1".
