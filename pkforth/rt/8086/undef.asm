;! provides: rt_undef
;! needs: rt_throw
; A DEFER word used before IS: THROW -256.
rt_undef:
        mov     bx,-256
        jmp     rt_throw
