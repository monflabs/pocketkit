; g850mac.inc -- helper macros for PC-G850VS machine code (z88dk-z80asm syntax).
; Include it after g850.inc:      include "g850.inc"
;                                 include "g850mac.inc"
; Macro definitions produce no code until they are used. Every macro is
; exercised by examples/asm/exm_*.asm or examples/asm/ex_macros.asm
; (python3 tools/runex.py exm ex_macros).
; Unless stated otherwise a macro destroys AF BC DE HL, like the ROM routine
; it wraps. Coordinates and other arguments may be constants or expressions.

; ---------------------------------------------------------------- far calls
; FAR v -- call a routine in another bank, inline. v = bank*10000h + address,
; e.g. FAR V_SQR. Registers and flags pass through both ways, as with a
; direct CALL. 11 bytes per use (it jumps over its own stub).
MACRO FAR v
        LOCAL stub, skip
        call    stub
        jr      skip
stub:   call    FARCALL
        defb    (v) >> 16
        defw    (v) & 0FFFFh
skip:
ENDM

; FSTUB v -- the body of a far-call stub, for routines called often:
;     sqr:  FSTUB V_SQR          then      call sqr      (3 bytes per call)
MACRO FSTUB v
        call    FARCALL
        defb    (v) >> 16
        defw    (v) & 0FFFFh
ENDM

; MAPBANK n / UNMAPBANK -- map ROM bank n at C000h to read its data, then
; put the previous bank back. Interrupts are off in between, and 7900h is kept
; in sync. MAPBANK pushes one word: pop nothing between the two. Keeps BC DE HL.
MACRO MAPBANK n
        di
        ld      a, (BANKSHADOW)
        push    af
        ld      a, n
        ld      (BANKSHADOW), a
        call    SETBANK
ENDM

MACRO UNMAPBANK
        pop     af
        ld      (BANKSHADOW), a
        call    SETBANK
        ei
ENDM

; ---------------------------------------------------------------- text screen
; CLRSCR -- clear the 24x6 text screen (RPTCHR with spaces). Does not scroll
; back: if the screen was scrolled, LCDTOP stays as it is.
MACRO CLRSCR
        ld      a, ' '
        ld      b, SCRCELLS
        ld      de, 0
        call    RPTCHR
ENDM

; PRINTAT row, col, "text" -- print a string literal (kept inline, jumped
; over) at row 0-5, column 0-23. Wraps and scrolls like PUTSTR. Text up to
; 127 characters. Out: DE = last position.
MACRO PRINTAT row, col, text
        LOCAL str, end
        ld      hl, str
        ld      b, end - str
        ld      de, (row) * 256 + (col)
        call    PUTSTR
        jr      end
str:    defm    text
end:
ENDM

; PUTCAT row, col, char -- print one character. Keeps DE.
MACRO PUTCAT row, col, char
        ld      a, char
        ld      de, (row) * 256 + (col)
        call    PUTCHR
ENDM

; ---------------------------------------------------------------- graphics (bank 0Dh)
; GINIT mode -- set the drawing mode (GM_SET, GM_RESET, GM_XOR) and a solid
; line pattern. Call it once before the first GPSET/GLINE/GBOX: after a cold
; boot the pattern is 0 and nothing would be drawn.
MACRO GINIT mode
        ld      a, mode
        ld      (GMODE), a
        ld      hl, 0FFFFh
        ld      (GPATTERN), hl
ENDM

; GPSET x, y -- plot one point. Keeps DE HL (= y, x).
MACRO GPSET x, y
        ld      hl, x
        ld      de, y
        FAR     V_PSET
ENDM

; GLINE x1, y1, x2, y2 -- line from (x1,y1) to (x2,y2). Clipped to the screen.
MACRO GLINE x1, y1, x2, y2
        ld      hl, x2
        ld      (GLINEX), hl
        ld      hl, y2
        ld      (GLINEY), hl
        ld      hl, x1
        ld      de, y1
        FAR     V_LINE
ENDM

; GBOX x1, y1, x2, y2 -- rectangle outline with these corners.
MACRO GBOX x1, y1, x2, y2
        ld      hl, x2
        ld      (GLINEX), hl
        ld      hl, y2
        ld      (GLINEY), hl
        ld      hl, x1
        ld      de, y1
        FAR     V_BOX
ENDM

; GBOXF x1, y1, x2, y2 -- filled rectangle (slow: one line per row).
MACRO GBOXF x1, y1, x2, y2
        ld      hl, x2
        ld      (GLINEX), hl
        ld      hl, y2
        ld      (GLINEY), hl
        ld      hl, x1
        ld      de, y1
        FAR     V_BOXF
ENDM

; GPAINT x, y, pattern -- flood fill from (x,y), pattern 1-6 (6 = solid).
; Needs 1440 free bytes after the BASIC program: Cy = 1, ERRCODE = 60h if not.
; Destroys IX too.
MACRO GPAINT x, y, pattern
        ld      hl, x
        ld      de, y
        ld      a, pattern
        FAR     V_PAINT
