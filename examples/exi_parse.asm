; Interpreter parsing helpers: NUMLIT (BE4Dh, number literal), FTOLINE (BF7Fh),
; PARSELNUM (BF6Dh), EVALVAR (BF01h), NEXTSTMT (BE80h), FSTKLVL (BEF5h).
; NUMLIT = the number-literal parser of STR2NUM without clearing 7F33h bit 1:
;   with bit 1 set it reads digits only (a line number): "12.5" -> 12.
; FTOLINE: X -> line number 1..65279 in DE/7F18h; 0 -> Cy, error 33h.
; PARSELNUM: A = first character, IX ON it: digits -> X; 1Fh hi lo -> (7F18h).
; EVALVAR: IX ON the first letter of a variable -> X = its value (a missing
;   dynamic variable reads as 0); 7F37h bits 1 and 5 must be clear.
; NEXTSTMT: IX = byte before the scan, DE = where to store the pointer to
;   the next statement: the ':' itself, or the length byte of the next line.
; FSTKLVL: B = (79F5h), Z = 1 when the evaluator stack is empty (10h).
; @setup w 78C0 0000700000000000
; @expect mem 1F00 00101200 0C00 33 1E00 00007000 7C01 10
        include "g850.inc"
        include "g850mac.inc"

        org     0100h
        ld      a, 02h
        ld      (VFLAGS), a
        ld      ix, t125 - 1
        call    NUMLIT           ; "12.5" as a line number: X = 12
        ld      hl, REG_X
        ld      de, 1F00h
        ld      bc, 4
        ldir

        call    FTOLINE         ; DE = 12
        ld      (1F04h), de
        LDX     zero
        call    FTOLINE         ; line 0: Cy, 33h
        ld      a, (ERRCODE)
        ld      (1F06h), a

        ld      ix, tok         ; IX ON the 1Fh token
        ld      a, (ix+0)
        call    PARSELNUM       ; (7F18h) = 30
        ld      hl, (REG_Y)
        ld      (1F07h), hl

        xor     a
        ld      (EVSTATE), a
        ld      ix, tvar        ; IX ON "B"
        call    EVALVAR         ; X = B = 7
        ld      hl, REG_X
        ld      de, 1F09h
        ld      bc, 4
        ldir

        ld      ix, tcolon - 1
        ld      de, 1F0Dh
        call    NEXTSTMT        ; (1F0Dh) = address of ':'

        ld      a, 10h
        ld      (EVALSP), a     ; empty evaluator stack
        call    FSTKLVL         ; B = 10h, Z = 1
        ld      a, b
        ld      (1F0Fh), a
        ret

t125:   defm    "12.5"
        defb    0Dh
tok:    defb    1Fh, 00h, 1Eh, 0Dh
tvar:   defm    "B+1"
        defb    0Dh
tcolon: defm    ":A"
        defb    0Dh
zero:   defs    8
