;! provides: rt_catch rt_throw rt_handler
;! needs: rt_uncaught
; CATCH and THROW. A CATCH frame lives on the return stack (SP), under the return address
; of CATCH's caller: +0 the data stack pointer A6 (with the whole data stack in memory),
; +4 the previous handler. rt_handler points to the newest frame, 0 when there is none.
; THROW takes the TOS back from memory, so the cells the xt changed keep their new values.

rt_handler: dc.l 0

; CATCH: A0 = xt, D7 = TOS, the rest at A6.
rt_catch:
        move.l  d7,-(a6)                ; the whole data stack is in memory
        move.l  rt_handler,-(sp)
        move.l  a6,-(sp)
        move.l  sp,rt_handler
        move.l  (a6)+,d7                ; TOS back
        jsr     (a0)                    ; run xt
        addq.l  #4,sp                   ; returned normally: drop the frame
        move.l  (sp)+,rt_handler
        move.l  d7,-(a6)
        moveq   #0,d7                   ; result 0
        rts

; THROW: D7 = n, not zero (callers test for 0). Does not return.
rt_throw:
        move.l  rt_handler,d0
        bne.s   rt_throw_1
        jmp     rt_uncaught
rt_throw_1:
        move.l  d0,sp
        move.l  (sp)+,a6                ; the data stack as it was at CATCH, TOS in memory
        move.l  (sp)+,rt_handler
        rts                             ; to the caller of CATCH, with n in D7
