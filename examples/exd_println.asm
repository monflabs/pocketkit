; Print lines one under the other like BASIC PRINT does.
; NEXTROW (BE4Ah) returns in D the row after LASTROW (7923h); when that would
; be row 6 it scrolls the screen up (SCROLL, BFEBh) and returns D = 5.
; After printing, store the last position in LASTCOL/LASTROW (7922h/7923h)
; so the next NEXTROW call continues below. LASTROW = FFh means "no line
; yet", so the first line goes to row 0 (CLS sets it that way).
; Each scroll moves the LCD start line, so LCDTOP (790Dh) counts 2 here.
; @expect text 0 "LINE 3"
; @expect text 5 "LINE 8"
; @expect mem 7922 0505
; @expect mem 790D 02
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR          ; clear the screen
        ld      a, 0FFh
        ld      (LASTROW), a    ; like CLS: next line is row 0

        ld      c, '1'
loop:   ld      a, c
        ld      (text + 5), a   ; "LINE n"
        push    bc
        ld      hl, text
        ld      b, 6
        call    println
        pop     bc
        inc     c
        ld      a, c
        cp      '9'
        jr      nz, loop
        ret

; println: print B characters from HL at the start of a new line.
println:
        push    hl
        push    bc
        call    NEXTROW         ; D = next row (scrolls if needed)
        pop     bc
        pop     hl
        ld      e, 0
        call    PUTSTR
        ld      (LASTCOL), de   ; 7922h = column, 7923h = row
        ret

text:   defm    "LINE ?"
