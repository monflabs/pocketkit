; BFN / BFNN / FNARG / FNBEGIN / LDXSTR: call BASIC functions by token.
; SQR 2; LEN "HELLO"; MID$("HELLO",2,3); NCR(5,2); 7 MOD 3; CHR$ 65; POL(3,4);
; then LEN of a number -> Cy=1, A=90h (type); PI through BFN -> 10h (APPLYOP
; has no entry for functions without argument); EVALSTR "PI" instead = 3.141592654.
; 1F00 SQR 2 (packed)  1F08 LEN  1F10 NCR  1F18 MOD  1F20 error A
; Screen: row 0 SQR 2 as PRINT shows it, row 1 MID$ and CHR$ results.
; @expect mem 1F00 0000141421356237
; @expect mem 1F28 0000500000000000
; @expect mem 1F30 0000314159265400
; @expect text 2 "3.141592654"
; @expect mem 1F08 0000500000000000 0010100000000000 0000100000000000 90 10
; @expect text 0 "1.414213562"
; @expect text 1 "ELL A"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        CLRSCR
        FNBEGIN
        LDX     two
        BFN     TK_SQR          ; X = SQR 2
        STX     1F00h
        PRINTNUM 0, 0

        FNBEGIN
        ld      hl, hello
        ld      a, 5
        LDXSTR                  ; X = "HELLO"
        BFN     TK_LEN          ; X = 5
        STX     1F08h

        FNBEGIN
        ld      hl, hello       ; MID$("HELLO", 2, 3)
        ld      a, 5
        LDXSTR
        FNARG                   ; 1st argument
        LDX     two
        FNARG                   ; 2nd argument
        LDX     three           ; last argument in X
        BFNN    TK_MID, 3
        ld      hl, (REG_X + 5) ; result text
        ld      a, (REG_X + 7)  ; and length
        ld      b, a
        ld      de, 0100h       ; row 1, column 0
        call    PUTSTR

        FNBEGIN
        LDX     five            ; NCR(5, 2)
        FNARG
        LDX     two
        BFNN    TK_NCR, 2       ; X = 10
        STX     1F10h

        FNBEGIN
        LDX     seven           ; 7 MOD 3: left operand pushed
        FNARG
        LDX     three
        BFN     TK_MOD          ; X = 1
        STX     1F18h

        FNBEGIN
        LDX     n65
        BFN     TK_CHR          ; X = "A"
        ld      hl, (REG_X + 5)
        ld      a, (REG_X + 7)
        ld      b, a
        ld      de, 0104h       ; row 1, column 4
        call    PUTSTR

        FNBEGIN
        LDX     five
        BFN     TK_LEN          ; LEN of a number
        ld      (1F20h), a      ; 90h, Cy = 1

        FNBEGIN
        LDX     three           ; POL(3, 4): through APPLYOP with 2 arguments
        FNARG
        LDX     four
        BFNN    TK_POL, 2       ; X = 5
        STX     1F28h

        FNBEGIN
        BFN     TK_PI           ; not dispatched by APPLYOP
        ld      (1F21h), a      ; 10h, Cy = 1

        EVALSTR "PI"            ; the way to get PI (and FRE, INKEY$, INP)
        STX     1F30h
        PRINTNUM 2, 0
        ret

two:    defb    00h, 00h, 20h, 00h, 00h, 00h, 00h, 00h
three:  defb    00h, 00h, 30h, 00h, 00h, 00h, 00h, 00h
four:   defb    00h, 00h, 40h, 00h, 00h, 00h, 00h, 00h
five:   defb    00h, 00h, 50h, 00h, 00h, 00h, 00h, 00h
seven:  defb    00h, 00h, 70h, 00h, 00h, 00h, 00h, 00h
n65:    defb    00h, 10h, 65h, 00h, 00h, 00h, 00h, 00h
hello:  defm    "HELLO"
