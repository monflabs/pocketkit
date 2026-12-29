;! provides: rt_catch rt_throw rt_handler
;! needs: rt_uncaught
; CATCH and THROW. A CATCH frame lives on the return stack (S), under the return address
; of CATCH's caller: +0 the previous handler, +2 the data stack pointer U (with the whole
; data stack in memory). rt_handler points to the newest frame, 0 when there is none.
; THROW takes the TOS back from memory, so the cells the xt changed keep their new values.

rt_handler: fdb 0

; CATCH: X = xt, D = TOS, the rest at U.
rt_catch:
        pshu    d                       ; the whole data stack is in memory
        ldd     rt_handler
        pshs    d,u
        sts     rt_handler
        pulu    d                       ; TOS back
        jsr     ,x                      ; run xt
        pshu    d                       ; returned normally: drop the frame
        puls    d,x
        std     rt_handler
        ldd     #0                      ; result 0
        rts

; THROW: D = n, not zero (callers test for 0). Does not return.
rt_throw:
        ldx     rt_handler
        lbeq    rt_uncaught
        tfr     x,s
        puls    x,u                     ; the data stack as it was at CATCH, TOS in memory
        stx     rt_handler
        rts                             ; to the caller of CATCH, with n in D
