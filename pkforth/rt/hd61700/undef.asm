;! provides: rt_undef
;! needs: rt_throw
; A DEFER word used before IS: THROW -256.
rt_undef:
        LDW     $0,-256
        JP      rt_throw