ENDM

; GPOINT x, y -- read a dot as BASIC POINT does: A = 1 (set), 0 (clear),
; FFh (off screen, negative coordinates included). Cy = 1 and ERRCODE on error.
; Uses X, Y and the evaluator stack (reset to empty); leaves EVALARGC (79F2h) = 2.
; Destroys all registers, IX too.
; GPOINTHL is the same with x in HL and y in DE (for computed coordinates).
MACRO GPOINT x, y
        ld      hl, x
        ld      de, y
        GPOINTHL
ENDM

MACRO GPOINTHL
        LOCAL   done
        push    de
        ld      a, 10h
        ld      (EVALSP), a     ; empty evaluator stack
        ld      (REG_Y), hl
        call    I2F             ; X = x
        ld      hl, REG_X
        ld      de, EVALSTK + 10h
        ld      bc, 8
        ldir                    ; push x (first argument)
        ld      a, 18h
        ld      (EVALSP), a
        pop     hl
        ld      (REG_Y), hl
        call    I2F             ; X = y
        ld      a, 2
        ld      (EVALARGC), a
        FAR     V_POINT         ; X = 1, 0 or -1
        jr      c, done
        ld      a, (REG_X + 2)  ; mantissa: 10h or 00h
        or      a
        jr      z, done         ; 0 (Cy = 0)
        ld      a, (REG_X + 1)
        and     08h             ; sign nibble 8 = negative
        ld      a, 1
        jr      z, done
        ld      a, 0FFh
done:
ENDM

; GSTMT v, "args" -- run a BASIC graphics statement handler on an argument
; text, e.g.  GSTMT V_CIRCLE, "(72,24),20"   or   GSTMT V_LINEST, "(0,0)-(9,9),X,B"
; Cy = 1 and ERRCODE on error. Uses IX, IY and the evaluator.
; The GPRINT handler (V_GPRINTST) leaves GMODE = 0: use GINIT again afterwards.
MACRO GSTMT v, args
        LOCAL txt, end
        ld      ix, txt - 1
        FAR     v
        jr      end
txt:    defm    args
        defb    0Dh
end:
ENDM

; ---------------------------------------------------------------- sound, numbers, exit
; SOUND tone, cycles, count -- beep (as BASIC BEEP count, tone, cycles).
; tone 0-255 (0 = highest), cycles per beep, count beeps. BREAK stops it,
; but Cy is always 0 on return: read port 1Fh bit 7 to see BREAK.
MACRO SOUND tone, cycles, count
        ld      a, tone
        ld      bc, cycles
        ld      de, count
        FAR     V_BEEP
ENDM

; LDX addr / STX addr -- copy an 8-byte BCD number into / out of register X.
MACRO LDX addr
        ld      hl, addr
        ld      de, REG_X
        ld      bc, 8
        ldir
ENDM

MACRO STX addr
        ld      hl, REG_X
        ld      de, addr
        ld      bc, 8
        ldir
ENDM

; EVALSTR "expr" -- evaluate a BASIC expression given as text, e.g.
; EVALSTR "SQR 2*3+A". Result in X (number, or string descriptor), Cy = 1 and
; ERRCODE on error. Tokenises into TOKBUF; uses IX, IY and STRBUF.
MACRO EVALSTR text
        LOCAL txt, end
        ld      ix, txt - 1
        ld      iy, TOKBUF - 1
        call    TOKENIZE
        jr      c, end
        ld      ix, TOKBUF - 1
        call    EVAL
        jr      end
txt:    defm    text
        defb    0Dh
end:
ENDM

; ---- calling BASIC functions (by token, through APPLYOP 02:FF13)
; FNBEGIN               empty evaluator stack and string buffer; use it before
;                       a call that pushes arguments, and now and then between
;                       string calls (the buffer is 256 bytes)
; FNARG                 push X as the next argument (all but the last one)
; BFN token             X = function(X), or X = (pushed left operand) op X.
;                       Not for PI, FRE, INKEY$, INP (no argument: use
;                       EVALSTR "PI" instead) -> 10h
; BFNN token, n         X = function(args), n arguments: the first n-1 pushed
;                       with FNARG, the last one in X (MID$, LEFT$, RIGHT$,
;                       REC, POL, NCR, NPR...)
; LDXSTR                X = the string at HL, length A (for LEN, MID$...)
; token = TK_xxx (g850.inc) or an operator character ('+', '-', '*', ...).
; Results in X: numbers packed BCD (STX, PRINTNUM); strings are descriptors,
; text at (REG_X+5), length (REG_X+7), in the string buffer.
; Errors: Cy = 1, A = (ERRCODE): 90h wrong type, 10h unknown token or missing
; operand, the function's own errors (33h range...). Destroy all registers.
MACRO FNBEGIN
        ld      a, 10h
        ld      (EVALSP), a
        xor     a
        ld      (STRPOS), a
