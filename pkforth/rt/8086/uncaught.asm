;! provides: rt_uncaught
;! needs: rt_emit rt_exit
; An exception reached the top: show "ERROR n" (silent for -1 ABORT, -2 ABORT" and
; -56 QUIT, as in Forth850) and leave the program. BX = n.
rt_uncaught:
        cmp     bx,-1
        je      rt_uncaught_q
        cmp     bx,-2
        je      rt_uncaught_q
        cmp     bx,-56
        je      rt_uncaught_q
        mov     di,rt_uncaught_msg
        mov     cx,6
rt_uncaught_1:
        mov     al,[di]
        inc     di
        call    rt_emit
        loop    rt_uncaught_1
        mov     ax,bx
        test    ax,ax
        jns     rt_uncaught_2
        mov     al,'-'
        call    rt_emit
        mov     ax,bx
        neg     ax
rt_uncaught_2:
        mov     bx,10
rt_uncaught_3:
        xor     dx,dx
        div     bx
        push    dx                      ; a digit
        inc     cx
        test    ax,ax
        jne     rt_uncaught_3
rt_uncaught_4:
        pop     ax
        add     al,'0'
        call    rt_emit
        loop    rt_uncaught_4
        mov     al,10
        call    rt_emit
rt_uncaught_q:
        jmp     rt_exit
rt_uncaught_msg: db "ERROR "
