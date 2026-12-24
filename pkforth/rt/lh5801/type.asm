;! provides: rt_type
;! needs: rt_emit
; TYPE ( addr u -- ) through EMIT, which keeps X, Y and U.
rt_type:
        LDA     YH
        STA     (rt_type_n)
        LDA     YL
        STA     (rt_type_n+1)
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        LDX     Y
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
rt_type_1:
        LDA     (rt_type_n+1)
        ORA     (rt_type_n)
        BZS     rt_type_2
        LIN     X
        SJP     rt_emit
        LDA     (rt_type_n+1)
        SEC
        SBI     A,1
        STA     (rt_type_n+1)
        LDA     (rt_type_n)
        SBI     A,0
        STA     (rt_type_n)
        BCH     rt_type_1
rt_type_2:
        RTN
rt_type_n:
        .word      0