ENDM

MACRO FNARG
        ld      a, (EVALSP)
        ld      e, a
        add     a, 8
        ld      (EVALSP), a
        ld      d, EVALSTK / 256
        ld      hl, REG_X
        ld      bc, 8
        ldir
ENDM

MACRO BFN token
        BFNN    token, 1
ENDM

MACRO BFNN token, n
        LOCAL   done
        ld      a, n
        ld      (EVALARGC), a
        ld      a, token
        ld      (7F0Ah), a      ; the token, as APPLYOP leaves it
 IF token = TK_MID
        FAR     V_MID           ; APPLYOP refuses these five (10h): BASIC
 ELSE                           ; dispatches them at the closing ")"
  IF token = TK_LEFT            ; (02:DFB5h)
        FAR     V_LEFT
  ELSE
   IF token = TK_RIGHT
        FAR     V_RIGHT
   ELSE
    IF token = TK_NCR
        FAR     V_NCR
    ELSE
     IF token = TK_NPR
        FAR     V_NPR
     ELSE
        FAR     V_APPLYOP
     ENDIF
    ENDIF
   ENDIF
  ENDIF
 ENDIF
        push    af
        ld      a, 1            ; as BASIC does after a function
        ld      (EVALARGC), a
        pop     af
        jr      nc, done
        ld      a, (ERRCODE)
done:
ENDM

MACRO LDXSTR
        ld      (REG_X + 5), hl
        ld      (REG_X + 7), a
        ld      a, STRMARK
        ld      (REG_X + 4), a
ENDM

; BGOSUB "ref" -- run a BASIC subroutine (GOSUB ref) and come back here.
; ref = a line number or label as BASIC writes it: BGOSUB "100",
; BGOSUB "*DRAW". Only from a routine started by CALL in a RUNNING program.
; Returns Cy = 0 when the subroutine has returned. Without running anything:
; Cy = 1, A = 12h in direct mode (GOSUB needs a program), A = 40h if the line
; or label does not exist. Variables are the way to pass values.
; How: the macro points the interpreter at its own tokenised text
; ":GOSUB ref:CALL resume" and jumps into the statement loop (00:A3FEh); the
; subroutine's RETURN comes back to that text, whose CALL lands on "resume",
; which restores the stack, the line pointers and CALLIX.
; An error, END or STOP inside the subroutine ends the program as in BASIC
; (message "ERROR nn IN line"): the loop returns to "ended", which drops the
; machine code's stack frames down to the CALL statement (return address
; A35Ah) and leaves as the statement loop does; the code after the macro is
; not reached. After STOP, CONT runs the rest of the subroutine; its RETURN
; comes back to the macro's text, but the frame was given up, so "resume"
; (flag sv+15 clear) just returns to BASIC after the original CALL statement.
; Not re-entrant: the subroutine must not CALL this routine again. The
; machine code must be below the BASIC program (the USER area).
; Keeps IX, IY; destroys AF, BC, DE, HL, X, Y. 269 bytes + the length of ref.
MACRO BGOSUB ref
        LOCAL   text, resume, ended, scan, nf, sv, over, direct, lbl, chk
        LOCAL   bad, restore, stale
        ld      a, (7F36h)
        bit     1, a            ; direct mode?
        jp      nz, direct
        push    ix
        push    iy
        ld      (sv), sp
        ld      hl, (7F3Ah)     ; current line pointer
        ld      (sv + 2), hl
        ld      hl, (7F3Ch)
        ld      (sv + 4), hl
        ld      hl, (7F38h)     ; current text pointer
        ld      (sv + 6), hl
        ld      hl, (CALLIX)    ; where BASIC goes on after our CALL
        ld      (sv + 8), hl
        ld      hl, (7AA0h)
        ld      (sv + 10), hl
        ld      hl, (7AA2h)
        ld      (sv + 12), hl
        ld      a, (7900h)      ; mapped bank
        ld      (sv + 14), a
        ld      ix, text + 2    ; check that ref exists first
        call    PARSELREF
        jr      c, bad
        call    CHKSTR          ; Cy = 1: a number
        jr      nc, lbl
        call    FTOLINE         ; (7F18h) = the number
        jr      c, bad
        call    LINEFIND
        jr      chk
lbl:    call    FINDLINE        ; a label
chk:    jr      c, bad
        call    restore         ; the searches moved the line pointers
        call    94A1h           ; map bank 01h, as the statement loop does
        ld      a, 1
        ld      (sv + 15), a    ; active: "resume" may use the saved stack
        ld      hl, ended
        push    hl              ; where the loop returns when the program ends
        ld      ix, text        ; "byte before the next statement"
        ld      (7F38h), ix
        jp      0A3FEh          ; statement loop, as after a jump (A421h)
