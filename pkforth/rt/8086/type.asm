;! provides: rt_type
;! needs: rt_emit
; TYPE ( addr u -- ) through EMIT.
rt_type:
        lodsw
        mov     di,ax
        mov     cx,bx
        jcxz    rt_type_2
rt_type_1:
        mov     al,[di]
        inc     di
        call    rt_emit
        loop    rt_type_1
rt_type_2:
        lodsw
        mov     bx,ax
        ret
