; DEG/DMS helpers of bank 12h: range check 12:FFE8 and dd.mmss carry 12:FFEB.
; Both work on the packed number X (7F10h) read as dd.mmss (degrees.minutes
; seconds). 12:FFE8 (C20Fh) returns Cy = 1 if |X| >= 10000 (also for 9999.99..
; that would round up to 10000), else Cy = 0; X is not changed (Y is used for
; the 9999.99.. case). FN_DEG (02:C0F9) calls it first and raises an error on
; Cy = 1. 12:FFEB (C26Ah) normalises X: seconds >= 60 carry into the minutes,
; minutes >= 60 into the degrees, and the 12-digit mantissa is rounded to 10
; digits; the sign/DMS flag nibble is kept. Here: 1234.5678 -> 1234.5718
; (78 s = 1' 18"), 59.7959 -> 60.1959, -12.6075 (DMS flag) -> -13.0115, and
; 12345 fails the range check.
; @expect mem 1F00 00 01
; @expect mem 1F10 00 30 12 34 57 18 00 00
; @expect mem 1F18 00 10 60 19 59 00 00 00
; @expect mem 1F20 00 1C 13 01 15 00 00 00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      hl, n1
        call    ldx
        FAR     V_DMSCHK
        ld      a, 0
        rla
        ld      (1F00h), a      ; 0: in range
        ld      hl, n4
        call    ldx
        FAR     V_DMSCHK
        ld      a, 0
        rla
        ld      (1F01h), a      ; 1: 12345 is out of range

        ld      hl, n1
        ld      de, 1F10h
        call    norm
        ld      hl, n2
        ld      de, 1F18h
        call    norm
        ld      hl, n3
        ld      de, 1F20h
        ; fall through
norm:   push    de
        call    ldx
        FAR     V_DMSNORM
        pop     de
        ld      hl, REG_X
        ld      bc, 8
        ldir
        ret

ldx:    ld      de, REG_X
        ld      bc, 8
        ldir
        ret

n1:     defb    00h, 30h, 12h, 34h, 56h, 78h, 00h, 00h  ; 1234.5678
n2:     defb    00h, 10h, 59h, 79h, 59h, 00h, 00h, 00h  ; 59.7959
n3:     defb    00h, 1Ch, 12h, 60h, 75h, 00h, 00h, 00h  ; -12.6075, DMS flag
n4:     defb    00h, 40h, 12h, 34h, 50h, 00h, 00h, 00h  ; 12345
