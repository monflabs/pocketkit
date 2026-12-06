; PAINT: fill the area around a point with a pattern (bank 0Dh).
; 0D:FFC7h: HL = x, DE = y, A = pattern 1-6 (the statement handler
; 0D:FFCDh checks this range; this entry does not). The fill stops at set
; pixels. Patterns (8x8 tiles, aligned to the screen): 1 horizontal lines,
; 2 vertical lines, 3 and 4 diagonals, 5 checkerboard, 6 solid.
; A start point off the screen does nothing. Needs 1440 free bytes after
; the BASIC program (error 'out of memory' otherwise); IX is decremented.
; @expect pixel 20 20 1
; @expect pixel 39 29 1
; @expect pixel 45 20 0
; @expect pixel 10 4 0
; @expect reg cy 0
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR

        ld      hl, 0FFFFh
        ld      (GPATTERN), hl
        ld      a, 1
        ld      (GMODE), a
        ld      hl, 40
        ld      (GLINEX), hl
        ld      hl, 30
        ld      (GLINEY), hl
        ld      hl, 10
        ld      de, 5
        call    box             ; outline (10,5)-(40,30)

        ld      hl, 20          ; a point inside
        ld      de, 20
        ld      a, 6            ; solid
        call    paint
        ret

box:    FSTUB   V_BOX
paint:  FSTUB   V_PAINT
