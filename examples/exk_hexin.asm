; AOUT (BD09h) / HLOUT (BD0Fh): edit a hex value, monitor style.
; They clear the screen, show "A=xx" / "HL=xxxx" on row 0 and let the
; user type. RETURN alone keeps the old value; typing starts a new value
; (2 or 4 hex digits; further digits replace the last one).
; BC, DE, IX, IY are kept (and HL by AOUT).
; Keys: RETURN (A stays 12h); then B E RETURN for HL -> 00BEh.
; @keys 28 15 04 28
; @expect mem 0200 12
; @expect reg hl BE
; @expect reg de 2222
; @expect text 0 "HL=BE"
        include "g850.inc"
        org     0100h
        ld      de, 2222h
        ld      a, 12h
        call    AOUT            ; A = edited value
        ld      (0200h), a
        ld      hl, 1234h
        call    HLOUT           ; HL = edited value
        ret
