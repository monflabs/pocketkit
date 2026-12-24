;! provides: rt_lshift rt_rshift
;! needs: rt_popx rt_t
; LSHIFT RSHIFT ( x u -- x' ): 0 when u is 16 or more
rt_lshift:
        SJP     rt_popx                 ; X = x
        SJP     rt_shift_count
        BCS     rt_shift_zero
rt_lshift_1:
        LDA     (rt_t)
        BZS     rt_shift_done
        DEC     A
        STA     (rt_t)
        LDA     XL
        SHL
        STA     XL
        LDA     XH
        ROL
        STA     XH
        BCH     rt_lshift_1
rt_rshift:
        SJP     rt_popx
        SJP     rt_shift_count
        BCS     rt_shift_zero
rt_rshift_1:
        LDA     (rt_t)
        BZS     rt_shift_done
        DEC     A
        STA     (rt_t)
        LDA     XH
        SHR
        STA     XH
        LDA     XL
        ROR
        STA     XL
        BCH     rt_rshift_1
rt_shift_done:
        STX     Y
        RTN
rt_shift_zero:
        LDI     YH,0
        LDI     YL,0
        RTN
; (rt_t) = the count in Y; C set when it is 16 or more
rt_shift_count:
        LDA     YH
        BZR     rt_shift_count_1
        LDA     YL
        STA     (rt_t)
        CPI     A,16
        RTN
rt_shift_count_1:
        SEC
        RTN
