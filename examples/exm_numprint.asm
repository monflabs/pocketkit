; Number printing macros: PRINTNUM (X), PRINTINT / PRINTUINT (HL), PRINTHEX8 (A), PRINTHEX16 (HL).
; @expect text 0 "1.414213562"
; @expect text 1 "-12345"
; @expect text 2 "40000"
; @expect text 3 "-25536"
; @expect text 4 "9C40 7F 00"
; @expect text 5 "1.E 20    0 -0.5"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        CLRSCR
        EVALSTR "SQR 2"
        PRINTNUM 0, 0

        ld      hl, -12345
        PRINTINT 1, 0

        ld      hl, 40000
        PRINTUINT 2, 0
        ld      hl, 40000
        PRINTINT 3, 0           ; the same bits read as signed

        ld      hl, 40000
        PRINTHEX16 4, 0         ; 9C40
        ld      a, 7Fh
        PRINTHEX8 4, 5
        xor     a
        PRINTHEX8 4, 8

        EVALSTR "10^20"         ; shown as 1.E 20, like BASIC PRINT
        PRINTNUM 5, 0
        ld      hl, 0
        PRINTUINT 5, 10
        EVALSTR "-1/2"          ; -0.5 (correct only because PRINTNUM clears FMTFLAGS)
        PRINTNUM 5, 12
        ret
