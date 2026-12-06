; Convert 16-bit integers to text.
; I2F (BBB0h) reads a SIGNED 16-bit integer from 7F18h/7F19h (not from HL)
; and returns it as packed X. For an unsigned value >= 8000h, add 65536 with
; FADDP (BE7Ah, packed X = X + Y). FN_STR (STR$, 02:F4BCh) and FN_HEX (HEX$,
; 02:F664h) turn X into text in the string buffer 7E00h; X becomes a string
; descriptor (byte 4 = D0h, address in bytes 5-6, length in byte 7).
; @expect text 0 "-12345"
; @expect text 1 "40000"
; @expect text 2 "&H9C40"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0
        call    RPTCHR

        ld      hl, -12345      ; signed
        ld      (FP_Y), hl
        call    I2F             ; X = -12345
        ld      de, 0000h
        call    PRINTX

        ld      hl, 40000       ; unsigned (9C40h)
        call    utof
        ld      de, 0100h
        call    PRINTX

        ld      hl, 40000
        call    utof
        xor     a
        ld      (STRPOS), a     ; string buffer from its start
        call    FN_HEX          ; X = "9C40"
        ld      a, '&'
        ld      de, 0200h
        call    PUTCHR
        ld      a, 'H'
        ld      de, 0201h
        call    PUTCHR
        ld      de, 0202h
        jp      PRINTS

; utof: unsigned HL -> packed X
utof:   ld      (FP_Y), hl
        push    hl
        call    I2F             ; signed conversion
        pop     hl
        bit     7, h
        ret     z               ; < 8000h: done
        ld      hl, n65536      ; Y = 65536
        ld      de, FP_Y
        ld      bc, 8
        ldir
        jp      FADDP           ; X = X + Y (packed, signed)

n65536: defb    00h, 40h, 65h, 53h, 60h, 00h, 00h, 00h

        include "math.inc"
