; Show a program line as the line editor does: 01:FF26 (C93Ch).
; In: (LINEPTR 7F3Ah) = the program line; 792Bh/792Ch = column/row where
; the line starts on screen. It lists the line into INBUF with LISTLINE
; (with 796Eh bit 0 set: 22-column continuation rows), puts the cursor at
; the end (7924h, 7925h = end), builds the row table (EDROWTAB C = 22) and
; the cursor row/column (EDCURROW: 7929h column, 792Ah row in the line),
; scrolls if the line would pass row 5, prints it, sets 7923h = its last
; row and blanks the rows below. The PRO-mode editor calls it at 00:B3F5h.
; Program: 10 A=5 / 20 PRINT A / 30 GOTO 10; line 20 shown on row 2.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @expect text 0 "ROW0"
; @expect text 2 "20:PRINT A"
; @expect text 3 ""
; @expect mem 7C00 32 30 3A 50 52 49 4E 54 20 41 0D
; @expect mem 1F00 0A 0A 0A 00 02
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        CLRSCR
        PRINTAT 0, 0, "ROW0"
        PRINTAT 3, 0, "ROW3"            ; will be blanked
        ld      hl, 2023h               ; line 20
        ld      (LINEPTR), hl
        ld      hl, 0200h               ; row 2, column 0
        ld      (792Bh), hl
        FAR     V_EDSHOWAT
        ld      hl, (7924h)
        ld      (1F00h), hl             ; cursor 0Ah, end 0Ah
        ld      hl, (7929h)
        ld      (1F02h), hl             ; column 0Ah, row 0 of the line
        ld      a, (7923h)
        ld      (1F04h), a              ; last row used = 2
        or      a
        ret
