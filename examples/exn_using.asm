; Format numbers like PRINT USING "#####.##".
; The USING format lives in 79F8h-79FAh: 79F8h flags (08h = "^" exponent,
; 20h = "," comma), 79F9h = number of integer digits, 79FAh = decimals + 1
; (the point counts; 0 means "no USING"). PRTVAL (BF85h) then writes X as
; text into 7A80h-7A98h with the decimal point always at 7A8Bh, rounded to
; the format. The sign uses one of the integer places, so "#####.##" holds
; -9999.99..99999.99; a value that does not fit leaves the field blank (BASIC
; reports error 70 instead). PRTVAL truncates: call FN_MDF (MDF, 13:FF85h)
; first to round like PRINT USING. The field is 7A86h..7A8Dh (5 + 1 + 2).
; Clear 79FAh afterwards, or later PRTVAL/MDF calls will keep the format.
; @expect text 0 "    3.14"
; @expect text 1 "   -2.68"
; @expect text 2 " 1234.50"
; @expect mem 79F8 000000
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0
        call    RPTCHR

        ld      hl, fmt         ; USING "#####.##"
        ld      de, USING_FLG
        ld      bc, 3
        ldir

        ld      hl, v1
        ld      de, 0000h
        call    show
        ld      hl, v2
        ld      de, 0100h
        call    show
        ld      hl, v3
        ld      de, 0200h
        call    show

        xor     a               ; back to "no USING"
        ld      (USING_FLG), a
        ld      (USING_INT), a
        ld      (USING_DEC), a
        ret

; show: HL = packed number, DE = row/column
show:   push    de
        ld      de, FP_X
        ld      bc, 8
        ldir
        call    FN_MDF          ; round to 2 decimals (MDF)
        call    PRTVAL          ; text at 7A80h, point at 7A8Bh
        pop     de
        ld      hl, 7A8Bh - 5   ; 5 integer places before the point
        ld      b, 8
        jp      PUTSTR

fmt:    defb    00h, 5, 3       ; flags, integer digits, decimals + 1
v1:     defb    00h, 00h, 31h, 41h, 59h, 00h, 00h, 00h    ; 3.14159
v2:     defb    00h, 08h, 26h, 75h, 00h, 00h, 00h, 00h    ; -2.675
v3:     defb    00h, 30h, 12h, 34h, 50h, 00h, 00h, 00h    ; 1234.5

        include "math.inc"
