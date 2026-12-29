;! provides: rt_b_lit rt_b_litx rt_b_dup rt_b_drop rt_b_swap rt_b_over rt_b_add rt_b_sub rt_b_mul rt_b_div rt_b_pow rt_b_negate rt_b_abs rt_b_int rt_b_sgn rt_b_pi rt_b_rcp rt_b_cmp rt_b_zcls rt_b_eq rt_b_ne rt_b_lt rt_b_gt rt_b_le rt_b_ge rt_b_zeq rt_b_zlt rt_b_froms rt_b_tos rt_b_fetch rt_b_fetchx rt_b_store rt_b_fstore rt_b_depth rt_b_fn rt_b_tox rt_b_err rt_b_cp8 rt_b_popy
;! needs: rt_throw
; BASIC's numbers on the PC-1500: 10-digit BCD, 8 bytes, computed by its ROM (docs/pkforth/
; 08h-pc1500.md). They are the floats of --float bcd, on the float stack (the B-stack below),
; apart from the data stack: it grows up from rt_b0, and rt_bp is the address after its top
; number (the start code sets it, src/lh5801/lh5801_gen.c).
; A number: byte 0 the exponent, a signed binary byte; byte 1 the sign, 00h or 80h; bytes 2-7
; twelve digits, the first not 0 (all 0 for zero).
; The ROM computes in its registers AR-X (7A00h) and AR-Y (7A10h), which are only used inside
; one routine. Its routines keep 12 digits, as between two operations of a BASIC expression. A
; routine that fails returns with C = 1 and BASIC's error number in UH.
; The ROM's addresses are the same in its versions A01, A03 and A04.
; Every routine keeps Y (the TOS) and U but for the stack effect of its word, and changes A
; and X. ROM errors throw: 37 -43, 38 -42, 39 -46, 19 -11, others -(1000+e).

ARX     .equ    7A00h
ARY     .equ    7A10h
ROMPI   .equ    0FBF8h                  ; the ROM's PI, with its 12 digits

; ---- the stack

