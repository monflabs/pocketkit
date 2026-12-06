; PUTCHR (BE62h) and PUTCHRS (BE5Fh): one character at a text position.
; A = character, D = row (0-5), E = column (0-23). DE is kept, so the
; column can simply be incremented. PUTCHR shows codes below 20h as a
; blank; PUTCHRS draws the symbol glyphs for codes 10h-1Fh instead.
; Each cell is 6 pixel columns: 5 font columns and one blank column.
; @expect text 0 "PUTCHR"
; @expect text 1 "A B"
; @expect text 2 "A¤B"
; @expect pixel 8 11 0
; @expect pixel 8 19 1
; @expect pixel 11 19 0
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR          ; clear the screen

        ld      hl, title
        ld      de, 0000h       ; row 0, column 0
next:   ld      a, (hl)
        or      a
        jr      z, done
        push    hl
        call    PUTCHR          ; DE is preserved
        pop     hl
        inc     hl
        inc     e
        jr      next
done:
        ; code 10h: PUTCHR shows a blank, PUTCHRS shows a symbol (a filled block)
        ld      de, 0100h
        ld      a, 'A'
        call    PUTCHR
        inc     e
        ld      a, 10h
        call    PUTCHR          ; blank
        inc     e
        ld      a, 'B'
        call    PUTCHR

        ld      de, 0200h
        ld      a, 'A'
        call    PUTCHRS         ; PUTCHRS prints normal characters too
        inc     e
        ld      a, 10h
        call    PUTCHRS         ; symbol glyph
        inc     e
        ld      a, 'B'
        call    PUTCHRS
        ret

title:  defm    "PUTCHR"
        defb    0
