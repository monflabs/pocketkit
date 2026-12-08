; The blinking cursor. CURBLINK (BD39h) toggles bit 4 of 7965h and draws
; one phase at PRTCOL/PRTROW (7920h/7921h): phase on = the cursor glyph
; (character 87h, a full 5x7 block; a small triangle if 779Ah bit 0 is set),
; phase off = the character saved in 79E8h. The ROM calls it from its key
; wait loop; your own loop can call it, e.g. every 0.5 s.
; Note: while 7964h bit 7 is set and the word at 7FFDh is 0, CURBLINK
; instead blinks the whole "ALL RESET" screen; this example clears that bit
; for the duration and restores it.
; @expect mem 0200 7F7F7F7F7F00
; @expect text 1 "   A"
; @expect mem 7920 0301
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR

        ld      a, (7964h)
        push    af
        res     7, a
        ld      (7964h), a

        ld      hl, 0103h       ; row 1, column 3
        ld      (PRTCOL), hl    ; 7920h = column, 7921h = row
        ld      a, 'A'
        ld      (79E8h), a      ; character under the cursor
        ld      hl, 7965h
        res     4, (hl)         ; next phase: cursor on

        call    CURBLINK        ; draw the cursor block
        ld      hl, 0200h
        ld      b, 6
        ld      de, 0103h
        call    LDPSTR          ; copy the cell to 0200h
        call    CURBLINK        ; draw 'A' again

        pop     af
        ld      (7964h), a
        ret
