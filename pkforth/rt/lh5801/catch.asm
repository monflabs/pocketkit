;! provides: rt_catch rt_throw rt_handler
;! needs: rt_uncaught rt_execute
; CATCH and THROW. A CATCH frame lives on the return stack (S), under the return address of
; CATCH's caller: U (with the whole data stack in memory), then the previous handler.
; rt_handler holds S above the newest frame, 0 when there is none.

rt_handler: .word  0
rt_catch_xt: .word 0

; CATCH: X = xt, Y = TOS, the rest at U.
rt_catch:
        LDA     XH
        STA     (rt_catch_xt)
        LDA     XL
        STA     (rt_catch_xt+1)
        LDA     YH                      ; the whole data stack in memory
        SIN     U
        LDA     YL
        SIN     U
        LDA     (rt_handler)
        STA     YH
        LDA     (rt_handler+1)
        STA     YL
        PSH     Y
        PSH     U
        LDX     S
        LDA     XH
        STA     (rt_handler)
        LDA     XL
        STA     (rt_handler+1)
        DEC     U                       ; the TOS back
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        LDA     (rt_catch_xt)
        STA     XH
        LDA     (rt_catch_xt+1)
        STA     XL
        SJP     rt_execute              ; run xt
        POP     X                       ; returned normally: drop the frame
        POP     X
        LDA     XH
        STA     (rt_handler)
        LDA     XL
        STA     (rt_handler+1)
        LDA     YH
        SIN     U
        LDA     YL
        SIN     U
        LDI     YH,0                    ; result 0
        LDI     YL,0
        RTN

; THROW: Y = n, not 0 (callers test). Does not return.
rt_throw:
        LDA     (rt_handler)
        BZR     rt_throw_1
        LDA     (rt_handler+1)
        BZR     rt_throw_1
        JMP     rt_uncaught
rt_throw_1:
        LDA     (rt_handler)
        STA     XH
        LDA     (rt_handler+1)
        STA     XL
        STX     S
        POP     U                       ; the data stack as it was at CATCH
        POP     X
        LDA     XH
        STA     (rt_handler)
        LDA     XL
        STA     (rt_handler+1)
        RTN                             ; to the caller of CATCH, with n in Y
