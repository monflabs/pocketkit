; Single-argument functions from the bank-13 vector table: X = f(X).
; The hyperbolic family shares one vector (FN_HYP, 13:FF6Ah); the BASIC token
; in 7F0Ah selects the function: 8Ah HSN, 8Bh HCS, 8Ch HTN, 8Dh AHS, 8Eh AHC,
; 8Fh AHT. Bank-02 functions (ABS, SGN, INT, ...) are called the same way.
; @expect text 0 "HSN 1  =1.175201194"
; @expect text 1 "FACT 10=3628800"
; @expect text 2 "CUR -27=-3"
; @expect text 3 "LOG 1E3=3"
; @expect text 4 "INT-2.5=-3"
; @expect text 5 "SGN -7 =-1"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0
        call    RPTCHR

        ld      a, 8Ah          ; HSN = sinh
        ld      (FP_HYP), a
        ld      ix, table
        ld      d, 0            ; row
loop:   ld      a, (ix+0)
        or      a
        ret     z               ; end of table
        push    de
        ld      e, 0            ; label (8 chars)
        push    ix
        pop     hl
        inc     hl
        ld      b, 8
        call    PUTSTR
        ld      de, 9           ; argument after the label
        add     ix, de
        push    ix
        pop     hl
        ld      de, FP_X
        ld      bc, 8
        ldir                    ; X = argument
        ld      l, (ix+8)       ; HL = function stub
        ld      h, (ix+9)
        call    callhl
        pop     de
        push    de
        push    ix              ; PRINTX destroys IX
        ld      e, 8
        call    nc, PRINTX      ; print result (skip on error)
        pop     ix
        pop     de
        inc     d               ; next row
        ld      bc, 10
        add     ix, bc
        jr      loop

callhl: jp      (hl)

; entry: 1 (non-zero), label 8 chars, argument 8 bytes, stub address
table:  defb    1
        defm    "HSN 1  ="
        defb    00h, 00h, 10h, 00h, 00h, 00h, 00h, 00h
        defw    FN_HYP
        defb    1
        defm    "FACT 10="
        defb    00h, 10h, 10h, 00h, 00h, 00h, 00h, 00h
        defw    FN_FACT
        defb    1
        defm    "CUR -27="
        defb    00h, 18h, 27h, 00h, 00h, 00h, 00h, 00h
        defw    FN_CUR
        defb    1
        defm    "LOG 1E3="
        defb    00h, 30h, 10h, 00h, 00h, 00h, 00h, 00h
        defw    FN_LOG
        defb    1
        defm    "INT-2.5="
        defb    00h, 08h, 25h, 00h, 00h, 00h, 00h, 00h
        defw    FINT
        defb    1
        defm    "SGN -7 ="
        defb    00h, 08h, 70h, 00h, 00h, 00h, 00h, 00h
        defw    FN_SGN
        defb    0

        include "math.inc"
