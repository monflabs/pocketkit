; Assign to BASIC variables from text: 02:FF6D (LET statement) and 02:FF22 (ASSIGN).
; LET (02:EC2B): IX = text - 1, e.g. B=2*3,C$="HI" (tokenised if it holds
; keywords); handles several assignments separated by commas; IX ends before
; the terminator. Creates missing variables.
; ASSIGN (02:EC59), LET's second half: IY = value address - 1 as VARADDRP
; leaves it (and 7F33h as VARNAME sets it), IX on the "=" (EVAL starts at
; IX + 1). Evaluates and stores, type-checked (90h on mismatch). For a dynamic
; string variable B = its capacity (16); fixed A$-Z$ get F5h + 7 characters.
; Both run EVAL and SAVEANS (Y, 79A0h and 79C8h change), Cy + ERRCODE on error.
; Here: LET B=2*3,C$="HI" -> B = 6, C$ = F5 "HI"; ASSIGN D=B+1 -> D = 7;
; ASSIGN D="X" -> error 90h.
; @expect mem 78C0 0000600000000000
; @expect mem 78B8 F548490000000000
; @expect mem 78B0 0000700000000000
; @expect mem 1F00 90
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, t1 - 1
        FAR     V_LETST
        ret     c
        ld      ix, t2 - 1
        call    assign
        ret     c
        ld      ix, t3 - 1
        call    assign
        ld      a, (ERRCODE)
        ld      (1F00h), a
        ret

assign: ld      hl, 7F33h
        set     1, (hl)         ; create if missing
        call    VARADDRP        ; IY = value - 1, IX on the name
        ret     c
        inc     ix              ; IX on "="
        FAR     V_ASSIGN
        ret

t1:     defm    "B=2*3,C$=\"HI\""
        defb    0Dh
t2:     defm    "D=B+1"
        defb    0Dh
t3:     defm    "D=\"X\""
        defb    0Dh
