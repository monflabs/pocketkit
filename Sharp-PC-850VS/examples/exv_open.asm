; OPEN and CLOSE statement handlers (01:FF46, 01:FF49) called from machine code.
; Like the graphics statement handlers (chapter 3.9): IX = argument text - 1,
; ended by 0Dh. FOR, INPUT/OUTPUT/APPEND and AS must be tokens (FEh xx).
; OPEN "E:name" only opens an existing DAT file (it ends in FOPEN), so FINIT
; creates it first. Writes HELLO through FPUTC #2, CLOSE #2 writes the 1Ah
; mark, then a second OPEN of a missing file gives error 94h.
; @expect mem 203B 48 45 4C 4C 4F 1A
; @expect mem 78E5 00
; @expect mem 1F00 00 00 94
; @expect reg cy 0
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, init-1              ; INIT "DATA.DAT",16
        ld      bc, 16
        call    FINIT
        ret     c
        ld      ix, open1-1             ; OPEN "E:DATA.DAT" FOR OUTPUT AS #2
        FAR     V_OPENST
        sbc     a, a
        ld      (1F00h), a              ; 00 = no error
        ret     nz
        ld      hl, text
loop:   ld      a, (hl)
        or      a
        jr      z, close
        push    hl
        ld      b, 2
        call    FPUTC
        pop     hl
        ret     c
        inc     hl
        jr      loop
close:  ld      ix, close1-1            ; CLOSE #2
        FAR     V_CLOSEST
        sbc     a, a
        ld      (1F01h), a
        ld      ix, open2-1             ; OPEN "E:NONE.DAT" FOR INPUT AS #3
        FAR     V_OPENST
        ld      a, (ERRCODE)
        ld      (1F02h), a              ; 94h file not found
        or      a                       ; clear Cy for the harness
        ret

init:   defm    "\"DATA.DAT\""
        defb    0Dh
open1:  defm    "\"E:DATA.DAT\""
        defb    0FEh, 57h, 0FEh, 71h, 0FEh, 73h  ; FOR OUTPUT AS
        defm    "#2"
        defb    0Dh
close1: defm    "#2"
        defb    0Dh
open2:  defm    "\"E:NONE.DAT\""
        defb    0FEh, 57h, 0FEh, 61h, 0FEh, 73h  ; FOR INPUT AS
        defm    "#3"
        defb    0Dh
text:   defm    "HELLO", 0
