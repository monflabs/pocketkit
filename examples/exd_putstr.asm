; PUTSTR (BFF1h) prints B characters from HL at row D, column E. At the end
; of a row it wraps to the next row; past row 5 it scrolls the screen up
; (SCROLL, BFEBh) and continues on row 5.
; On return C = number of scrolls, DE = position of the last character,
; HL = address of the last character.
; RPTCHR (BFEEh) is the same with one character (A) repeated B times.
; @expect text 0 "BBBBBBBBBBBBBBBBBBBBBBBB"
; @expect text 3 "----------------------- "
; @expect text 4 "ABCDEFGHIJKLMNOPQRSTUVWX"
; @expect text 5 "YZ0123"
; @expect reg c 1
; @expect reg de 0505
; @expect mem 790D 01
        include "g850.inc"
        org     0100h

        ld      a, 'A'
        ld      b, 24
        ld      de, 0000h
        call    RPTCHR          ; row 0: 24 x 'A' (scrolls away below)
        ld      a, 'B'
        ld      b, 24
        ld      de, 0100h
        call    RPTCHR          ; row 1: 24 x 'B'
        ld      a, '-'
        ld      b, 23
        ld      de, 0400h
        call    RPTCHR          ; row 4: 23 dashes

        ld      hl, text
        ld      b, textlen      ; 30 characters
        ld      de, 0500h       ; start on the last row
        call    PUTSTR          ; wraps after 24 -> scrolls once
        ret

text:   defm    "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123"
textlen equ     $ - text
