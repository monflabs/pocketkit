; INSLN (BE65h) with E > 0 inserts 24 blank cells at (D,E) in the text
; flow, which is what the line editor needs when a logical line grows:
; row D is cleared from column E, row D+1 gets blanks in columns 0..E-1
; and the old tail of row D in columns E..23. Rows below move down one
; row, the old row 5 is lost. DE returns the last position cleared.
; Here: rows 0-5 hold "0000...", "1111...", ...; INSLN at (1,4).
; @expect text 0 "000000000000000000000000"
; @expect text 1 "1111"
; @expect text 2 "    11111111111111111111"
; @expect text 3 "222222222222222222222222"
; @expect text 5 "444444444444444444444444"
; @expect reg de 0203
        include "g850.inc"
        org     0100h

        ld      de, 0000h
fill:   ld      a, d            ; row D full of the digit D
        add     a, '0'
        ld      b, 24
        push    de
        call    RPTCHR
        pop     de
        inc     d
        ld      a, d
        cp      6
        jr      nz, fill

        ld      de, 0104h       ; row 1, column 4
        call    INSLN
        ret
