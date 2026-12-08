; Find an element of a BASIC array with ARRADDR (BEEFh).
; The snapshot holds DIM M(1,2) with M(i,j) = 10*i + j, as BASIC stores it:
; the entry at 76C9h ("M", 80h = array, length 0033h, last dimension 2,
; first dimension 1, element size 8), then the six elements row by row
; (the last index varies fastest). (79FCh) = 76C9h, the lowest entry.
; In:  7F0Ah/7F0Bh = name ("M", 00h + 80h); 7F33h = 0;
;      79D0h = the LAST index (j of M(i,j)), 79D1h = the FIRST index (i).
;      For a 1-D array C(i), i goes in 79D0h and 79D1h = 0.
; Out: IX = IY = element address - 1, A = element size (8), Cy = 0.
; Err: Cy = 1, 7F34h = 32h index past the DIM, 31h array not DIMed.
; @setup w 79FC C976
; @setup w 76C9 4D80003302010800000000000000000000100000000000000020000000000000
; @setup w 76E8 001010000000000000101100000000000010120000000000
; @expect text 0 "M(1,2)=12"
; @expect text 1 "M(0,1)=1"
; @expect text 2 "M(2,0): ERR 32"
; @expect text 3 "N(0,0): ERR 31"
; @expect mem 0F00 08D7
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0
        call    RPTCHR

        ld      a, 'M'          ; M(1,2)
        ld      bc, 0102h       ; B = first index i, C = last index j
        call    elem
        ret     c
        ld      (0F00h), a      ; element size
        ld      hl, tm12
        ld      d, 0
        call    show

        ld      a, 'M'          ; M(0,1)
        ld      bc, 0001h
        call    elem
        ret     c
        ld      (0F01h), iy     ; low byte: D7h (76D7h = element 1 - 1)
        ld      hl, tm01
        ld      d, 1
        call    show

        ld      a, 'M'          ; M(2,0): i = 2 > 1
        ld      bc, 0200h
        call    elem
        ld      hl, tm20
        ld      d, 2
        call    error
        ld      a, (ERRCODE)    ; BCD error number: print it as 2 hex digits
        PRINTHEX8 2, 12

        ld      a, 'N'          ; N(0,0): no DIM N
        ld      bc, 0000h
        call    elem
        ld      hl, tn00
        ld      d, 3
        call    error
        ld      a, (ERRCODE)
        PRINTHEX8 3, 12
        ret

; elem: A = array letter, B = first index, C = last index -> ARRADDR
elem:   ld      (VNAME), a
        ld      a, 80h          ; one-letter name: 00h + 80h (array)
        ld      (VNAME + 1), a
        xor     a
        ld      (VFLAGS), a
        ld      (ARRIDX), bc    ; C -> 79D0h (last index), B -> 79D1h (first)
        jp      ARRADDR

; show: print the 7-character label at HL on row D, then the element at IY+1
show:   push    de
        push    iy
        ld      e, 0
        ld      b, 7
        call    PUTSTR
        pop     hl
        inc     hl
        call    LOADX
        pop     de
        ld      e, 7
        jp      PRINTX

; error: print the label at HL on row D, then "ERR"
error:  push    de
        ld      e, 0
        ld      b, 7
        call    PUTSTR
        ld      hl, terr
        pop     de
        push    de
        ld      e, 8
        ld      b, 3
        call    PUTSTR
        pop     de
        ret

tm12:   defm    "M(1,2)="
tm01:   defm    "M(0,1)="
tm20:   defm    "M(2,0):"
tn00:   defm    "N(0,0):"
terr:   defm    "ERR"

        include "math.inc"
