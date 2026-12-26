;! provides: rt_nadd rt_nsub rt_nmuls rt_nmuladd rt_nmulsub rt_nshl rt_nshr rt_ncmp rt_ndivs rt_clz rt_lin2 rt_lnorm rt_lmul rt_lpc rt_lpx rt_lp rt_lx rt_lu rt_lv rt_lk rt_lkc rt_lc rt_lbw rt_ls1 rt_ls2 rt_lr rt_ln
;! needs:
; --float f64's inner arithmetic (lib/float/f64.fs): the primitives (N+) (N-) (N*S) (N*+) (N*-)
; (NSHL) (NSHR) (NCMP) (N/S) (CLZ) of src/ir/prims.h, whose meaning src/front/eval.c gives. A
; number is n limbs of 16 bits, the lowest first, each a cell (high byte first). 1 <= n <= 127.
; Y = the TOS, the other arguments under U; the result in Y. X and Y point at the limbs, UL
; counts them (LOP), U is kept on S meanwhile. A product of two limbs is by shift and add, one
; step for each bit of u (rt_lnorm). Changes A, X and Y; keeps U.

; (N+) ( a b n -- c ): a := a + b, the carry out
rt_nadd:
        LDA     YL
        STA     (rt_ln)
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH                      ; Y = b
        DEC     U
        LDE     U
        STA     XL
        LDA     (U)
        STA     XH                      ; X = a
        PSH     U
        LDA     (rt_ln)
        DEC     A
        STA     UL
        INC     X
        INC     Y                       ; limb 0's low bytes
        REC
rt_nadd_1:
        LDA     (X)
        ADC     (Y)
        STA     (X)
        DEC     X
        DEC     Y
        LDA     (X)
        ADC     (Y)
        STA     (X)
        INC     X
        INC     X
        INC     X
        INC     Y
        INC     Y
        INC     Y
        LOP     UL,rt_nadd_1
        POP     U
        LDI     A,0
        ROL
        STA     YL
        LDI     YH,0
        RTN

; (N-) ( a b n -- c ): a := a - b, 1 if it borrowed
rt_nsub:
        LDA     YL
        STA     (rt_ln)
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH                      ; Y = b
        DEC     U
        LDE     U
        STA     XL
        LDA     (U)
        STA     XH                      ; X = a
        PSH     U
        LDA     (rt_ln)
        DEC     A
        STA     UL
        INC     X
        INC     Y
        SEC                             ; C: no borrow
rt_nsub_1:
        LDA     (X)
        SBC     (Y)
        STA     (X)
        DEC     X
        DEC     Y
        LDA     (X)
        SBC     (Y)
        STA     (X)
        INC     X
        INC     X
        INC     X
        INC     Y
        INC     Y
        INC     Y
        LOP     UL,rt_nsub_1
        POP     U
        LDI     A,0
        ROL
        EAI     1
        STA     YL
        LDI     YH,0
        RTN

