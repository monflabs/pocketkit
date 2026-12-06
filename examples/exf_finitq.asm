; FINIT on a file that already exists asks "FILE INITIALIZE OK? (Y)" on
; row 4 and waits for a key.  Y resizes the file to the new capacity and
; empties it; any other key returns Cy=0 with the file unchanged (A = key).
; The keys directive below answers the question with Y (key code 07h).
; Here: INIT "X.DAT",4 then INIT "X.DAT",8 -> asked, answered Y.
; @keys 07
; @expect text 4 "FILE INITIALIZE OK? (Y)"
; @expect mem 2019 FC 58202020202020204441 54 0000000000 2A00 000000 0100
; @expect mem 203B 1A
; @expect mem 2043 FF FF FF FF
; @expect reg cy 0
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR
        ld      ix, xname-1
        ld      bc, 4
        call    FINIT                   ; new file, capacity 4
        ret     c
        ld      ix, xname-1
        ld      bc, 8
        jp      FINIT                   ; exists: asks, then capacity 8

xname:  defm    "\"X.DAT\""
        defb    0Dh
