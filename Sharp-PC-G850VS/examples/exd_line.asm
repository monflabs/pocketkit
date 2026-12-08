; Lines and rectangles with the bank 0Dh primitives (through FARCALL).
; Start point in HL = x, DE = y; end point in GLINEX/GLINEY (7967h/7969h).
; GMODE (777Fh) = 0 reset / 1 set / 2 XOR; GPATTERN (777Dh) = 16-bit dash
; pattern, used from bit 15 down and rotated once per point.
;   0D:FFD3h  line      0D:FFD6h  rectangle      0D:FFD9h  filled rectangle
; Coordinates are signed 16-bit and are clipped to the screen.
; @expect pixel 3 0 1
; @expect pixel 4 0 0
; @expect pixel 8 0 1
; @expect pixel 10 20 1
; @expect pixel 25 10 1
; @expect pixel 25 20 0
; @expect pixel 40 30 1
; @expect pixel 55 20 1
; @expect pixel 65 20 0
; @expect pixel 60 15 0
; @expect pixel 59 20 1
; @expect pixel 100 47 1
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR
        ld      a, 1
        ld      (GMODE), a      ; set

        ; dashed line along the top: 4 on, 4 off
        ld      hl, 0F0F0h
        ld      (GPATTERN), hl
        ld      hl, 143
        ld      (GLINEX), hl
        ld      hl, 0
        ld      (GLINEY), hl
        ld      de, 0
        call    line            ; (0,0)-(143,0)

        ld      hl, 0FFFFh
        ld      (GPATTERN), hl  ; solid from now on

        ; rectangle (10,10)-(40,30)
        ld      hl, 40
        ld      (GLINEX), hl
        ld      hl, 30
        ld      (GLINEY), hl
        ld      hl, 10
        ld      de, 10
        call    box

        ; filled rectangle (50,10)-(80,30), then an XOR hole (60,15)-(70,25)
        ld      hl, 80
        ld      (GLINEX), hl
        ld      hl, 30
        ld      (GLINEY), hl
        ld      hl, 50
        ld      de, 10
        call    boxf
        ld      a, 2
        ld      (GMODE), a
        ld      hl, 70
        ld      (GLINEX), hl
        ld      hl, 25
        ld      (GLINEY), hl
        ld      hl, 60
        ld      de, 15
        call    boxf

        ; a clipped line: from (100,47) to (300,-100), mostly off screen
        ld      a, 1
        ld      (GMODE), a
        ld      hl, 300
        ld      (GLINEX), hl
        ld      hl, -100
        ld      (GLINEY), hl
        ld      hl, 100
        ld      de, 47
        call    line
        ret

line:   FSTUB   V_LINE
box:    FSTUB   V_BOX
boxf:   FSTUB   V_BOXF
