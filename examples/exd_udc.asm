; User-defined characters with GPF (BFD0h): write raw LCD bytes at a text
; position. HL = pattern, B = number of bytes, D = row, E = text column
; (pixel column = E*6). Each byte is one 8-dot column, bit 0 at the top.
; A character cell is 6 bytes wide (5 font columns + 1 gap), so 6 bytes per
; glyph keep the text grid. GPF does not wrap: stay within the row.
; (The test harness OCR shows a glyph that is not in the font as "?".)
; @expect text 0 "A?"
; @expect mem 0200 1C3E7C3E1C00
; @expect pixel 8 0 0
; @expect pixel 8 4 1
; @expect pixel 6 2 1
; @expect pixel 11 3 0
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR
        ld      a, 'A'
        ld      de, 0000h
        call    PUTCHR          ; an ordinary character in column 0

        ld      hl, heart
        ld      b, 6            ; one cell = 6 columns
        ld      de, 0001h       ; row 0, text column 1 (pixels 6-11)
        call    GPF

        ld      hl, 0200h       ; read the cell back with LDPSTR (BD00h)
        ld      b, 6
        ld      de, 0001h
        call    LDPSTR
        ret

heart:  defb    1Ch, 3Eh, 7Ch, 3Eh, 1Ch, 00h    ; a small heart
