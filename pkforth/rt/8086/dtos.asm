;! provides: rt_dtos
;! needs: rt_throw
; D>S: the double (BX high, [si] low) must fit in a cell, signed or unsigned
; (-32768 .. 65535), else THROW -11, as in Forth850.
rt_dtos:
        lodsw
        test    bx,bx
        je      rt_dtos_ok              ; 0 .. 65535
        inc     bx
        jne     rt_dtos_err             ; the high cell is not -1
        test    ax,ax
        jns     rt_dtos_err
rt_dtos_ok:
        mov     bx,ax
        ret
rt_dtos_err:
        mov     bx,-11
        jmp     rt_throw
