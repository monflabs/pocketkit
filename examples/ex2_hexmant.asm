; Hex-digit mantissa -> number: 02:FF1F (HEXMANT, 02:C15C), the second half of HEXVAL.
; In: X holds up to 10 hex digits as "mantissa" nibbles from 7F12h high nibble,
; the exponent units nibble (7F11h high) = digit count - 1, 7F10h = 0. This is
; what HEXVAL's digit loop builds from "&H..." text. Out: packed X = the signed
; 40-bit value (10 digits FFFFFFFFFF = -1). It also swaps IX with (7F38h) and
; skips a "." and following "0"s in the text at (7F38h) (so "&HFF.00" reads as
; FF); IX itself is restored. Point (7F38h) at harmless text such as 0Dh.
; Here: FF -> 255; ABCD -> 43981; FFFFFFFFFF -> -1; (7F38h) on ".00+" ends on "+".
; @expect mem 1F00 0020255000000000 0040439810000000 0008100000000000
; @expect mem 1F18 03
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      hl, h1
        ld      de, 1F00h
        call    conv
        ld      hl, h2
        ld      de, 1F08h
        call    conv
        ld      hl, h3
        ld      de, 1F10h
        call    conv
        ld      hl, (7F38h)     ; skipped ".00": now on "+" = txt + 3
        ld      de, txt
        or      a
        sbc     hl, de
        ld      a, l
        ld      (1F18h), a
        ret

conv:   push    de
        ld      de, REG_X
        ld      bc, 8
        ldir
        ld      hl, txt
        ld      (7F38h), hl
        FAR     V_HEXMANT
        pop     de
        ld      hl, REG_X
        ld      bc, 8
        ldir
        ret

h1:     defb    00h, 10h, 0FFh, 00h, 00h, 00h, 00h, 00h         ; 2 digits FF
h2:     defb    00h, 30h, 0ABh, 0CDh, 00h, 00h, 00h, 00h        ; 4 digits ABCD
h3:     defb    00h, 90h, 0FFh, 0FFh, 0FFh, 0FFh, 0FFh, 00h     ; 10 digits
txt:    defm    ".00+"
        defb    0Dh
