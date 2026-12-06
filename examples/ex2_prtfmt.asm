; PRTVAL with a caller-supplied format: 02:FF16 (PRTVALF, 02:EF47).
; PRTVAL (BF85) copies the USING bytes 79F8h-79FBh into 7F0Eh-7F0Fh and
; 7F3Ch-7F3Dh and then runs the code at 02:EF47; this vector enters after the
; copy, so the format comes from 7F0Eh (flags: 08h exponent, 20h comma),
; 7F0Fh (number of # before the point), 7F3Ch (decimals + 1, 0 = free format),
; 7F3Dh, and the USING setting is left alone. Output: 25 characters at 7A80h,
; decimal point at 7A8Bh. Like PRTVAL it uses the sticky exponent flag
; (79DFh bit 0: clear it first). Pitfall: on exit IX = the old (7F38h) and
; (7F38h) = the end of the text (the entry swap is skipped): save IX.
; Here: 12345 free format -> "12345.000000000"; pi with 3 # and 2 decimals
; -> "  3.14" (truncated); pi with the exponent flag -> "3.14E 00".
; @expect mem 1F00 3132333435 2E 303030303030303030
; @expect mem 1F20 202033 2E3134
; @expect mem 1F30 33 2E 31 34 45 20 30 30
; @expect mem 1F40 BB 0D
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      hl, FMTFLAGS
        res     0, (hl)
        res     1, (hl)
        ld      hl, 0DBBh       ; to show the IX pitfall
        ld      (7F38h), hl
        ld      ix, 1234h
        ld      hl, 0000h       ; free format
        ld      de, 0000h
        ld      bc, n12345
        call    fmt
        ld      (1F40h), ix     ; IX = 0DBBh, the old (7F38h)
        ld      hl, 7A86h
        ld      de, 1F00h
        ld      bc, 15
        ldir
        ld      hl, 0300h       ; 7F0Eh = 00 (flags), 7F0Fh = 3 (#)
        ld      de, 0003h       ; 7F3Ch = 3 (2 decimals)
        ld      bc, npi
        call    fmt
        ld      hl, 7A8Bh - 3
        ld      de, 1F20h
        ld      bc, 6
        ldir
        ld      hl, 0308h       ; exponent format
        ld      de, 0003h
        ld      bc, npi
        call    fmt
        ld      hl, 7A8Bh - 1
        ld      de, 1F30h
        ld      bc, 8
        ldir
        ret

; fmt: X = 8 bytes at BC, (7F0Eh) = HL, (7F3Ch) = DE, run PRTVALF
fmt:    ld      (7F0Eh), hl
        ld      (7F3Ch), de
        ld      h, b
        ld      l, c
        ld      de, REG_X
        ld      bc, 8
        ldir
        FAR     V_PRTVALF
        ret

n12345: defb    00h, 40h, 12h, 34h, 50h, 00h, 00h, 00h
npi:    defb    00h, 00h, 31h, 41h, 59h, 26h, 53h, 59h
