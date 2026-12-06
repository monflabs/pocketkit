; Parse hexadecimal text with HEXVAL (BD42h).
; IX = text - 1 (the "&H" prefix must already be skipped). Up to 10 hex
; digits are read as a SIGNED 40-bit number, so FFFFFFFFFF = -1. Parsing
; stops at the first non-hex character; IX is left on the last digit.
; @expect text 0 "1F3 = 499"
; @expect text 1 "FFFFFFFFFF = -1"
; @expect reg de 01F3
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0
        call    RPTCHR

        ld      ix, h2 - 1
        call    HEXVAL          ; X = -1
        ld      de, 010Dh
        call    PRINTX
        ld      hl, h2
        ld      de, 0100h
        ld      b, 13
        call    PUTSTR

        ld      ix, h1 - 1
        call    HEXVAL          ; X = 499
        ld      de, 0006h
        call    PRINTX
        ld      hl, h1
        ld      de, 0000h
        ld      b, 6
        call    PUTSTR
        ld      ix, h1 - 1
        call    HEXVAL
        jp      FTOUINT         ; DE = 01F3h

h1:     defm    "1F3 = "        ; the space stops the parser
h2:     defm    "FFFFFFFFFF = "

        include "math.inc"
