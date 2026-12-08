; Graphics macros: frame, diagonal, filled and XOR boxes, PAINT, points, CIRCLE and LINE statements.
; @expect pixel 0 0 1
; @expect pixel 143 47 1
; @expect pixel 1 1 0
; @expect pixel 49 1 1
; @expect pixel 65 8 1
; @expect pixel 75 13 0
; @expect pixel 85 13 1
; @expect pixel 85 19 1
; @expect pixel 102 8 1
; @expect pixel 101 8 0
; @expect pixel 101 7 1
; @expect pixel 140 3 1
; @expect pixel 141 3 0
; @expect pixel 30 18 1
; @expect pixel 30 30 0
; @expect pixel 60 40 1
; @expect pixel 64 40 0
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        CLRSCR
        GINIT   GM_SET          ; draw, solid pattern
        GBOX    0, 0, 143, 47   ; frame round the screen
        GLINE   0, 47, 50, 0    ; diagonal
        GBOXF   60, 6, 80, 16   ; filled box
        GINIT   GM_XOR
        GBOXF   70, 11, 90, 21  ; XOR: the overlap 70-80 x 11-16 is cleared
        GINIT   GM_SET
        GBOX    100, 6, 130, 26
        GPAINT  115, 16, 5      ; checkerboard inside the box
        ret     c               ; Cy = 1: not enough free memory
        GPSET   140, 3
        GPSET   142, 3
        GSTMT   V_CIRCLE, "(30,30),12"
        ret     c
        GSTMT   V_LINEST, "(60,40)-(130,40),&HF0F0"
        ret
