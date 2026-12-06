; Trigonometry and the angle unit.
; The bank-13 functions SIN/COS/TAN/ASN/ACS/ATN use the unit in 7903h:
; 10h RAD, 30h GRAD, 60h DEG (bits 4-6; the low bits hold other flags,
; so change only bits 4-6). This program saves the unit, computes
; SIN 30 (DEG), SIN 0.5 (RAD), ATN 1 (GRAD), then restores the unit.
; STR$ (used by PRINTX) shows 10 digit places; the leading 0 of 0.479... uses one.
; @expect text 0 "0.5"
; @expect text 1 "0.479425538"
; @expect text 2 "50"
; @expect mem 7903 60
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0
        call    RPTCHR
        ld      a, (ANGLE)
        push    af              ; save the user's angle unit

        ld      b, ANG_DEG
        ld      hl, n30
        call    setx
        call    FN_SIN          ; SIN 30 degrees
        ld      de, 0000h
        call    PRINTX

        ld      b, ANG_RAD
        ld      hl, n05
        call    setx
        call    FN_SIN          ; SIN 0.5 radians
        ld      de, 0100h
        call    PRINTX

        ld      b, ANG_GRAD
        ld      hl, n1
        call    setx
        call    FN_ATN          ; ATN 1 in grads = 50
        ld      de, 0200h
        call    PRINTX

        pop     af
        ld      (ANGLE), a      ; restore
        ret

; setx: angle unit B, X = 8-byte number at HL
setx:   ld      a, (ANGLE)
        and     8Fh             ; keep the non-angle bits
        or      b
        ld      (ANGLE), a
        ld      de, FP_X
        ld      bc, 8
        ldir
        ret

n30:    defb    00h, 10h, 30h, 00h, 00h, 00h, 00h, 00h
n05:    defb    99h, 90h, 50h, 00h, 00h, 00h, 00h, 00h    ; exponent 999 = -1
n1:     defb    00h, 00h, 10h, 00h, 00h, 00h, 00h, 00h

        include "math.inc"
