; Direct LCD access through ports 40h (command) and 41h (data).
; The controller has 8 pages of 8 dot rows; the screen shows 6 of them,
; starting at page LCDTOP (790Dh). SCROLL moves LCDTOP, so screen row R is
; page (LCDTOP + R) AND 7. Commands: B0h+page, 10h+(x>>4), 00h+(x AND 0Fh).
; Each data byte written to 41h is one 8-dot column (bit 0 at the top);
; the column advances by one after every write. Wait while bit 7 of
; IN 40h (busy) is set before each access.
; Here the screen is scrolled twice first, so LCDTOP = 2.
; @expect mem 790D 02
; @expect pixel 7 16 0
; @expect pixel 8 16 1
; @expect pixel 15 23 1
; @expect pixel 16 23 0
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR
        call    SCROLL
        call    SCROLL          ; LCDTOP is now 2

        ld      a, (LCDTOP)
        add     a, 2            ; screen row 2
        and     07h
        or      0B0h            ; set page
        call    lcdcmd
        ld      a, 10h + (8 >> 4)
        call    lcdcmd          ; column high nibble
        ld      a, 8 & 0Fh
        call    lcdcmd          ; column low nibble
        ld      b, 8
fill:   call    lcdwait
        ld      a, 0FFh
        out     (41h), a        ; 8 dots, then x + 1
        djnz    fill
        ret

lcdcmd: push    af
        call    lcdwait
        pop     af
        out     (40h), a
        ret

lcdwait:
        in      a, (40h)
        and     80h
        jr      nz, lcdwait
        ret
