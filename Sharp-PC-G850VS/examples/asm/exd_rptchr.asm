; RPTCHR (BFEEh) prints character A B times from DE, wrapping at column 24
; like PUTSTR, but it never scrolls: past the end of row 5 it stops.
; It returns C = the character, DE = 0600h and B = the count NOT printed.
; Here 30 'X' from row 5, column 0: 24 are printed, B = 6 come back.
; LCDTOP (790Dh) stays 0: there was no scroll.
; @expect text 5 "XXXXXXXXXXXXXXXXXXXXXXXX"
; @expect text 4 ""
; @expect reg b 6
; @expect reg c 58
; @expect reg de 0600
; @expect mem 790D 00
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144          ; the usual way to clear the screen
        ld      de, 0000h
        call    RPTCHR
        ld      a, 'X'
        ld      b, 30
        ld      de, 0500h
        call    RPTCHR
        ret
