; Parse numbers typed as text with STR2NUM (BF91h).
; IX must point ONE BYTE BEFORE the text (the parser pre-increments) and is
; left on the last character consumed. A leading "-" is not part of a
; literal (in BASIC it is an operator), so handle it yourself: parse the
; digits, then set the sign bit (bit 3 of 7F11h) unless the value is 0.
; FTOUINT (BF37h) then turns X into an unsigned 16-bit integer (DE and 7F18h).
; @expect text 0 "12500"
; @expect text 1 "-0.75"
; @expect mem 7F18 D430
; @expect reg de 30D4
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0
        call    RPTCHR

        ld      ix, text2 - 1
        call    parsesigned     ; X = -0.75
        ret     c
        ld      de, 0100h
        call    PRINTX

        ld      ix, text1 - 1
        call    parsesigned     ; X = 12500
        ret     c
        ld      de, 0000h
        push    de
        call    PRINTX          ; (destroys X, so parse again for FTOUINT)
        pop     de
        ld      ix, text1 - 1
        call    parsesigned
        call    FTOUINT         ; DE = (7F18h) = 12500 = 30D4h
        ret                     ; Cy=1 and (7F34h)=33h if out of 0..65535

; parsesigned: IX = text - 1. Optional "-", then a decimal literal.
; Returns packed X, Cy=1 on error (code in 7F34h).
parsesigned:
        ld      a, (ix+1)
        cp      '-'
        jp      nz, STR2NUM     ; no sign: just parse
        inc     ix              ; skip the minus sign
        call    STR2NUM
        ret     c
        ld      a, (FP_X + 2)   ; first mantissa byte is 0 only for zero
        or      a
        ret     z
        ld      hl, FP_X + 1
        set     3, (hl)         ; negative
        or      a
        ret

text1:  defm    "12.5E3", 0Dh
text2:  defm    "-0.75", 0Dh

        include "math.inc"