resume: ld      hl, sv + 15
        ld      a, (hl)
        or      a
        jr      z, stale
        ld      (hl), 0
        ld      sp, (sv)        ; the subroutine has returned
        call    restore
        pop     iy
        pop     ix
        or      a               ; Cy = 0
        jp      over
bad:    call    restore         ; ref not found: A = 40h (or 10h, 33h)
        pop     iy
        pop     ix
        ld      a, (ERRCODE)
        scf
        jp      over
stale:  call    restore         ; CONT after STOP came back here: the machine
        or      a               ; code's frame is gone, so return to BASIC
        ret                     ; after the original CALL statement
ended:  xor     a
        ld      (sv + 15), a    ; the program has ended: frame given up
        ld      hl, (sv)        ; find the outer loop's frame: the word A35Ah
scan:   ld      e, (hl)         ; that the CALL statement was called with
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      a, e
        cp      5Ah
        jr      nz, nf
        ld      a, d
        cp      0A3h
        jr      nz, nf
        ld      sp, hl          ; drop it and everything above
        ret                     ; leave as the outer loop does (A3B7h)
nf:     ld      a, h
        cp      80h             ; the stack is below 8000h
        jr      c, scan
        jp      BASMODE         ; not found: clean BASIC prompt
restore: ld     hl, (sv + 2)
        ld      (7F3Ah), hl
        ld      hl, (sv + 4)
        ld      (7F3Ch), hl
        ld      hl, (sv + 6)
        ld      (7F38h), hl
        ld      hl, (sv + 8)
        ld      (CALLIX), hl
        ld      hl, (sv + 10)
        ld      (7AA0h), hl
        ld      hl, (sv + 12)
        ld      (7AA2h), hl
        ld      a, (sv + 14)
        ld      (7900h), a
        jp      0BAB2h          ; map that bank again (and return)
direct: ld      a, E_MODE       ; GOSUB needs a running program
        ld      (ERRCODE), a
        scf
        jp      over
text:   defb    ':', 0FEh, 62h  ; :GOSUB
        defm    ref
        defb    ':', 0FEh, 31h  ; :CALL
        defb    '0' + (resume / 10000) % 10, '0' + (resume / 1000) % 10
        defb    '0' + (resume / 100) % 10, '0' + (resume / 10) % 10
        defb    '0' + resume % 10, 0Dh
sv:     defs    16
over:
ENDM

; TOBASIC -- leave the program for a clean BASIC prompt (never returns).
; Use it instead of JP 0000h / BFF4h, which may ask "MEMORY CLEAR O.K.?".
MACRO TOBASIC
        jp      BASMODE
ENDM

; AUTOSTART addr -- make BASIC start the code at addr by itself each time it
; starts the RUN-mode prompt (BASMODE, BASIC key, power on): writes the
; signature "MACHINE LANGUAGE" at AUTOSIG (0040h) and JP addr at AUTOJP
; (0050h), which RUNLOOP checks through 01:FF23 (chapter 11.1). The code at
; addr is entered by a jump, with SP near 7FFEh: end it with TOBASIC, not RET.
; Destroys BC, DE, HL, flags. 32 bytes.
MACRO AUTOSTART addr
        LOCAL   sig, end
        ld      hl, sig
        ld      de, AUTOSIG
        ld      bc, 19
        ldir
        jr      end
sig:    defm    "MACHINE LANGUAGE"
        defb    0C3h            ; JP addr, at AUTOJP
        defw    addr
end:
ENDM

; AUTOSTOP -- remove the autostart signature (one byte is enough). Call it
; first in the autostarted code unless it must run at every prompt.
; Destroys A. 4 bytes.
MACRO AUTOSTOP
        xor     a
        ld      (AUTOSIG), a
ENDM

; ================================================================ BASIC CALL arguments
; A routine started by BASIC "CALL addr,arg1,arg2,..." is entered with IX on
; the last character of addr; BASIC continues from (CALLIX 79B5h) after RET.
; Each ARGxxx macro parses the next ",argument" at IX+1 (a full BASIC
; expression: variables, functions, strings), advances IX past it and stores
; IX in CALLIX, so BASIC skips what was read. Results:
;   Cy = 0          argument read
;   Cy = 1, Z = 1   no more arguments ((IX+1) is not ','), A = 0, IX unchanged
;   Cy = 1, Z = 0   bad argument, A = (ERRCODE); CALLIX is not advanced, so
;                   BASIC stops on that text with an error after RET.
; The routine cannot return an error to BASIC itself (the CALL handler clears Cy).
; All destroy AF, BC, DE, HL, IY, X, Y and the evaluator stacks; IX = new pointer.
; EVAL frees the string buffer: copy an ARGSTR text before the next ARGxxx.

; ARGINT -- HL = signed integer -32768..32767 (fraction truncated). 34 bytes.
MACRO ARGINT
        LOCAL   none, err, done
        ld      a, (ix+1)
        cp      ','
        jr      nz, none
        inc     ix
        call    EVAL
        jr      c, err
        call    FTOSINT
        jr      c, err
        ld      (CALLIX), ix
        jr      done
