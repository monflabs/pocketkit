; PUTWRAP (BE6Bh), the line editor's "print a range of the buffer" helper.
; HL = first character, (7F13h) = offset in HL's 256-byte page of the LAST
; character, DE = start position. It wraps at column 24 and never scrolls.
; With 796Eh bit 0 set, every continuation row starts with two spaces (the
; indent the editor uses for program lines). DE, LASTCOL/LASTROW (7922h)
; and HL end on the last character printed.
; Here the same 30 characters are printed twice from column 10: plain on
; rows 0-1, indented on rows 3-4.
; @expect text 0 "          ABCDEFGHIJKLMN"
; @expect text 1 "OPQRSTUVWXYZ0123"
; @expect text 3 "          ABCDEFGHIJKLMN"
; @expect text 4 "  OPQRSTUVWXYZ0123"
; @expect mem 7922 1104
; @expect reg hl 021D
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR

        ld      hl, text        ; copy the text to 0200h: it must not cross a page
        ld      de, 0200h
        ld      bc, 30
        ldir

        ld      a, 1Dh          ; offset (in page 02h) of the last character
        ld      (7F13h), a
        ld      hl, 796Eh
        res     0, (hl)         ; no indent
        ld      hl, 0200h
        ld      de, 000Ah       ; row 0, column 10
        call    PUTWRAP

        ld      hl, 796Eh
        set     0, (hl)         ; indent continuation rows by 2
        ld      hl, 0200h
        ld      de, 030Ah       ; row 3, column 10
        call    PUTWRAP         ; ends at row 4, column 17
        ld      a, 0
        ld      (796Eh), a
        ret

text:   defm    "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123"