; (N*S) ( a u c n -- c' ): a := a * u + c, the limb out
rt_nmuls:
        LDA     YL
        STA     (rt_ln)
        DEC     U
        LDE     U
        STA     (rt_lc+1)
        LDA     (U)
        STA     (rt_lc)                 ; c
        DEC     U
        LDE     U
        STA     (rt_lu+1)
        LDA     (U)
        STA     (rt_lu)                 ; u
        DEC     U
        LDE     U
        STA     XL
        LDA     (U)
        STA     XH                      ; X = a
        SJP     rt_lnorm
        PSH     U
        LDA     (rt_ln)
        DEC     A
        STA     UL
rt_nmuls_1:
        LDA     (X)
        STA     (rt_lx)
        INC     X
        LDA     (X)
        STA     (rt_lx+1)
        DEC     X
        SJP     rt_lmul                 ; a[i] * u
        SJP     rt_lpc                  ; + c
        LDA     (rt_lp+2)
        SIN     X
        LDA     (rt_lp+3)
        SIN     X
        LDA     (rt_lp)
        STA     (rt_lc)
        LDA     (rt_lp+1)
        STA     (rt_lc+1)
        LOP     UL,rt_nmuls_1
        POP     U
        LDA     (rt_lc)
        STA     YH
        LDA     (rt_lc+1)
        STA     YL
        RTN

; (N*+) ( a b u n -- c ): a := a + b * u, the limb out
rt_nmuladd:
        SJP     rt_lin2
        PSH     U
        LDA     (rt_ln)
        DEC     A
        STA     UL
rt_nmuladd_1:
        LDA     (Y)
        STA     (rt_lx)
        INC     Y
        LDA     (Y)
        STA     (rt_lx+1)
        INC     Y
        SJP     rt_lmul                 ; b[i] * u
        SJP     rt_lpc                  ; + c
        SJP     rt_lpx                  ; + a[i]
        LDA     (rt_lp+2)
        SIN     X
        LDA     (rt_lp+3)
        SIN     X
        LDA     (rt_lp)
        STA     (rt_lc)
        LDA     (rt_lp+1)
        STA     (rt_lc+1)
        LOP     UL,rt_nmuladd_1
        POP     U
        LDA     (rt_lc)
        STA     YH
        LDA     (rt_lc+1)
        STA     YL
        RTN

; (N*-) ( a b u n -- c ): a[0..n] := a[0..n] - b * u (n + 1 limbs of a), 1 if it went below 0
rt_nmulsub:
        SJP     rt_lin2
        LDI     A,1
        STA     (rt_lbw)                ; the carry: 1, no borrow
        PSH     U
        LDA     (rt_ln)
        DEC     A
        STA     UL
rt_nmulsub_1:
        LDA     (Y)
        STA     (rt_lx)
        INC     Y
        LDA     (Y)
        STA     (rt_lx+1)
        INC     Y
        SJP     rt_lmul                 ; b[i] * u
        SJP     rt_lpc                  ; + c
        LDA     (rt_lp)
        STA     (rt_lc)
        LDA     (rt_lp+1)
        STA     (rt_lc+1)
        LDA     (rt_lbw)
        SHR                             ; C := the carry
        INC     X
        LDA     (X)
        SBC     (rt_lp+3)
        STA     (X)
        DEC     X
        LDA     (X)
        SBC     (rt_lp+2)
        STA     (X)
        LDI     A,0
        ROL
        STA     (rt_lbw)
        INC     X
        INC     X
        LOP     UL,rt_nmulsub_1
        POP     U
        LDA     (rt_lbw)                ; a[n] - c - the borrow
        SHR
        INC     X
        LDA     (X)
        SBC     (rt_lc+1)
        STA     (X)
        DEC     X
        LDA     (X)
        SBC     (rt_lc)
        STA     (X)
        LDI     A,0
        ROL
        EAI     1
        STA     YL
        LDI     YH,0
        RTN

; the arguments of (N*+) and (N*-): rt_ln, rt_lu (by rt_lnorm), Y = b, X = a; c := 0
rt_lin2:
        LDA     YL
        STA     (rt_ln)
        DEC     U
        LDE     U
        STA     (rt_lu+1)
        LDA     (U)
        STA     (rt_lu)
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        DEC     U
        LDE     U
        STA     XL
        LDA     (U)
        STA     XH
        LDI     A,0
        STA     (rt_lc)
        STA     (rt_lc+1)
        JMP     rt_lnorm

; rt_lu shifted left until its top bit is set, rt_lk its bits (0 for 0)
rt_lnorm:
        LDI     A,16
        STA     (rt_lk)
rt_lnorm_1:
        LDA     (rt_lu)
        BII     A,80h
        BZR     rt_lnorm_2
        LDA     (rt_lu+1)
        SHL
        STA     (rt_lu+1)
        LDA     (rt_lu)
        ROL
        STA     (rt_lu)
        LDA     (rt_lk)
        DEC     A
        STA     (rt_lk)
        BZR     rt_lnorm_1
rt_lnorm_2:
        RTN

; rt_lp (4 bytes) := rt_lx * u, from the top bit of u down (rt_lnorm)
rt_lmul:
        LDI     A,0
        STA     (rt_lp)
        STA     (rt_lp+1)
        STA     (rt_lp+2)
        STA     (rt_lp+3)
        LDA     (rt_lu)
        STA     (rt_lv)
        LDA     (rt_lu+1)
        STA     (rt_lv+1)               ; the bits of u still to do
        LDA     (rt_lk)
        BZS     rt_lmul_3
        STA     (rt_lkc)
rt_lmul_1:
        LDA     (rt_lp+3)
        SHL
        STA     (rt_lp+3)
        LDA     (rt_lp+2)
        ROL
        STA     (rt_lp+2)
        LDA     (rt_lp+1)
        ROL
        STA     (rt_lp+1)
        LDA     (rt_lp)
        ROL
        STA     (rt_lp)
        LDA     (rt_lv+1)
        SHL
        STA     (rt_lv+1)
        LDA     (rt_lv)
        ROL
        STA     (rt_lv)
        BCR     rt_lmul_2
        REC
        LDA     (rt_lp+3)
        ADC     (rt_lx+1)
        STA     (rt_lp+3)
        LDA     (rt_lp+2)
        ADC     (rt_lx)
        STA     (rt_lp+2)
        BCR     rt_lmul_2
        LDA     (rt_lp+1)
        INC     A
        STA     (rt_lp+1)
        BZR     rt_lmul_2
        LDA     (rt_lp)
        INC     A
        STA     (rt_lp)
rt_lmul_2:
        LDA     (rt_lkc)
        DEC     A
        STA     (rt_lkc)
        BZR     rt_lmul_1
rt_lmul_3:
        RTN

; rt_lp += c
rt_lpc:
        REC
        LDA     (rt_lp+3)
        ADC     (rt_lc+1)
        STA     (rt_lp+3)
        LDA     (rt_lp+2)
        ADC     (rt_lc)
        STA     (rt_lp+2)
        BCR     rt_lpc_1
        LDA     (rt_lp+1)
        INC     A
        STA     (rt_lp+1)
        BZR     rt_lpc_1
        LDA     (rt_lp)
        INC     A
        STA     (rt_lp)
rt_lpc_1:
        RTN

; rt_lp += the limb at X (X kept)
rt_lpx:
        INC     X
        REC
        LDA     (rt_lp+3)
        ADC     (X)
        STA     (rt_lp+3)
        DEC     X
        LDA     (rt_lp+2)
        ADC     (X)
        STA     (rt_lp+2)
        BCR     rt_lpx_1
        LDA     (rt_lp+1)
        INC     A
        STA     (rt_lp+1)
        BZR     rt_lpx_1
        LDA     (rt_lp)
        INC     A
        STA     (rt_lp)
rt_lpx_1:
        RTN

; (NSHL) ( a k n -- out ): a := a shifted left by k bits, 0 <= k < 16; out: the k bits out
rt_nshl:
        LDA     YL
        STA     (rt_ln)
        DEC     U
        LDE     U
        STA     (rt_lk)
        LDA     (U)
        DEC     U
        LDE     U
        STA     XL
        LDA     (U)
        STA     XH                      ; X = a
        STX     Y                       ; Y = a, for each pass
        PSH     U
        LDI     A,0
        STA     (rt_lc)
        STA     (rt_lc+1)
        LDA     (rt_lk)
        CPI     A,8
        BCR     rt_nshl_2
        SBI     A,8                     ; 8 bits or more: one byte up first
        STA     (rt_lk)
        LDA     (rt_ln)
        DEC     A
        STA     UL
        LDI     A,0
        STA     (rt_ls2)                 ; the byte that comes in
rt_nshl_1:
        LDA     (X)
        STA     (rt_ls1)                 ; the high byte goes out
        INC     X
        LDA     (X)
        DEC     X
        STA     (X)                     ; high := low
        INC     X
        LDA     (rt_ls2)
        SIN     X                       ; low := the byte in
        LDA     (rt_ls1)
        STA     (rt_ls2)
        LOP     UL,rt_nshl_1
        LDA     (rt_ls2)
        STA     (rt_lc+1)               ; the top byte out
rt_nshl_2:
        LDA     (rt_lk)
        BZS     rt_nshl_4
        STA     (rt_lkc)
rt_nshl_3:
        LDX     Y
        LDA     (rt_ln)
        DEC     A
        STA     UL
        INC     X                       ; limb 0's low byte
        REC
rt_nshl_b:
        LDA     (X)
        ROL
        STA     (X)
        DEC     X
        LDA     (X)
        ROL
        STA     (X)
        INC     X
        INC     X
        INC     X
        LOP     UL,rt_nshl_b
        LDA     (rt_lc+1)
        ROL
        STA     (rt_lc+1)
        LDA     (rt_lc)
        ROL
        STA     (rt_lc)
        LDA     (rt_lkc)
        DEC     A
        STA     (rt_lkc)
        BZR     rt_nshl_3
rt_nshl_4:
        POP     U
        LDA     (rt_lc)
        STA     YH
        LDA     (rt_lc+1)
        STA     YL
        RTN

; (NSHR) ( a k n -- out ): a := a shifted right by k bits, 0 <= k < 16; out: the k bits out,
; at the top of a limb
rt_nshr:
        LDA     YL
        STA     (rt_ln)
        DEC     U
        LDE     U
        STA     (rt_lk)
        LDA     (U)
        DEC     U
        LDE     U
        STA     XL
        LDA     (U)
        STA     XH                      ; X = a
        LDA     (rt_ln)
        DEC     A
        SHL
        ADR     X                       ; the top limb
        STX     Y                       ; Y: it, for each pass
        PSH     U
        LDI     A,0
        STA     (rt_lc)
        STA     (rt_lc+1)
        LDA     (rt_lk)
        CPI     A,8
        BCR     rt_nshr_2
        SBI     A,8                     ; 8 bits or more: one byte down first
        STA     (rt_lk)
        LDA     (rt_ln)
        DEC     A
        STA     UL
        LDI     A,0
        STA     (rt_ls2)                 ; the byte that comes in
rt_nshr_1:
        INC     X
        LDA     (X)
        STA     (rt_ls1)                 ; the low byte goes out
        DEC     X
        LDA     (X)
        INC     X
        STA     (X)                     ; low := high
        DEC     X
        LDA     (rt_ls2)
        STA     (X)                     ; high := the byte in
        LDA     (rt_ls1)
        STA     (rt_ls2)
        DEC     X
        DEC     X
        LOP     UL,rt_nshr_1
        LDA     (rt_ls2)
        STA     (rt_lc)                 ; limb 0's low byte, at the top of out
rt_nshr_2:
        LDA     (rt_lk)
        BZS     rt_nshr_4
        STA     (rt_lkc)
rt_nshr_3:
        LDX     Y
        LDA     (rt_ln)
        DEC     A
        STA     UL
        REC
rt_nshr_b:
        LDA     (X)
        ROR
        STA     (X)
        INC     X
        LDA     (X)
        ROR
        STA     (X)
        DEC     X
        DEC     X
        DEC     X
        LOP     UL,rt_nshr_b
        LDA     (rt_lc)
        ROR
        STA     (rt_lc)
        LDA     (rt_lc+1)
        ROR
        STA     (rt_lc+1)
        LDA     (rt_lkc)
        DEC     A
        STA     (rt_lkc)
        BZR     rt_nshr_3
rt_nshr_4:
        POP     U
        LDA     (rt_lc)
        STA     YH
        LDA     (rt_lc+1)
        STA     YL
        RTN

; (NCMP) ( a b n -- -1|0|1 ): a against b, unsigned
rt_ncmp:
        LDA     YL
        STA     (rt_ln)
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH                      ; Y = b
        DEC     U
        LDE     U
        STA     XL
        LDA     (U)
        STA     XH                      ; X = a
        LDA     (rt_ln)
        DEC     A
        SHL
        STA     (rt_ls1)
        ADR     X
        LDA     (rt_ls1)
        ADR     Y                       ; the top limbs
        PSH     U
        LDA     (rt_ln)
        DEC     A
        STA     UL
rt_ncmp_1:
        LDA     (X)
        CPA     (Y)
        BZR     rt_ncmp_2
        INC     X
        INC     Y
        LDA     (X)
        CPA     (Y)
        BZR     rt_ncmp_2
        DEC     X
        DEC     X
        DEC     X
        DEC     Y
        DEC     Y
        DEC     Y
        LOP     UL,rt_ncmp_1
        POP     U
        LDI     YL,0
        LDI     YH,0
        RTN
rt_ncmp_2:
        BCR     rt_ncmp_3               ; a < b
        POP     U
        LDI     YL,1
        LDI     YH,0
        RTN
rt_ncmp_3:
        POP     U
        LDI     YL,0FFh
        LDI     YH,0FFh
        RTN

; (N/S) ( a u n -- r ): a := a / u (u not 0), the remainder
rt_ndivs:
        LDA     YL
        STA     (rt_ln)
        DEC     U
        LDE     U
        STA     (rt_lu+1)
        LDA     (U)
        STA     (rt_lu)                 ; u
        DEC     U
        LDE     U
        STA     XL
        LDA     (U)
        STA     XH                      ; X = a
        LDA     (rt_ln)
        DEC     A
        SHL
        ADR     X                       ; the top limb
        PSH     U
        LDA     (rt_ln)
        DEC     A
        STA     UL
        LDA     (rt_lu)
        BZS     rt_ndivs_b              ; u < 256: a byte at a time
        LDI     A,0
        STA     (rt_lr)
        STA     (rt_lr+1)
        STA     (rt_lr+2)               ; the remainder: 3 bytes, below 2u
rt_ndivs_1:
        LDI     UH,16
rt_ndivs_2:
        INC     X
        LDA     (X)
        SHL
        STA     (X)
        DEC     X
        LDA     (X)
        ROL
        STA     (X)                     ; the limb, the quotient coming in at the bottom
        LDA     (rt_lr+2)
        ROL
        STA     (rt_lr+2)
        LDA     (rt_lr+1)
        ROL
        STA     (rt_lr+1)
        LDA     (rt_lr)
        ROL
        STA     (rt_lr)
        LDA     (rt_lr+2)               ; the remainder - u
        SEC
        SBC     (rt_lu+1)
        STA     (rt_ls1)
        LDA     (rt_lr+1)
        SBC     (rt_lu)
        STA     (rt_ls2)
        LDA     (rt_lr)
        SBI     A,0
        BCR     rt_ndivs_3              ; below u
        STA     (rt_lr)
        LDA     (rt_ls1)
        STA     (rt_lr+2)
        LDA     (rt_ls2)
        STA     (rt_lr+1)
        INC     X
        LDA     (X)
        ORI     A,1
        STA     (X)
        DEC     X
rt_ndivs_3:
        DEC     UH
        BZR     rt_ndivs_2
        DEC     X
        DEC     X
        LOP     UL,rt_ndivs_1
        POP     U
        LDA     (rt_lr+1)
        STA     YH
        LDA     (rt_lr+2)
        STA     YL
        RTN
; u < 256: YL the remainder (below u), each byte through YH, the quotient coming in under it
rt_ndivs_b:
        LDI     YL,0
rt_ndivs_b1:
        SJP     rt_ndivs_b3             ; the limb's high byte
        INC     X
        SJP     rt_ndivs_b3             ; its low byte
        DEC     X
        DEC     X
        DEC     X
        LOP     UL,rt_ndivs_b1
        POP     U
        LDI     YH,0
        RTN
rt_ndivs_b3:
        LDA     (X)
        STA     YH
        LDI     UH,8
rt_ndivs_b4:
        LDA     YH
        SHL
        STA     YH
        LDA     YL
        ROL
        BCS     rt_ndivs_b5             ; past 255: above u
        CPA     (rt_lu+1)
        BCR     rt_ndivs_b6             ; below u
rt_ndivs_b5:
        SEC
        SBC     (rt_lu+1)
        INC     YH
rt_ndivs_b6:
        STA     YL
        DEC     UH
        BZR     rt_ndivs_b4
        LDA     YH
        STA     (X)
        RTN

; (CLZ) ( x -- n ): the zeros above the top bit of the limb x, 16 for 0
rt_clz:
        LDI     XL,0
        LDA     YH
        BZR     rt_clz_1
        LDA     YL
        BZR     rt_clz_1
        LDI     XL,16
        BCH     rt_clz_2
rt_clz_1:
        LDA     YH
        BII     A,80h
        BZR     rt_clz_2
        LDA     YL
        SHL
        STA     YL
        LDA     YH
        ROL
        STA     YH
        INC     XL
        BCH     rt_clz_1
rt_clz_2:
        LDA     XL
        STA     YL
        LDI     YH,0
        RTN

rt_lp:  .block  4                       ; a product, high byte first
rt_lx:  .block  2                       ; a limb of b (or a)
rt_lu:  .block  2                       ; u (shifted by rt_lnorm)
rt_lv:  .block  2                       ; the bits of u still to do
rt_lk:  .block  1                       ; u's bits; the bits of a shift
rt_lkc: .block  1                       ; the bits left
rt_lc:  .block  2                       ; the limb carried; the bits out
rt_lbw: .block  1                       ; the carry of (N*-): 1, no borrow
rt_ls1: .block  1
rt_ls2: .block  1
rt_lr:  .block  3                       ; the remainder of (N/S)
rt_ln:  .block  1                       ; n
