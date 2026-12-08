; CLSPROMPT (BFE2h) puts the screen back in BASIC's "ready" state: it clears
; the screen, fills the input buffer 7C00h-7CFFh with 0Dh, resets the editor
; variables, sets LASTROW (7923h) = 0, PRTCOL/PRTROW (7920h/7921h) = 0 and
; prints the '>' prompt at row 0. Anything you kept in 7C00h is lost.
; @expect text 0 ">"
; @expect text 2 ""
; @expect mem 7C00 0D0D0D
; @expect mem 7CFF 0D
; @expect mem 7920 00000000
        include "g850.inc"
        org     0100h

        ld      hl, text        ; something on the screen and in 7C00h
        ld      b, 9
        ld      de, 0200h
        call    PUTSTR
        ld      hl, text
        ld      de, INBUF
        ld      bc, 3
        ldir
        ld      hl, 0302h
        ld      (PRTCOL), hl
        call    CLSPROMPT
        ret

text:   defm    "OLD TEXT!"
