; Clear the screen and print a message.
; RPTCHR (BFEEh) repeats a character: A = char, B = count, D = row, E = column.
; PUTSTR (BFF1h) prints B characters from HL at row D, column E.
; @expect text 0 "HELLO, G850!"
; @expect text 1 ""
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144          ; 24 x 6 characters
        ld      de, 0000h
        call    RPTCHR          ; clear the screen
        ld      hl, msg
        ld      b, msglen
        ld      de, 0000h       ; row 0, column 0
        call    PUTSTR
        ret

msg:    defm    "HELLO, G850!"
msglen  equ     $ - msg
