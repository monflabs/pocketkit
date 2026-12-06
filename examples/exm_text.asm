; CLRSCR, PRINTAT and PUTCAT: a small menu screen.
; @expect text 0 "*** MAIN MENU ***"
; @expect text 2 "> 1 START"
; @expect text 3 "  2 QUIT"
; @expect text 5 "0123456789"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        CLRSCR
        PRINTAT 0, 0, "*** MAIN MENU ***"
        PRINTAT 2, 2, "1 START"
        PRINTAT 3, 2, "2 QUIT"
        PUTCAT  2, 0, '>'

        ; row and column must be constants; for computed positions call PUTCHR
        ld      b, 10
        ld      e, 0            ; column
digit:  push    bc
        ld      a, e
        add     a, '0'
        ld      d, 5            ; row 5
        call    PUTCHR          ; keeps DE
        inc     e
        pop     bc
        djnz    digit
        ret
