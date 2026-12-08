; INSLN (BE65h) opens a blank line at row D: rows D..4 move down one row,
; the old row 5 is lost, and row D is cleared (from column E; with E > 0 it
; inserts 24 blank cells in the "text flow", see the chapter).
; CLRBELOW (BB8Ch) clears every row below LASTROW (7923h).
; @expect text 0 "ROW 0"
; @expect text 1 "ROW 1"
; @expect text 2 ""
; @expect text 3 "ROW 2"
; @expect text 4 ""
; @expect text 5 ""
        include "g850.inc"
        org     0100h

        ld      d, 0            ; write "ROW 0" .. "ROW 5"
fill:   ld      a, d
        add     a, '0'
        ld      (text + 4), a
        ld      hl, text
        ld      b, 5
        ld      e, 0
        push    de
        call    PUTSTR
        pop     de
        inc     d
        ld      a, d
        cp      6
        jr      nz, fill

        ld      de, 0200h       ; insert a blank line at row 2, column 0
        call    INSLN           ; ROW 2..ROW 4 move down, ROW 5 is lost

        ld      a, 3
        ld      (LASTROW), a    ; pretend the last printed row is 3
        call    CLRBELOW        ; clears rows 4 and 5
        ret

text:   defm    "ROW ?"
