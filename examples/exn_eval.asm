; Evaluate a BASIC expression typed as text.
; EVAL (BFBBh) needs TOKENISED text (keywords as FEh,code), so run TOKENIZE
; (BEE3h) first: IX = source - 1, IY = destination - 1. The destination must
; not cross a 256-byte page; 7D00h (BASIC's own tokenised-input buffer) is
; the natural choice. Both texts end with 0Dh. EVAL takes IX = text - 1 and
; returns X (a number, or a string descriptor with byte 4 = D0h), Cy=1 and
; 7F34h on error. EVAL resets the string buffer (79F7h = 0).
; @setup w 78C8 0000500000000000
; @expect text 0 "SQR 2*3+A"
; @expect text 1 "9.242640687"
; @expect text 2 "MID$("HELLO",2,3)+CHR$33"
; @expect text 3 "ELL!"
; @expect mem 7D00 FEEA282248454C4C4F222C322C33292BFEF033330D
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0
        call    RPTCHR

        ld      hl, e1
        ld      de, 0000h
        ld      b, e1len
        call    PUTSTR
        ld      ix, e1 - 1
        call    evaltext        ; A = 5: SQR 2*3+5
        ret     c
        ld      de, 0100h
        call    PRINTX

        ld      hl, e2
        ld      de, 0200h
        ld      b, e2len
        call    PUTSTR
        ld      ix, e2 - 1
        call    evaltext
        ret     c
        ld      de, 0300h
        jp      PRINTS          ; the result is a string

; evaltext: IX = text - 1 (ends with 0Dh) -> X, Cy=1 on error
evaltext:
        ld      iy, 7D00h - 1
        call    TOKENIZE        ; "SQR" -> FEh 94h ... into 7D00h
        ret     c
        ld      ix, 7D00h - 1
        jp      EVAL

e1:     defm    "SQR 2*3+A"
e1len   equ     $ - e1
        defb    0Dh
e2:     defm    "MID$(", 22h, "HELLO", 22h, ",2,3)+CHR$33"
e2len   equ     $ - e2
        defb    0Dh

        include "math.inc"
