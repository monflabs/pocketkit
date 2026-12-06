; DIM statement handler: 01:FFC4 (DF92h), token 30h.
; IX = argument text - 1, ended by 0Dh: name(n[,m])[*len], several separated
; by commas. Each array is created below VARBOTTOM (79FCh) and zero-filled:
; name, type (80h number array, A0h string array), size word (big-endian,
; = 3 + data), two dimension bytes, element size, then the elements.
; DIM C(3) gives 43 80 00 23 03 00 08 + 4 x 8 zero bytes at 76D9h (as in
; chapter 5). Dimensioning C again: Cy = 1, error 30h, nothing created.
; DIM B$(1,2)*4 gives 42 A0 00 1B 02 01 04 + 6 x 4 zero bytes at 76BAh.
; @expect mem 76D9 43 80 00 23 03 00 08 00 00 00 00 00 00 00 00
; @expect mem 76BA 42 A0 00 1B 02 01 04 00 00 00 00
; @expect mem 1F00 00 D9 76 FF 30 D9 76 00 BA 76
; @expect reg cy 0
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, args-1
        FAR     V_DIMST
        sbc     a, a
        ld      (1F00h), a              ; 00 = no error
        ld      hl, (VARBOTTOM)
        ld      (1F01h), hl             ; 76D9h
        ld      ix, args2-1
        FAR     V_DIMST
        sbc     a, a
        ld      (1F03h), a              ; FFh = Cy
        ld      a, (ERRCODE)
        ld      (1F04h), a              ; 30h
        ld      hl, (VARBOTTOM)
        ld      (1F05h), hl             ; unchanged
        ld      ix, args3-1
        FAR     V_DIMST
        sbc     a, a
        ld      (1F07h), a              ; 00
        ld      hl, (VARBOTTOM)
        ld      (1F08h), hl             ; 76BAh
        or      a
        ret

args:   defm    "C(3)"
        defb    0Dh
args2:  defm    "C(2)"
        defb    0Dh
args3:  defm    "B$(1,2)*4"
        defb    0Dh
