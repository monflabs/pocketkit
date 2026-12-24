;! provides: rt_cmove rt_cmoveup rt_move rt_fill
;! needs: rt_popx rt_t
; MOVE CMOVE CMOVE> ( src dst u -- ), FILL ( addr u char -- ), byte by byte. The count is
; at (rt_t), high byte first.

; (rt_t) = Y, then Y = dst (popped), X = src (popped)
rt_move_args:
        LDA     YH
        STA     (rt_t)
        LDA     YL
        STA     (rt_t+1)
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        JMP     rt_popx
; Z: the count is 0; else the count - 1
rt_move_count:
        LDA     (rt_t+1)
        ORA     (rt_t)
        BZS     rt_move_count_1
        LDA     (rt_t+1)
        SEC
        SBI     A,1
        STA     (rt_t+1)
        LDA     (rt_t)
        SBI     A,0
        STA     (rt_t)
        LDI     A,1                     ; Z = 0
rt_move_count_1:
        RTN
rt_move_end:
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        RTN

rt_move:                                ; dst above src: from the end
        LDX     U
        DEC     X
        LDA     (X)                     ; dst low
        DEC     X
        DEC     X
        SEC
        SBC     (X)                     ; src low
        INC     X
        LDA     (X)                     ; dst high
        DEC     X
        DEC     X
        SBC     (X)                     ; src high
        BCS     rt_cmoveup
rt_cmove:
        SJP     rt_move_args
rt_cmove_1:
        SJP     rt_move_count
        BZS     rt_move_end
        LIN     X
        SIN     Y
        BCH     rt_cmove_1
rt_cmoveup:
        SJP     rt_move_args
        REC
        LDA     XL
        ADC     (rt_t+1)
        STA     XL
        LDA     XH
        ADC     (rt_t)
        STA     XH
        REC
        LDA     YL
        ADC     (rt_t+1)
        STA     YL
        LDA     YH
        ADC     (rt_t)
        STA     YH
        DEC     X
        DEC     Y
rt_cmoveup_1:
        SJP     rt_move_count
        BZS     rt_move_end
        LDE     X
        SDE     Y
        BCH     rt_cmoveup_1

rt_fill:
        LDA     YL
        STA     (rt_t+2)                ; the character
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        LDA     YH
        STA     (rt_t)
        LDA     YL
        STA     (rt_t+1)                ; the count
        SJP     rt_popx                 ; X = addr
rt_fill_1:
        SJP     rt_move_count
        BZS     rt_move_end
        LDA     (rt_t+2)
        SIN     X
        BCH     rt_fill_1
