; EDREDRAW (BC61h, far call 01:D7FDh): list the program lines after line (7F3Ah) on rows D+1..5.
; In: (7F3Ah) = address of a BASIC line (its line-number high byte), D = screen row of
; that line. Each following line is detokenised (line number, a space - none in TEXT
; mode, 7902h bit 3 - then the text) and printed on the next row until row 5; after
; the last line the remaining rows are blanked. Row D itself is not touched.
; The PRO-mode editor uses it to fill the screen below the line being edited.
; Destroys AF, BC, DE, HL, IX, IY; 7C00h/7D00h buffers.
; Here: 10 A=5 / 20 PRINT A / 30 GOTO 10, (7F3Ah) = line 10, D = 0.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @expect text 0 "ROW0"
; @expect text 1 "20 PRINT A"
; @expect text 2 "30 GOTO 10"
; @expect text 3 ""
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, 'X'                  ; rows 1-5 full of X first
        ld      b, 120
        ld      de, 0100h
        call    RPTCHR
        PRINTAT 0, 0, "ROW0"
        ld      hl, (BASSTART)
        inc     hl                      ; line 10
        ld      (7F3Ah), hl
        ld      d, 0                    ; it is on row 0
        call    EDREDRAW
        ret
