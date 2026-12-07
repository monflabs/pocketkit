; Find program lines and list them as text.
; LINEFIND (BF5Bh): line number in (7F18h) -> HL = IX = (7F3Ah) = address of
;   the line; Cy=1 and (7F34h)=40h if there is no such line, and then
;   (7F3Ah) points at the next higher line (or at the FFh end marker).
; LISTLINE (BD6Fh): detokenise the line at (7F3Ah) into 7C00h as
;   "number:text" followed by 0Dh (no ':' in TEXT mode).
; PREVLINE (BC67h): returns in HL/IX the last line that starts at or before
;   (7F3Ah) - so pass (7F3Ah)-1 to get the previous line.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @expect text 0 "20:PRINT A"
; @expect text 1 "10:A=5"
; @expect text 2 "30:GOTO 10"
; @expect mem 7F34 40
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR                  ; clear the screen

        ld      hl, 20
        ld      (7F18h), hl
        call    LINEFIND                ; line 20
        ret     c
        ld      d, 0
        call    show

        ld      hl, (LINEPTR)           ; the line before it
        dec     hl
        ld      (LINEPTR), hl
        call    PREVLINE
        ld      (LINEPTR), hl
        ld      d, 1
        call    show

        ld      hl, 25
        ld      (7F18h), hl
        call    LINEFIND                ; no line 25: Cy=1, pointer on line 30
        ret     nc
        ld      d, 2
        ; fall into show

; show: LISTLINE the line at (7F3Ah) and print it on row D
show:   push    de
        call    LISTLINE
        pop     de
        ld      hl, LINEBUF
        ld      b, 0
len:    ld      a, (hl)                 ; count characters up to 0Dh
        cp      0Dh
        jr      z, print
        inc     hl
        inc     b
        jr      len
print:  ld      hl, LINEBUF
        ld      e, 0
        jp      PUTSTR