none:   xor     a
        scf
        jr      done
err:    ld      a, (ERRCODE)
        or      a
        scf
done:
ENDM

; ARGUINT -- HL = unsigned integer 0..65535 (addresses). 34 bytes.
MACRO ARGUINT
        LOCAL   none, err, done
        ld      a, (ix+1)
        cp      ','
        jr      nz, none
        inc     ix
        call    EVAL
        jr      c, err
        call    FTOUINT
        jr      c, err
        ld      (CALLIX), ix
        jr      done
none:   xor     a
        scf
        jr      done
err:    ld      a, (ERRCODE)
        or      a
        scf
done:
ENDM

; ARGNUM -- X = the number (packed BCD; use STX, PRINTNUM, the FN_ math). 40 bytes.
MACRO ARGNUM
        LOCAL   none, err, typ, done
        ld      a, (ix+1)
        cp      ','
        jr      nz, none
        inc     ix
        call    EVAL
        jr      c, err
        call    CHKSTR          ; Cy = 1: a number
        jr      nc, typ
        ld      (CALLIX), ix
        or      a
        jr      done
none:   xor     a
        scf
        jr      done
typ:    ld      a, E_TYPE
        ld      (ERRCODE), a
err:    ld      a, (ERRCODE)
        or      a
        scf
done:
ENDM

; ARGSTR -- HL = address of the text, B = its length (0-255); the text is
; NOT 0-terminated (it was found in the string buffer at 7E00h). 47 bytes.
MACRO ARGSTR
        LOCAL   none, err, typ, done
        ld      a, (ix+1)
        cp      ','
        jr      nz, none
        inc     ix
        call    EVAL
        jr      c, err
        call    CHKSTR          ; Cy = 1: a number
        jr      c, typ
        ld      hl, (REG_X + 5)
        ld      a, (REG_X + 7)
        ld      b, a
        ld      (CALLIX), ix
        or      a
        jr      done
none:   xor     a
        scf
        jr      done
typ:    ld      a, E_TYPE
        ld      (ERRCODE), a
err:    ld      a, (ERRCODE)
        or      a
        scf
done:
ENDM

; ARGXY -- ",(x,y)": HL = x, DE = y, signed integers (GET2INT, as the graphics
; statements). 29 bytes.
MACRO ARGXY
        LOCAL   none, err, done
        ld      a, (ix+1)
        cp      ','
        jr      nz, none
        inc     ix
        call    GET2INT
        jr      c, err
        ld      (CALLIX), ix
        jr      done
none:   xor     a
        scf
        jr      done
err:    ld      a, (ERRCODE)
        or      a
        scf
done:
ENDM

; ARGARRAY -- the next argument names a DIMed array, written with empty
; brackets: C(), N$(), AB(), AB$(). Returns the array itself, so the routine
; can read or change every element in place:
;   HL = address of element (0) / (0,0)   B = first dimension (DIM value)
;   C  = second dimension (0 for 1-D)     A = element size (8 numeric, 16 or
;   DE = number of elements, (B+1)*(C+1)      the DIM *n length for strings)
; Element (i) is at HL + i*A; element (i,j) at HL + (i*(C+1) + j) * A: the
; last index varies fastest. DIM X(0,n) has the layout of X(n) and is
; reported as 1-D (B = n, C = 0).
; Numbers are packed BCD (LDX/STX); strings are padded with 00h.
; Errors (Cy=1, Z=0, A=code): 10h not "name()", 31h E_NODIM array not DIMed.
; Destroys AF, BC, DE, HL, IY. 118 bytes.
MACRO ARGARRAY
        LOCAL   none, err, syn, nodim, one, got, mul, done
        ld      a, (ix+1)
        cp      ','
        jr      nz, none
        inc     ix
        xor     a
        ld      (VFLAGS), a
        call    VARNAME         ; "C(" -> 7F0Ah/7F0Bh with the array bit
        jr      c, err
        ld      a, (VFLAGS)
        bit     3, a            ; array?
        jr      z, syn
        ld      a, (ix+1)       ; IX is on "(": want ")"
        cp      ')'
        jr      nz, syn
        inc     ix
        push    ix
        call    VARFIND         ; IX = entry + 1
        jr      c, nodim
        ld      a, (ix+4)       ; entry +5: first dimension, 0 if 1-D
        or      a
        jr      z, one
        ld      b, a
        ld      c, (ix+3)       ; entry +4: last dimension
        jr      got
one:    ld      b, (ix+3)
        ld      c, 0
got:    ld      a, (ix+5)       ; entry +6: element size
        push    ix
        pop     hl
        ld      de, 6
        add     hl, de          ; HL = first element
        pop     ix
        ld      (CALLIX), ix
        push    hl
        push    af
        ld      hl, 0
        ld      d, 0
        ld      e, b
        inc     de              ; B + 1
        ld      a, c
