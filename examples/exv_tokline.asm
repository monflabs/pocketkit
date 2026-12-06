; Tokenise the text of a program line: 01:FF34 (the entry used after a line number).
; Same inputs and output as TOKENIZE (BEE3h = 01:D8FB): IX = source - 1 (ends
; with 0Dh), IY = output - 1 (output must not cross a page). BASIC calls it for
; the text after the line number of "10 PRINT ...". The only difference: it sets
; 79F1h = 0 instead of the output start (79F1h decides when 79DAh bit 5 is
; cleared at the end). Leading spaces are kept, GOTO 10 + end -> 1F 00 0A.
; The same text through TOKENIZE gives the same bytes.
; @expect mem 7D00 20 FE 60 22 48 49 22 3A FE 2B 1F 00 0A 0D
; @expect mem 7E80 20 FE 60 22 48 49 22 3A FE 2B 1F 00 0A 0D
; @expect mem 1F00 0D 7D 8D 7E
; @expect reg cy 0
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, src-1
        ld      iy, TOKBUF-1
        FAR     V_TOKLINE
        ld      (1F00h), iy
        ld      ix, src-1               ; the same text through TOKENIZE
        ld      iy, 7E7Fh
        call    TOKENIZE
        ld      (1F02h), iy
        ret

src:    defm    " PRINT \"HI\":GOTO 10"
        defb    0Dh
