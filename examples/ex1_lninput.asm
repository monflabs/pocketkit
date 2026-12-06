; LNINPUT statement handler: 01:FF0E (CE7Dh), token 63h; and INPUT #.
; LNINPUT = INPUT (01:FFDC) with 7777h = 0Fh. Only the file form works:
; LNINPUT #n, var$ (n = 1 COM, 2/3 RAM files) reads a whole line, commas
; included; without # it gives error 10h. INPUT #n, a$, b$ (01:FFDC, the
; same file code 01:F2DFh) splits the line at commas. IX = argument - 1.
; File DATA.DAT holds "HI, YO" CR LF "AB,CD" CR LF.
; LNINPUT #3,A$ -> A$ = "HI, YO"; INPUT #3,B$,C$ -> "AB", "CD".
; Fixed string variables: F5h then up to 7 characters (A$ 78C8h, B$ 78C0h,
; C$ 78B8h).
; @expect mem 1F00 10 00 00
; @expect mem 78C8 F5 48 49 2C 20 59 4F
; @expect mem 78C0 F5 41 42 00
; @expect mem 78B8 F5 43 44 00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, nofile-1            ; LNINPUT A$ (no #): error 10h
        FAR     V_LNINPUTST
        ld      a, (ERRCODE)
        ld      (1F00h), a
        ld      ix, init-1
        ld      bc, 16
        call    FINIT
        ret     c
        ld      ix, open1-1
        FAR     V_OPENST
        ret     c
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
close:  ld      ix, close1-1
        FAR     V_CLOSEST
        ld      ix, open2-1
        FAR     V_OPENST
        ret     c
        ld      ix, args-1
        FAR     V_LNINPUTST
        sbc     a, a
        ld      (1F01h), a
        ld      ix, args2-1
        FAR     V_INPUTST
        sbc     a, a
        ld      (1F02h), a
        ld      ix, close1-1
        FAR     V_CLOSEST
        or      a
        ret

nofile: defm    "A$"
        defb    0Dh
args:   defm    "#3,A$"
        defb    0Dh
args2:  defm    "#3,B$,C$"
        defb    0Dh
init:   defm    "\"DATA.DAT\""
        defb    0Dh
open1:  defm    "\"E:DATA.DAT\""
        defb    0FEh, 57h, 0FEh, 71h, 0FEh, 73h
        defm    "#2"
        defb    0Dh
open2:  defm    "\"E:DATA.DAT\""
        defb    0FEh, 57h, 0FEh, 61h, 0FEh, 73h
        defm    "#3"
        defb    0Dh
close1: defb    0Dh
text:   defm    "HI, YO", 0Dh, 0Ah, "AB,CD", 0Dh, 0Ah, 0