mul:    add     hl, de          ; C + 1 times
        sub     1
        jr      nc, mul
        ex      de, hl
        pop     af
        pop     hl
        or      a               ; Cy = 0
        jr      done
nodim:  pop     ix
        ld      a, E_NODIM
        ld      (ERRCODE), a
        jr      err
syn:    ld      a, E_SYNTAX
        ld      (ERRCODE), a
err:    ld      a, (ERRCODE)
        or      a
        scf
        jr      done
none:   xor     a
        scf
done:
ENDM

; RETARRAY -- like ARGARRAY, but an array that does not exist yet is created
; first, as BASIC DIM would, so a routine can return a whole array:
;   inputs  B = first dimension, C = second dimension (0: 1-D),
;           A = string length for a string array (0: default 16; must be 0
;           for a numeric array)
;   CALL 259,R()  with B=4, C=0  ->  DIM R(4);   with B=1, C=2 -> DIM R(1,2)
;   CALL 259,Q$() with B=1, C=0, A=3  ->  DIM Q$(1)*3
; The new array is zero-filled. An existing array is returned unchanged with
; its own dimensions (check B, C, DE). Outputs and flags as ARGARRAY; DIM
; errors (60h no memory, 10h...) come back as Cy=1, Z=0, A = code.
; The DIM text is built at TMPTEXT (7EE0h, end of the string buffer).
; Destroys AF, BC, DE, HL, IY. 313 bytes (it contains ARGARRAY): use it once,
; in a subroutine (getarr: RETARRAY / ret), and CALL that.
MACRO RETARRAY
        LOCAL   again, ok, fail, nodim, nodim2, dimerr, nm, nmend, one, nolen
        LOCAL   dec, dg, dg1, wr, skip, over
        push    af              ; SP+6: F, SP+7: string length
        push    bc              ; SP+4: C, SP+5: B
        ld      de, 0
        push    de              ; SP+2: tried flag
        push    ix              ; SP+0: text pointer
again:  ARGARRAY
        jp      nc, ok
        push    af
        cp      E_NODIM
        jr      z, nodim
        pop     af              ; other error or no argument: keep flags
        jp      fail
nodim:  pop     af
        pop     ix              ; back to the argument
        pop     de
        bit     0, e
        jp      nz, nodim2      ; DIM done but still not found
        inc     e
        push    de
        push    ix
        ld      de, TMPTEXT     ; build "name(B[,C])[*A]", 0Dh
        push    ix
        pop     hl
        inc     hl
        inc     hl              ; skip the ','
nm:     ld      a, (hl)
        cp      '('
        jr      z, nmend
        ld      (de), a
        inc     de
        inc     hl
        jr      nm
nmend:  ld      (de), a         ; '('
        inc     de
        ld      hl, 5
        add     hl, sp
        ld      a, (hl)         ; B
        call    dec
        ld      hl, 4
        add     hl, sp
        ld      a, (hl)         ; C
        or      a
        jr      z, one
        ld      a, ','
        ld      (de), a
        inc     de
        ld      a, (hl)
        call    dec
one:    ld      a, ')'
        ld      (de), a
        inc     de
        ld      hl, 7
        add     hl, sp
        ld      a, (hl)         ; string length
        or      a
        jr      z, nolen
        ld      a, '*'
        ld      (de), a
        inc     de
        ld      a, (hl)
        call    dec
nolen:  ld      a, 0Dh
        ld      (de), a
        ld      ix, TMPTEXT - 1
        FAR     V_DIMST
        pop     ix
        jr      c, dimerr
        push    ix
        jp      again
dimerr: pop     iy              ; tried, dims, length
        pop     iy
        pop     iy
        ld      a, (ERRCODE)
        or      a
        scf
        jr      over
nodim2: pop     iy              ; dims, length
        pop     iy
        ld      a, E_NODIM
        or      a
        scf
        jr      over
; A (0-255) as decimal text at DE, no leading zeros; uses B, C, L
dec:    ld      c, 0
        ld      b, 100
        call    dg
        ld      b, 10
        call    dg
        add     a, '0'
        ld      (de), a
        inc     de
        ret
dg:     ld      l, '0' - 1
dg1:    inc     l
        sub     b
        jr      nc, dg1
        add     a, b
        push    af
        ld      a, l
        cp      '0'
        jr      nz, wr
        bit     0, c
        jr      z, skip
wr:     ld      (de), a
        inc     de
        set     0, c
skip:   pop     af
        ret
ok:
fail:   pop     iy              ; drop the 4 saved words, flags kept
        pop     iy
        pop     iy
        pop     iy
over:
ENDM

