; EVALSTR, LDX and STX: evaluate expressions, handle an error, store into BASIC variable B.
; @setup w 78C8 0000500000000000
; @expect text 0 "26"
; @expect text 1 "A7"
; @expect text 2 "ERROR 21"
; @expect mem 78C0 0010260000000000
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        CLRSCR
        EVALSTR "A*A+1"         ; A = 5 (set by BASIC) -> X = 26
        ret     c
        STX     VAR_A - 8       ; B = 26: BASIC sees it as variable B
        ld      de, 0000h
        call    PRINTX          ; row 0 (math.inc)

        EVALSTR "CHR$ 65+STR$ 7"
        ret     c               ; X is a string descriptor now
        ld      de, 0100h
        call    PRINTS          ; row 1: "A7"

        EVALSTR "1/0"
        jr      nc, done        ; no error?
        ld      hl, err
        ld      de, 0200h
        ld      b, 6
        call    PUTSTR          ; row 2: "ERROR "
        ld      a, (ERRCODE)    ; 21h: division by zero (BCD)
        call    hex2            ; print the two BCD digits
done:   LDX     VAR_A - 8       ; reload B into X (unchanged by the error)
        ret

hex2:   push    af
        rrca
        rrca
        rrca
        rrca
        and     0Fh
        add     a, '0'
        PUTCAT  2, 6, a
        pop     af
        and     0Fh
        add     a, '0'
        PUTCAT  2, 7, a
        ret
err:    defm    "ERROR "

        include "math.inc"
