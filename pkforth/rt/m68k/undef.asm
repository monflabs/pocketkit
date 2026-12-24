;! provides: rt_undef
;! needs: rt_throw
; A DEFER word used before IS: THROW -256.
rt_undef:
        move.l  #-256,d7
        jmp     rt_throw