; ---- returning values to BASIC
; BASIC CALL has no return value: the routine stores its result into a BASIC
; variable. RETNUM / RETSTR take the variable from the next ",name" argument
; (CALL 259,x,R  or  CALL 259,x,S$  or  CALL 259,x,AB$): a simple variable,
; fixed (A-Z, A$-Z$) or dynamic (two letters), created if it does not exist.
; Arrays are not supported. Same result flags as the ARGxxx macros
; (Cy=0 stored; Cy=1 Z=1 no more arguments; Cy=1 Z=0 error, A = code:
; 90h E_TYPE wrong variable type, 10h bad name, 60h no memory).

; RETNUM -- store X into the numeric variable named by the next argument.
; Destroys AF, BC, DE, HL, IY; X kept. 59 bytes.
MACRO RETNUM
        LOCAL   none, err, typ, done
        ld      a, (ix+1)
        cp      ','
        jr      nz, none
        inc     ix
        ld      a, 02h          ; only "create if missing": stale bits
        ld      (VFLAGS), a     ; (read, string, fixed) would mislead it
        call    VARADDRP        ; IY = value - 1, IX on the name
        jr      c, err
        ld      a, (VFLAGS)
        bit     2, a            ; string variable?
        jr      nz, typ
        push    iy
        pop     de
        inc     de
        ld      hl, REG_X
        ld      bc, 8
        ldir
        ld      (CALLIX), ix
        or      a
        jr      done
none:   xor     a
        scf
        jr      done
typ:    ld      a, E_TYPE
        ld      (ERRCODE), a
err:    ld      a, (ERRCODE)
        or      a
        scf
done:
ENDM

; RETSTR -- store the text at HL, length B, into the string variable named
; by the next argument. A$-Z$ keep 7 characters, two-letter AB$ keep 16; the
; rest is cut, shorter texts are padded with 00h. Destroys AF, BC, DE, HL,
; IY. 85 bytes.
MACRO RETSTR
        LOCAL   none, err, typ, dyn, fill, pad, put, fin, done
        ld      a, (ix+1)
        cp      ','
        jr      nz, none
        inc     ix
        push    hl
        push    bc
        ld      a, 02h          ; only "create if missing": stale bits
        ld      (VFLAGS), a     ; (read, string, fixed) would mislead it
        call    VARADDRP        ; IY = value - 1; A = size if dynamic
        pop     bc
        pop     hl
        jr      c, err
        ld      c, a            ; capacity of a dynamic string (16)
        ld      a, (VFLAGS)
        bit     2, a
        jr      z, typ          ; not a string variable
        push    iy
        pop     de
        inc     de              ; DE = value address
        bit     4, a
        jr      z, dyn
        ld      a, 0F5h         ; fixed A$-Z$: F5h + 7 characters
        ld      (de), a
        inc     de
        ld      c, 7
dyn:
fill:   ld      a, c
        or      a
        jr      z, fin
        ld      a, b
        or      a
        jr      z, pad
        ld      a, (hl)
        inc     hl
        dec     b
        jr      put
pad:    xor     a
put:    ld      (de), a
        inc     de
        dec     c
        jr      fill
fin:    ld      (CALLIX), ix
        or      a
        jr      done
none:   xor     a
        scf
        jr      done
typ:    ld      a, E_TYPE
        ld      (ERRCODE), a
err:    ld      a, (ERRCODE)
        or      a
        scf
done:
ENDM

; STXVAR c -- store X into the fixed numeric variable c ('A'..'Z'), no
; parsing: STXVAR 'R'. A string there (R$) is overwritten. Destroys BC, DE, HL.
; 11 bytes.
MACRO STXVAR c
        STX     78C8h - 8 * (c - 'A')
ENDM

; ================================================================ keyboard input
; WAITCHAR -- wait for a key and return its character in A (GETCHR), with the
; mode keys (BASIC, TEXT, ...) ignored instead of leaving the program. CAPS,
; 2ndF, kana and DRG are applied and GETCHR waits again. Codes: CH_xxx.
MACRO WAITCHAR
        ld      hl, SYSFLAGS
        set     1, (hl)         ; lock the mode keys
        call    GETCHR
        ld      hl, SYSFLAGS
        res     1, (hl)
ENDM

; WAITKEYCODE -- wait for a key press and return its raw key code in A
; (GETKEY: K_xxx, +80h with SHIFT). No lock-key or mode-key handling.
MACRO WAITKEYCODE
        call    GETKEY
ENDM

; WAITRELEASE -- wait until no key is down (INKEY polling). Out: A = 0, Cy = 0.
MACRO WAITRELEASE
        LOCAL   loop
loop:   call    INKEY
        jr      c, loop
ENDM

; INPUTLINE row -- read a line of text with the ROM line editor, prompt '>'
; at the start of row 0-5 (constant). Editing: BS, INS, DEL, left/right,
; CAPS/2ndF/kana. RETURN ends: text in INBUF (7C00h) ending with 0Dh,
; B = length, HL -> the 0Dh, Cy = 0. BREAK ends with Cy = 1 (text so far in
; INBUF). Up/down are ignored. Destroys all registers.
MACRO INPUTLINE row
        LOCAL   getk, edit, brk, done, cnt, end
        ld      a, (row) - 1
        ld      (LASTROW), a    ; the line goes on the row after LASTROW
        call    INPROMPT
