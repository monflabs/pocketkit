; Round the mantissa of X to 11 - A digits: 02:FF37 (MANTRND, 02:C45C).
; Works on the 12 mantissa digits 7F12h-7F17h only: adds 5 below the last kept
; digit (half up, sign ignored), zeroes the dropped digits. A = 0..0Ah keeps
; 11..1 digits (A = 1: 10 digits). The exponent is not changed: a carry out
; of the first digit returns Cy = 1 with a zero mantissa (caller must write
; 1 and add 1 to the exponent). Not an error: ERRCODE untouched.
; Pitfall: it also zeroes 7 bytes after the last kept byte, i.e. part of Y
; (7F18h...). Used by the RUN-mode calculator's exponent display (00:AB2F).
; Here: 1.2345678905|6 A=1 -> 1.234567891; A=7 (4 digits) -> 1.235;
; 9.9999999999|56 A=1 -> Cy=1, mantissa 0.
; @expect mem 1F00 0000123456789100 0000123500000000 0000000000000000 01
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      hl, n1
        ld      a, 1
        ld      de, 1F00h
        call    rnd
        ld      hl, n1
        ld      a, 7
        ld      de, 1F08h
        call    rnd
        ld      hl, n2
        ld      a, 1
        ld      de, 1F10h
        call    rnd
        ld      a, 0
        rla                     ; Cy -> bit 0
        ld      (1F18h), a
        ret

rnd:    push    de
        push    af
        ld      de, REG_X
        ld      bc, 8
        ldir
        pop     af
        FAR     V_MANTRND
        pop     de
        push    af
        ld      hl, REG_X
        ld      bc, 8
        ldir
        pop     af
        ret

n1:     defb    00h, 00h, 12h, 34h, 56h, 78h, 90h, 56h
n2:     defb    00h, 00h, 99h, 99h, 99h, 99h, 99h, 56h
