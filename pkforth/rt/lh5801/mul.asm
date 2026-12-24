;! provides: rt_umul32 rt_umstar rt_mul rt_mstar
;! needs: rt_d rt_v rt_sgn rt_abs rt_dnegate
; Multiplication by shift and add.
; rt_umul32: (rt_d, 4 bytes) = (rt_v) * (rt_d+2), unsigned; (rt_d) must be 0. Keeps U.
rt_umul32:
        PSH     U
        LDI     UL,15
rt_umul32_1:
        LDA     (rt_d+3)
        BII     A,1
        REC
        BZS     rt_umul32_2
        LDA     (rt_d+1)
        ADC     (rt_v+1)
        STA     (rt_d+1)
        LDA     (rt_d)
        ADC     (rt_v)
        STA     (rt_d)                  ; C: bit 16 of the sum
rt_umul32_2:
        LDA     (rt_d)
        ROR
        STA     (rt_d)
        LDA     (rt_d+1)
        ROR
        STA     (rt_d+1)
        LDA     (rt_d+2)
        ROR
        STA     (rt_d+2)
        LDA     (rt_d+3)
        ROR
        STA     (rt_d+3)
        LOP     UL,rt_umul32_1
        POP     U
        RTN
; UM* ( u1 u2 -- ud )
rt_umstar:
        DEC     U
        LDE     U
        STA     (rt_v+1)
        LDA     (U)
        STA     (rt_v)
        LDI     A,0
        STA     (rt_d)
        STA     (rt_d+1)
        LDA     YH
        STA     (rt_d+2)
        LDA     YL
        STA     (rt_d+3)
        SJP     rt_umul32
        LDA     (rt_d+2)
        SIN     U
        LDA     (rt_d+3)
        SIN     U
        LDA     (rt_d)
        STA     YH
        LDA     (rt_d+1)
        STA     YL
        RTN
; * ( n1 n2 -- n )
rt_mul:
        SJP     rt_umstar
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        RTN
; M* ( n1 n2 -- d )
rt_mstar:
        LDX     U
        DEC     X
        DEC     X
        LDA     YH
        EOR     (X)
        STA     (rt_sgn)
        SJP     rt_abs
        LDA     (X)
        BII     A,80h
        BZS     rt_mstar_1
        INC     X
        LDI     A,0
        SEC
        SBC     (X)
        STA     (X)
        DEC     X
        LDI     A,0
        SBC     (X)
        STA     (X)
rt_mstar_1:
        SJP     rt_umstar
        LDA     (rt_sgn)
        BII     A,80h
        BZR     rt_dnegate
        RTN