getk:   call    EDGETKEY        ; A = character or control code
        cp      CH_RETURN
        jr      z, done
        cp      CH_BREAK
        jr      z, brk
        cp      CH_UP           ; up / down: ignore
        jr      z, getk
        cp      CH_DOWN
        jr      z, getk
        cp      10h             ; 10h 2ndF, 11h kana, 13h DRG, 14h CAPS
        jr      c, edit
        cp      15h
        jr      nc, edit
        cp      CH_INS          ; 12h is INS: an editing key
        jr      z, edit
        call    LOCKKEY
        call    SYMREDRAW
        jr      getk
edit:   call    EDKEY
        jr      getk
brk:    scf
        jr      end
done:   ld      hl, INBUF
        ld      b, 0
cnt:    ld      a, (hl)
        cp      CH_RETURN
        jr      z, end          ; Cy = 0 here (cp equal)
        inc     hl
        inc     b
        jr      cnt
end:
ENDM

; INPUTNUM row -- INPUTLINE, then evaluate the typed text as a BASIC
; expression (a number, "2*PI", "A+1", ...). Out: X = value, Cy = 0;
; Cy = 1 on BREAK (ERRCODE unchanged) or on an error in the expression
; (ERRCODE = BASIC code, e.g. 10h syntax). The typed text stays in INBUF.
MACRO INPUTNUM row
        LOCAL   end
        INPUTLINE row
        jr      c, end
        ld      ix, INBUF - 1
        ld      iy, TOKBUF - 1
        call    TOKENIZE
        jr      c, end
        ld      ix, TOKBUF - 1
        call    EVAL
end:
ENDM

; ================================================================ number printing
; PRINTNUM row, col -- print the number in X as BASIC's PRINT shows it
; (10 significant digits, no trailing zeros, exponent if needed). X must be a
; number. X is rounded to 10 digits and then replaced by a string descriptor;
; STRBUF is reset. Self-contained: does not need math.inc. Destroys all registers.
MACRO PRINTNUM row, col
        LOCAL   end
        call    UNPACKX
        call    ROUND10
        call    PACKX
        ld      hl, FMTFLAGS
        ld      a, (hl)
        and     0FCh            ; STR$ leaves bit 0 set after an exponent
        ld      (hl), a         ; result; the next number would use E format
        xor     a
        ld      (STRPOS), a
        FAR     V_STR           ; X = STR$ X
        ld      hl, (REG_X + 5)
        ld      a, (REG_X + 7)
        or      a
        jr      z, end
        ld      b, a
        ld      de, (row) * 256 + (col)
        call    PUTSTR
end:
ENDM

; PRINTINT row, col -- print HL as a SIGNED 16-bit decimal (-32768..32767).
; Uses X and Y. Destroys all registers.
MACRO PRINTINT row, col
        ld      (REG_Y), hl
        call    I2F             ; X = HL (signed)
        PRINTNUM row, col
ENDM

; PRINTUINT row, col -- print HL as an UNSIGNED 16-bit decimal (0..65535).
; Uses X and Y. Destroys all registers.
MACRO PRINTUINT row, col
        LOCAL   pos, n65536
        ld      (REG_Y), hl
        push    hl
        call    I2F             ; signed conversion
        pop     hl
        bit     7, h
        jr      z, pos          ; < 8000h: done
        ld      hl, n65536
        ld      de, REG_Y
        ld      bc, 8
        ldir
        call    FADDP           ; X = X + 65536
        jr      pos
n65536: defb    00h, 40h, 65h, 53h, 60h, 00h, 00h, 00h
pos:
        PRINTNUM row, col
ENDM

; PRINTHEX8 row, col -- print A as 2 hex digits. PRINTHEX16 row, col -- print
; HL as 4 hex digits. Plain Z80 code (no BCD). Out: DE = position after the
; last digit. Destroys AF BC HL.
MACRO PRINTHEX8 row, col
        ld      h, a
        ld      b, 2
        ld      de, (row) * 256 + (col)
        HEXDIGITS_
ENDM

MACRO PRINTHEX16 row, col
        ld      b, 4
        ld      de, (row) * 256 + (col)
        HEXDIGITS_
ENDM

; internal: print the top B hex digits of HL at DE
MACRO HEXDIGITS_
        LOCAL   loop
loop:   xor     a
        add     hl, hl
        rla
        add     hl, hl
        rla
        add     hl, hl
        rla
        add     hl, hl
        rla                     ; A = next nibble
        add     a, 90h          ; 0-15 -> '0'-'9', 'A'-'F'
        daa
        adc     a, 40h
        daa
        push    bc
        push    hl
        call    PUTCHR          ; keeps DE
        pop     hl
        pop     bc
        inc     e
        djnz    loop
ENDM
