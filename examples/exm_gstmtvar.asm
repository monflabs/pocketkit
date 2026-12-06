; GSTMT arguments are evaluated like BASIC: here the radius comes from variable R (= 3).
; @setup w 7840 0000300000000000
; @expect pixel 30 18 1
; @expect pixel 30 30 0
; @expect reg cy 0
        include "g850.inc"
        include "g850mac.inc"
        org     0100h
        CLRSCR
        GINIT   GM_SET
        GSTMT   V_CIRCLE, "(30,30),R*4"     ; radius 12
        ret
