; GSTMT with the other statement handlers: PSET, PRESET, GCURSOR + GPRINT, PAINT.
; Note: the GPRINT handler sets GMODE = 0, so GINIT again before drawing.
; @expect pixel 10 10 1
; @expect pixel 12 10 0
; @expect pixel 20 10 0
; @expect pixel 20 11 1
; @expect pixel 63 13 1
; @expect pixel 63 14 0
; @expect pixel 63 20 1
; @expect pixel 60 17 1
; @expect pixel 60 16 0
; @expect pixel 110 33 1
; @expect pixel 111 34 0
; @expect pixel 112 40 1
; @expect pixel 90 12 1
; @expect pixel 81 6 1
; @expect pixel 102 12 0
; @expect mem 1F00 000000007100
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        CLRSCR
        GINIT   GM_SET
        GSTMT   V_PSETST, "(10,10)"
        ret     c
        GSTMT   V_PSETST, "(12,10)"
        ret     c
        GSTMT   V_PSETST, "(12,10),X"       ; XOR: clears it again
        ret     c
        GBOX    20, 5, 40, 20
        GSTMT   V_PRESETST, "(20,10)"       ; a gap in the box edge
        ret     c
        GSTMT   V_GCURST, "(60,20)"         ; y = lowest dot of the column
        ret     c
        GSTMT   V_GPRINTST, "16;40;18;253;18;40;16"
        ret     c
        ld      a, (GMODE)
        ld      (1F00h), a                  ; GPRINT left GMODE = 0 (reset)
        ld      hl, (GCURX)
        ld      (1F02h), hl                 ; and GCURX = 0 (no ';' at the end)
        GSTMT   V_GCURST, "(110,40)"
        GSTMT   V_GPRINTST, "255;129;255;"  ; ends with ';'
        ld      hl, (GCURX)
        ld      (1F04h), hl                 ; GCURX = 113: next column
        GINIT   GM_SET                      ; GPRINT left GMODE = 0: set it again
        GBOX    80, 5, 100, 20
        GSTMT   V_PAINTST, "(90,12),6"      ; solid fill
        ld      a, 0
        adc     a, 0
        ld      (1F01h), a                  ; Cy after PAINT
        ret
