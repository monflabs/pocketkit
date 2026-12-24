;! provides: rt_udiv32 rt_umslmod rt_smrem rt_fmmod rt_slmod rt_slash rt_mod rt_starslmod rt_starslash
;! needs: rt_d rt_v rt_t rt_sd rt_sq rt_fn rt_abs rt_dabs rt_negy rt_negnos rt_stod rt_mstar
; Division, 32 by 16 bits, by shift and subtract.
; rt_udiv32: (rt_d, 4 bytes) / (rt_v) unsigned: the quotient in (rt_d+2), the remainder in
;   (rt_d); undefined when the divisor is 0 or the quotient does not fit. Keeps U.
rt_udiv32:
        PSH     U
        LDI     UL,15
rt_udiv32_1:
        LDA     (rt_d+3)
        SHL
        STA     (rt_d+3)
        LDA     (rt_d+2)
        ROL
        STA     (rt_d+2)
        LDA     (rt_d+1)
        ROL
        STA     (rt_d+1)
        LDA     (rt_d)
        ROL
        STA     (rt_d)                  ; C: a 17th bit, so not below the divisor
        BCS     rt_udiv32_2
        SEC
        LDA     (rt_d+1)
        SBC     (rt_v+1)
        LDA     (rt_d)
        SBC     (rt_v)
        BCR     rt_udiv32_3
rt_udiv32_2:
        SEC
        LDA     (rt_d+1)
        SBC     (rt_v+1)
        STA     (rt_d+1)
        LDA     (rt_d)
        SBC     (rt_v)
        STA     (rt_d)
        LDA     (rt_d+3)
        ORI     A,1
        STA     (rt_d+3)
rt_udiv32_3:
        LOP     UL,rt_udiv32_1
        POP     U
        RTN

; UM/MOD ( ud u -- rem quot )
rt_umslmod:
        LDA     YH
        STA     (rt_v)
        LDA     YL
        STA     (rt_v+1)
        DEC     U
        LDE     U
        STA     (rt_d+1)
        LDA     (U)
        STA     (rt_d)
        DEC     U
        LDE     U
        STA     (rt_d+3)
        LDA     (U)
        STA     (rt_d+2)
        SJP     rt_udiv32
        LDA     (rt_d)
        SIN     U
        LDA     (rt_d+1)
        SIN     U
        LDA     (rt_d+2)
        STA     YH
        LDA     (rt_d+3)
        STA     YL
        RTN

; SM/REM ( d n -- rem quot ): symmetric
rt_smrem:
        LDX     U
        DEC     X
        DEC     X
        LDA     (X)
        STA     (rt_sd)                 ; the remainder's sign: d's
        LDA     YH
        EOR     (X)
        STA     (rt_sq)                 ; the quotient's
        SJP     rt_abs
        LDA     YH
        STA     (rt_t+6)
        LDA     YL
        STA     (rt_t+7)
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        SJP     rt_dabs
        LDA     YH
        SIN     U
        LDA     YL
        SIN     U
        LDA     (rt_t+6)
        STA     YH
        LDA     (rt_t+7)
        STA     YL
        SJP     rt_umslmod
        LDA     (rt_sq)
        BII     A,80h
        BZS     rt_smrem_1
        SJP     rt_negy
rt_smrem_1:
        LDA     (rt_sd)
        BII     A,80h
        BZR     rt_negnos
        RTN

; FM/MOD ( d n -- rem quot ): floored. After SM/REM, when the remainder is not 0 and its
; sign differs from the divisor's: remainder + divisor, quotient - 1.
rt_fmmod:
        LDA     YH
        STA     (rt_fn)
        LDA     YL
        STA     (rt_fn+1)
        SJP     rt_smrem
        LDX     U
        DEC     X
        LDA     (X)
        DEC     X
        ORA     (X)
        BZS     rt_fmmod_1
        LDA     (X)
        EOR     (rt_fn)
        BII     A,80h
        BZS     rt_fmmod_1
        INC     X
        REC
        LDA     (X)
        ADC     (rt_fn+1)
        STA     (X)
        DEC     X
        LDA     (X)
        ADC     (rt_fn)
        STA     (X)
        DEC     Y
rt_fmmod_1:
        RTN

; /MOD ( n1 n2 -- rem quot ), / MOD
rt_slmod:
        LDA     YH
        STA     (rt_t+4)
        LDA     YL
        STA     (rt_t+5)
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        SJP     rt_stod
        LDA     YH
        SIN     U
        LDA     YL
        SIN     U
        LDA     (rt_t+4)
        STA     YH
        LDA     (rt_t+5)
        STA     YL
        JMP     rt_smrem
rt_slash:
        SJP     rt_slmod
        DEC     U
        DEC     U
        RTN
rt_mod:
        SJP     rt_slmod
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        RTN

; */MOD ( n1 n2 n3 -- rem quot ), */
rt_starslmod:
        LDA     YH
        STA     (rt_t+4)
        LDA     YL
        STA     (rt_t+5)
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        SJP     rt_mstar
        LDA     YH
        SIN     U
        LDA     YL
        SIN     U
        LDA     (rt_t+4)
        STA     YH
        LDA     (rt_t+5)
        STA     YL
        JMP     rt_smrem
rt_starslash:
        SJP     rt_starslmod
        DEC     U
        DEC     U
        RTN
