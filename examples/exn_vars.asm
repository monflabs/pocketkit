; Exchange values with BASIC through the fixed variables A-Z.
; Each fixed variable is 8 bytes: Z at 7800h ... A at 78C8h, so the address
; of variable v is 78C8h - 8*(v-'A'). A number is stored packed; a string
; (A$ shares the 8 bytes with A) is F5h followed by up to 7 characters,
; padded with 00h. Here BASIC has set A=21 before CALLing us; we set
; B = A*2 and C$ = "HI", so BASIC can PRINT B, C$ afterwards.
; @setup w 78C8 0010210000000000
; @expect text 0 "A=21 B=42"
; @expect mem 78C0 0010420000000000
; @expect mem 78B8 F548490000000000
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0
        call    RPTCHR

        ld      a, (VAR_A)      ; a string in A$? (first byte F5h)
        cp      0F5h
        ret     z               ; then do nothing

        ld      hl, VAR_A       ; Y = A
        ld      de, FP_Y
        ld      bc, 8
        ldir
        ld      hl, two         ; X = 2
        call    LOADX
        ld      a, '*'
        ld      (FP_OP), a
        call    FN_CALCOP       ; X = A * 2
        ret     c
        ld      hl, FP_X
        ld      de, VAR_A - 8*('B'-'A')
        ld      bc, 8
        ldir                    ; B = X

        ld      hl, hi          ; C$ = "HI"
        ld      de, VAR_A - 8*('C'-'A')
        ld      bc, 8
        ldir

        ld      hl, txt         ; show both values
        ld      de, 0000h
        ld      b, 7
        call    PUTSTR
        ld      hl, VAR_A
        call    LOADX
        ld      de, 0002h
        call    PRINTX
        ld      hl, VAR_A - 8
        call    LOADX
        ld      de, 0007h
        jp      PRINTX

two:    defb    00h, 00h, 20h, 00h, 00h, 00h, 00h, 00h
hi:     defb    0F5h, 'H', 'I', 0, 0, 0, 0, 0
txt:    defm    "A=   B="

        include "math.inc"
