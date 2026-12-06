; REGOUT (BD03h, also RST 30h): show all registers and wait for a key.
; A one-byte debugging breakpoint. All registers are preserved.
; Screen: PC (the return address), SP, IX, IY and A F, B C, D E, H L.
; @keys 28
; @expect text 0 "PC=0113  AF=12 00"
; @expect text 1 "SP=7FF2  BC=34 56"
; @expect text 2 "IX=1111  DE=78 9A"
; @expect text 3 "IY=2222  HL=BC DE"
; @expect reg hl BCDE
; @expect reg ix 1111
        include "g850.inc"
        org     0100h
        ld      a, 12h
        ld      bc, 3456h
        ld      de, 789Ah
        ld      hl, 0BCDEh
        ld      ix, 1111h
        ld      iy, 2222h
        rst     30h             ; same as CALL REGOUT
        ret
