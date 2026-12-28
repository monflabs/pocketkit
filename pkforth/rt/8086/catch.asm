;! provides: rt_catch rt_throw rt_handler
;! needs: rt_uncaught
; CATCH and THROW. A CATCH frame lives on the return stack (SP), under the return address
; of CATCH's caller: +0 the data stack pointer SI (with the whole data stack in memory),
; +2 the previous handler. rt_handler points to the newest frame, 0 when there is none.
; THROW takes the TOS back from memory, so the cells the xt changed keep their new values.

rt_handler: dw  0

; CATCH: AX = xt, BX = TOS, the rest at SI.
rt_catch:
        dec     si                      ; the whole data stack is in memory
        dec     si
        mov     [si],bx
        push    word [rt_handler]
        push    si
        mov     [rt_handler],sp
        inc     si                      ; TOS back
        inc     si
        call    ax                      ; run xt
        pop     ax                      ; returned normally: drop the frame
        pop     word [rt_handler]
        dec     si
        dec     si
        mov     [si],bx
        xor     bx,bx                   ; result 0
        ret

; THROW: BX = n, not zero (callers test for 0). Does not return.
rt_throw:
        mov     ax,[rt_handler]
        test    ax,ax
        jne     rt_throw_1
        jmp     rt_uncaught
rt_throw_1:
        mov     sp,ax
        pop     si                      ; the data stack as it was at CATCH, TOS in memory
        pop     word [rt_handler]
        ret                             ; to the caller of CATCH, with n in BX
