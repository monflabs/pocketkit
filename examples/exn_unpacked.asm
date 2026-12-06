; Core arithmetic on "unpacked" registers: FMUL (BED1h) and FDIV (BECBh).
; The core routines work on magnitudes: the sign nibble of X (7F10h) and
; Y (7F18h) must be 0, and the signs live in 7F31h (bit 0 = X, bit 1 = Y).
; UNPACKX (818Ah) moves the sign of a packed X into 7F31h (it rewrites the whole
; byte, so set the Y bit afterwards); PACKX (81ACh) puts it back.
; ROUND10 (81BBh) rounds to the 10 digits BASIC shows (STR$ truncates).
; Computes 10 / (-1.5 * 2.25) = -2.962962963.  Note FDIV is X = Y / X.
; @expect text 0 "-2.962962963"
; @expect mem 78C8 0008296296296300
; @expect reg cy 0
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0
        call    RPTCHR

        ld      hl, m15         ; X = -1.5 (packed)
        ld      de, FP_X
        ld      bc, 8
        ldir
        call    UNPACKX         ; 7F31h = 01h, X = 1.5
        ld      hl, n225        ; Y = 2.25, positive: bit 1 of 7F31h stays 0
        ld      de, FP_Y
        ld      bc, 8
        ldir
        call    FMUL            ; X = X * Y = 3.375, sign bit 0 = 1
        ret     c
        ld      hl, n10         ; Y = 10 (Y was overwritten by FMUL)
        ld      de, FP_Y
        ld      bc, 8
        ldir
        ld      hl, FP_SIGNS
        res     1, (hl)         ; Y is positive
        call    FDIV            ; X = Y / X = 10 / -3.375
        ret     c               ; X = 0 would give Cy=1, (7F34h) = 21h
        call    ROUND10         ; round 12 -> 10 digits, like the BASIC evaluator
        call    PACKX           ; sign back into the nibble of 7F11h

        ld      hl, FP_X        ; store in BASIC variable A
        ld      de, VAR_A
        ld      bc, 8
        ldir
        ld      de, 0000h
        call    PRINTX
        or      a
        ret

m15:    defb    00h, 08h, 15h, 00h, 00h, 00h, 00h, 00h    ; -1.5
n225:   defb    00h, 00h, 22h, 50h, 00h, 00h, 00h, 00h    ; 2.25
n10:    defb    00h, 10h, 10h, 00h, 00h, 00h, 00h, 00h    ; 10

        include "math.inc"