; (B#), F@ ( addr -- ) B: ( -- r ): push the 8 bytes at addr
rt_b_lit:
        LDX     Y
        SJP     rt_b_popy
; push the 8 bytes at X
rt_b_litx:
        PSH     Y
        LDA     (rt_bp)
        STA     YH
        LDA     (rt_bp+1)
        STA     YL
        SJP     rt_b_cp8
        LDA     YH
        STA     (rt_bp)
        LDA     YL
        STA     (rt_bp+1)
        POP     Y
        RTN

; Y = the second item of the data stack, popped
rt_b_popy:
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        RTN

; copy 8 bytes from X to Y, which end after them
rt_b_cp8:
        TIN
        TIN
        TIN
        TIN
        TIN
        TIN
        TIN
        TIN
        RTN

rt_b_dup:
        SJP     rt_b_top
        BCH     rt_b_litx
rt_b_over:
        SJP     rt_b_top
        SJP     rt_b_x8
        BCH     rt_b_litx

; X = the address of the top number
rt_b_top:
        LDA     (rt_bp)
        STA     XH
        LDA     (rt_bp+1)
        STA     XL
; X = X - 8
rt_b_x8:
        LDA     XL
        SEC
        SBI     A,8
        STA     XL
        LDA     XH
        SBI     A,0
        STA     XH
        RTN

; FDROP; X = the number dropped
rt_b_drop:
        SJP     rt_b_top
        STA     (rt_bp)
        LDA     XL
        STA     (rt_bp+1)
        RTN

rt_b_swap:
        PSH     Y
        PSH     U
        SJP     rt_b_top
        STX     Y
        SJP     rt_b_x8
        LDI     UL,7
rt_b_swap1:
        LDA     (X)
        STA     UH
        LDA     (Y)
        SIN     X
        LDA     UH
        SIN     Y
        LOP     UL,rt_b_swap1
        POP     U
        POP     Y
        RTN

rt_b_pi:
        LDI     XH,ROMPI >> 8
        LDI     XL,ROMPI & $FF
        JMP     rt_b_litx

; ---- calling the ROM

; AR-X = the top number, dropped
rt_b_tox:
        PSH     Y
        SJP     rt_b_drop
        LDI     YH,ARX >> 8
        LDI     YL,ARX & $FF
        SJP     rt_b_cp8
        POP     Y
        RTN

; + - * / ^: the second number in AR-X, the top one in AR-Y, dropped; the result, AR-X, takes
; the place of the second
rt_b_add:
        LDI     XH,0EFh                 ; EFBAh: addition
        LDI     XL,0BAh
        BCH     rt_b_op
rt_b_sub:
        LDI     XH,0EFh                 ; EFB6h: subtraction
        LDI     XL,0B6h
        BCH     rt_b_op
rt_b_mul:
        LDI     XH,0F0h                 ; F01Ah: multiplication
        LDI     XL,1Ah
        BCH     rt_b_op
rt_b_div:
        LDI     XH,0F0h                 ; F084h: division
        LDI     XL,84h
        BCH     rt_b_op
rt_b_pow:
        LDI     XH,0F8h                 ; F89Ch: power
        LDI     XL,9Ch
rt_b_op:
        PSH     Y
        PSH     U
        PSH     X
        SJP     rt_b_drop
        LDI     YH,ARY >> 8
        LDI     YL,ARY & $FF
        SJP     rt_b_cp8
        BCH     rt_b_fn1
rt_b_sgn:
        LDI     XH,0F5h                 ; F59Dh: SGN
        LDI     XL,9Dh
        BCH     rt_b_fn
rt_b_int:
        LDI     XH,0F5h                 ; F5BEh: INT
        LDI     XL,0BEh
; a function: top = f(top), by the ROM routine at X, called with C = 0 (ATN wants it)
rt_b_fn:
        PSH     Y
        PSH     U
        PSH     X
rt_b_fn1:
        SJP     rt_b_top
        LDI     YH,ARX >> 8
        LDI     YL,ARX & $FF
        SJP     rt_b_cp8
        POP     X
        SJP     rt_b_go
        BCS     rt_b_err
        SJP     rt_b_top
        STX     Y
        LDI     XH,ARX >> 8
        LDI     XL,ARX & $FF
        SJP     rt_b_cp8
        POP     U
        POP     Y
        RTN
rt_b_go:
        REC
        STX     P

rt_b_rcp:
        LDI     XH,rt_b_rcp1 >> 8
        LDI     XL,rt_b_rcp1 & $FF
        JMP     rt_b_fn
rt_b_rcp1:
        LDI     XH,ARX >> 8             ; 1/x wants AR-X's page in XH and YH
        LDI     YH,ARX >> 8
        JMP     0F080h

; throw BASIC's error UH
rt_b_err:
        LDI     YH,0FFh
        LDI     YL,0D5h                 ; -43: overflow
        CPI     UH,37
        BZS     rt_b_err1
        LDI     YL,0D6h                 ; -42: division by zero
        CPI     UH,38
        BZS     rt_b_err1
        LDI     YL,0D2h                 ; -46: invalid argument
        CPI     UH,39
        BZS     rt_b_err1
        LDI     YL,0F5h                 ; -11: out of range
        CPI     UH,19
        BZS     rt_b_err1
        SEC
        LDI     A,18h                   ; -(1000+e)
        SBC     UH
        STA     YL
        LDI     A,0FCh
        SBI     A,0
        STA     YH
rt_b_err1:
        JMP     rt_throw

; FNEGATE FABS: zero stays positive
rt_b_negate:
        SJP     rt_b_top
        INC     X
        INC     X
        LDA     (X)                     ; the first digits: 0 only for zero
        BZS     rt_b_neg1
        DEC     X
        LDA     (X)
        EAI     80h
        STA     (X)
rt_b_neg1:
        RTN
rt_b_abs:
        SJP     rt_b_top
        INC     X
        LDI     A,0
        STA     (X)
        RTN

; ---- comparisons
; As BASIC, on the 12 digits. The compiler makes the flag, or the branch, from the order in A
; (src/lh5801/lh5801_opt.c): these words' routines are the two below.

; B: ( a b -- ): A = 0 (a = b), 1 (a > b) or FFh (a < b)
rt_b_eq:
rt_b_ne:
rt_b_lt:
rt_b_gt:
rt_b_le:
rt_b_ge:
rt_b_cmp:
        PSH     Y
        PSH     U
        SJP     rt_b_drop
        SJP     rt_b_class
        STA     UH                      ; the class of b
        STX     Y                       ; Y = b
        SJP     rt_b_drop               ; X = a
        SJP     rt_b_class
        CPA     UH                      ; C = 1 if a's is not below
        BZR     rt_b_cmp2
        CPI     A,1
        BZS     rt_b_cmp4               ; both are 0
        LIN     Y                       ; the same sign: the exponents, from -128 up
        EAI     80h
        STA     UL
        LIN     X
        EAI     80h
        CPA     UL
        BZR     rt_b_cmp1
        INC     X
        INC     Y
        LDI     UL,5                    ; then the digits
rt_b_cmp0:
        LIN     X
        CPA     (Y)
        BZR     rt_b_cmp1
        INC     Y
        LOP     UL,rt_b_cmp0
        BCH     rt_b_cmp4
rt_b_cmp1:                              ; C = 1 if |a| > |b|: the other way round if they are negative
        LDI     A,0
        ROL
        CPI     UH,0
        BZR     rt_b_cmp3
        EAI     1
        BCH     rt_b_cmp3
rt_b_cmp2:
        LDI     A,0
        ROL
rt_b_cmp3:                              ; A = 1 if a > b, 0 if a < b
        CPI     A,0
        BZR     rt_b_cmp5
        LDI     A,0FFh
        BCH     rt_b_cmp5
rt_b_cmp4:
        LDI     A,0
rt_b_cmp5:
        POP     U
        POP     Y
        RTN

; B: ( a -- ): A = 0 if a is negative, 1 if it is 0, 2 if it is positive
rt_b_zeq:
rt_b_zlt:
rt_b_zcls:
        SJP     rt_b_drop
; the same for the number at X, which stays there
rt_b_class:
        INC     X
        INC     X
        LDA     (X)
        BZS     rt_b_class1
        DEC     X
        LDE     X
        BZR     rt_b_class2
        LDI     A,2
        RTN
rt_b_class1:
        DEC     X
        DEC     X
        LDI     A,1
        RTN
rt_b_class2:
        LDI     A,0
        RTN

; ---- integers

; S>F ( n -- ) B: ( -- r )
rt_b_froms:
        PSH     U
        LDX     Y
        STX     U
        VMJ     (10h)                   ; U -> AR-X, signed; keeps Y
        .byte   80h
        POP     U
        SJP     rt_b_popy
        LDI     XH,ARX >> 8
        LDI     XL,ARX & $FF
        JMP     rt_b_litx

; F>S ( -- n ) B: ( r -- ): truncated toward zero, -32768 to 65535 (32768 and above as their
; unsigned cell), else THROW -11
rt_b_tos:
        SJP     rt_b_tox
        PSH     U
        LDA     (ARX+1)                 ; the sign
        PSH     A
        LDI     A,0
        STA     (ARX+1)
        VEJ     (D0)                    ; AR-X -> U, 0 to 65535, else to the address given by the second byte
        .byte   0,rt_b_tos2-$-1
        LDX     U
        STX     Y
        POP     A
        BZS     rt_b_tos1
        CPI     YH,80h                  ; -r: at most 32768
        BCR     rt_b_tos0
        BZR     rt_b_tos2
        CPI     YL,0
        BZR     rt_b_tos2
rt_b_tos0:
        SEC
        LDI     A,0
        SBC     YL
        STA     YL
        LDI     A,0
        SBC     YH
        STA     YH
rt_b_tos1:
        POP     U
        RTN
rt_b_tos2:
        LDI     UH,19
        JMP     rt_b_err

; ---- memory

; B@ of a number ( addr -- ) B: ( -- r ): BASIC leaves an integer (B2h, then its two bytes, at
; bytes 4 to 6) in a variable after AND, OR, NOT, PEEK...: it becomes a number
rt_b_fetch:
        LDX     Y
        SJP     rt_b_popy
; the same, the address in X
rt_b_fetchx:
        PSH     X
        INC     X
        INC     X
        INC     X
        INC     X
        LIN     X
        CPI     A,0B2h
        BZS     rt_b_fetch1
        POP     X
        JMP     rt_b_litx
rt_b_fetch1:
        PSH     U
        LIN     X
        STA     UH
        LDA     (X)
        STA     UL
        VMJ     (10h)
        .byte   80h
        POP     U
        POP     X
        LDI     XH,ARX >> 8
        LDI     XL,ARX & $FF
        JMP     rt_b_litx

; F! ( addr -- ) B: ( r -- ): the 8 bytes as they are
rt_b_fstore:
        SJP     rt_b_drop
        SJP     rt_b_cp8
        JMP     rt_b_popy

; B! of a number ( addr -- ) B: ( r -- ): rounded to 10 digits, as BASIC stores it
rt_b_store:
        SJP     rt_b_tox
        PSH     U
        SJP     0F92Bh                  ; round AR-X to 10 digits
        BCS     rt_b_err
        POP     U
        LDI     XH,ARX >> 8
        LDI     XL,ARX & $FF
        SJP     rt_b_cp8
        JMP     rt_b_popy

; FDEPTH ( -- n ): rt_b0 is the empty stack (lh5801_gen.c)
rt_b_depth:
        LDA     (rt_bp+1)
        SEC
        SBI     A,rt_b0 & $FF
        STA     YL
        LDA     (rt_bp)
        SBI     A,rt_b0 >> 8
        LDI     XL,2                    ; / 8
rt_b_depth1:
        SHR
        STA     YH
        LDA     YL
        ROR
        STA     YL
        LDA     YH
        DEC     XL
        BCS     rt_b_depth1
        RTN
