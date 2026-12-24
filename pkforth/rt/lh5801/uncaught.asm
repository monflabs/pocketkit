;! provides: rt_uncaught
;! needs: rt_emit rt_exit rt_udiv32 rt_d rt_v rt_negy
; An exception reached the top: show "ERROR n" (silent for -1 ABORT, -2 ABORT" and -56 QUIT,
; as in Forth850) and leave the program. Y = n.
rt_uncaught:
        LDA     YH
        CPI     A,0FFh
        BZR     rt_uncaught_1
        LDA     YL
        CPI     A,0FFh
        BZS     rt_uncaught_q
        CPI     A,0FEh
        BZS     rt_uncaught_q
        CPI     A,0C8h
        BZS     rt_uncaught_q
rt_uncaught_1:
        LDI     XH,rt_uncaught_msg >> 8
        LDI     XL,rt_uncaught_msg & $FF
rt_uncaught_2:
        LIN     X
        BZS     rt_uncaught_3
        SJP     rt_emit
        BCH     rt_uncaught_2
rt_uncaught_3:
        LDA     YH
        BII     A,80h
        BZS     rt_uncaught_4
        LDI     A,'-'
        SJP     rt_emit
        SJP     rt_negy
rt_uncaught_4:
        LDI     A,0
        STA     (rt_uncaught_n)
rt_uncaught_5:
        LDI     A,0
        STA     (rt_d)
        STA     (rt_d+1)
        STA     (rt_v)
        LDA     YH
        STA     (rt_d+2)
        LDA     YL
        STA     (rt_d+3)
        LDI     A,10
        STA     (rt_v+1)
        SJP     rt_udiv32
        LDA     (rt_d+1)
        REC                             ; ADI adds the carry too
        ADI     A,'0'
        PSH     A
        LDA     (rt_uncaught_n)
        INC     A
        STA     (rt_uncaught_n)
        LDA     (rt_d+2)
        STA     YH
        LDA     (rt_d+3)
        STA     YL
        BZR     rt_uncaught_5
        LDA     YH
        BZR     rt_uncaught_5
rt_uncaught_6:
        POP     A
        SJP     rt_emit
        LDA     (rt_uncaught_n)
        DEC     A
        STA     (rt_uncaught_n)
        BZR     rt_uncaught_6
        LDI     A,10
        SJP     rt_emit
rt_uncaught_q:
        JMP     rt_exit
rt_uncaught_msg:
        .byte      "ERROR ",0
rt_uncaught_n:
        .byte      0
