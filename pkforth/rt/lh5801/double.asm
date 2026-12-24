;! provides: rt_dnegate rt_dabs rt_stod rt_mplus rt_dplus rt_dminus rt_d2star rt_d2slash rt_dtos rt_dzeq rt_dzlt rt_deq rt_dlt rt_dult
;! needs: rt_t rt_throw rt_true rt_false rt_zeq
; Double cells: the high cell on top (in Y when it is the TOS), the low cell under it.

; DNEGATE
rt_dnegate:
        LDX     U
        DEC     X
        LDI     A,0
        SEC
        SBC     (X)
        STA     (X)
        DEC     X
        LDI     A,0
        SBC     (X)
        STA     (X)
        LDI     A,0
        SBC     YL
        STA     YL
        LDI     A,0
        SBC     YH
        STA     YH
        RTN
rt_dabs:
        LDA     YH
        BII     A,80h
        BZR     rt_dnegate
        RTN
; S>D
rt_stod:
        LDA     YH
        SIN     U
        LDA     YL
        SIN     U
        LDA     YH
        BII     A,80h
        BZS     rt_stod_1
        LDI     YH,0FFh
        LDI     YL,0FFh
        RTN
rt_stod_1:
        LDI     YH,0
        LDI     YL,0
        RTN
; M+ ( d n -- d )
rt_mplus:
        LDI     A,0
        STA     (rt_t)
        LDA     YH
        BII     A,80h
        BZS     rt_mplus_1
        LDI     A,0FFh
        STA     (rt_t)                  ; n's sign, as a byte
rt_mplus_1:
        LDX     U
        DEC     X
        DEC     X
        DEC     X                       ; the low cell's low byte
        REC
        LDA     (X)
        ADC     YL
        STA     (X)
        DEC     X
        LDA     (X)
        ADC     YH
        STA     (X)
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH                      ; the high cell; C kept
        LDA     YL
        ADC     (rt_t)
        STA     YL
        LDA     YH
        ADC     (rt_t)
        STA     YH
        RTN
; D+ D- ( d1 d2 -- d )
rt_dplus:
        SJP     rt_d2args
        REC
        LDA     (X)
        ADC     YL
        STA     (X)
        DEC     X
        LDA     (X)
        ADC     YH
        STA     (X)
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        LDA     YL
        ADC     (rt_t+1)
        STA     YL
        LDA     YH
        ADC     (rt_t)
        STA     YH
        RTN
rt_dminus:
        SJP     rt_d2args
        SEC
        LDA     (X)
        SBC     YL
        STA     (X)
        DEC     X
        LDA     (X)
        SBC     YH
        STA     (X)
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        LDA     YL
        SBC     (rt_t+1)
        STA     YL
        LDA     YH
        SBC     (rt_t)
        STA     YH
        RTN
; (rt_t) = d2's high cell, Y = d2's low cell, X = the low byte of d1's low cell
rt_d2args:
        LDA     YH
        STA     (rt_t)
        LDA     YL
        STA     (rt_t+1)
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        LDX     U
        DEC     X
        DEC     X
        DEC     X
        RTN
; D2* D2/
rt_d2star:
        LDX     U
        DEC     X
        LDA     (X)
        SHL
        STA     (X)
        DEC     X
        LDA     (X)
        ROL
        STA     (X)
        LDA     YL
        ROL
        STA     YL
        LDA     YH
        ROL
        STA     YH
        RTN
rt_d2slash:
        LDA     YH
        SHL
        LDA     YH
        ROR
        STA     YH
        LDA     YL
        ROR
        STA     YL
        LDX     U
        DEC     X
        DEC     X
        LDA     (X)
        ROR
        STA     (X)
        INC     X
        LDA     (X)
        ROR
        STA     (X)
        RTN
; D>S: the double must fit in a cell, signed or unsigned (-32768 .. 65535), else THROW -11
rt_dtos:
        LDA     YH
        BZR     rt_dtos_n
        LDA     YL
        BZR     rt_dtos_e
rt_dtos_ok:
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        RTN
rt_dtos_n:
        CPI     YH,0FFh
        BZR     rt_dtos_e
        CPI     YL,0FFh
        BZR     rt_dtos_e
        LDX     U
        DEC     X
        DEC     X
        LDA     (X)
        BII     A,80h
        BZR     rt_dtos_ok
rt_dtos_e:
        DEC     U
        DEC     U
        LDI     YH,0FFh
        LDI     YL,0F5h
        JMP     rt_throw
; D0= D0<
rt_dzeq:
        LDA     YL
        BZR     rt_dzeq_1
        LDA     YH
        BZR     rt_dzeq_1
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        JMP     rt_zeq
rt_dzeq_1:
        DEC     U
        DEC     U
        JMP     rt_false
rt_dzlt:
        DEC     U
        DEC     U
        LDA     YH
        BII     A,80h
        BZR     rt_true
        JMP     rt_false
; D= D< DU< ( d1 d2 -- f )
rt_deq:
        SJP     rt_d2args
        LDA     (X)
        CPA     YL
        BZR     rt_deq_ne
        DEC     X
        LDA     (X)
        CPA     YH
        BZR     rt_deq_ne
        INC     X
        INC     X
        INC     X                       ; d1's high cell, low byte
        LDA     (X)
        CPA     (rt_t+1)
        BZR     rt_deq_ne
        DEC     X
        LDA     (X)
        CPA     (rt_t)
        BZR     rt_deq_ne
        SJP     rt_d3drop
        JMP     rt_true
rt_deq_ne:
        SJP     rt_d3drop
        JMP     rt_false
rt_d3drop:
        DEC     U
        DEC     U
        DEC     U
        DEC     U
        RTN
; C, V and A: d1 - d2's high byte
rt_dsub:
        SJP     rt_d2args
        SEC
        LDA     (X)
        SBC     YL
        DEC     X
        LDA     (X)
        SBC     YH
        INC     X
        INC     X
        INC     X
        LDA     (X)
        SBC     (rt_t+1)
        DEC     X
        LDA     (X)
        SBC     (rt_t)
        RTN
rt_dlt:
        SJP     rt_dsub
        PSH     A
        SJP     rt_d3drop
        POP     A
        BVS     rt_dlt_1
        BII     A,80h
        BZR     rt_dlt_t
        JMP     rt_false
rt_dlt_1:
        BII     A,80h
        BZR     rt_dlt_f
rt_dlt_t:
        JMP     rt_true
rt_dlt_f:
        JMP     rt_false
rt_dult:
        SJP     rt_dsub
        BCR     rt_dult_t
        SJP     rt_d3drop
        JMP     rt_false
rt_dult_t:
        SJP     rt_d3drop
        JMP     rt_true
