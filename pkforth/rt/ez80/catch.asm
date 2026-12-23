;! provides: rt_catch rt_throw rt_handler
;! needs: rt_exec_de rt_uncaught
; CATCH and THROW. A CATCH frame lives on the return stack (SP), under the return address
; of CATCH's caller: +0 the data stack pointer IX (with the whole data stack in memory),
; +3 the previous handler. rt_handler points to the newest frame, 0 when there is none.
; THROW takes the TOS back from memory, so the cells the xt changed keep their new values.

rt_handler: defp 0

; CATCH: DE = xt, HL = TOS, the rest at IX.
rt_catch:
        lea     ix, ix-3
        ld      (ix+0), hl              ; the whole data stack is in memory
        ld      hl, (rt_handler)
        push    hl
        push    ix
        ld      hl, 0
        add     hl, sp
        ld      (rt_handler), hl
        ld      hl, (ix+0)              ; TOS back
        lea     ix, ix+3
        call    rt_exec_de              ; run xt
        pop     bc                      ; returned normally: drop the frame
        pop     bc
        ld      (rt_handler), bc
        lea     ix, ix-3
        ld      (ix+0), hl
        ld      hl, 0                   ; result 0
        ret

; THROW: HL = n, non-zero (callers test for 0). Does not return.
rt_throw:
        ex      de, hl                  ; DE = n
        ld      hl, (rt_handler)
        ld      bc, 0
        or      a
        adc     hl, bc
        jp      z, rt_uncaught
        ld      sp, hl
        pop     ix                      ; the data stack as it was at CATCH, TOS in memory
        pop     hl
        ld      (rt_handler), hl
        ex      de, hl                  ; TOS = n
        ret                             ; to the caller of CATCH
