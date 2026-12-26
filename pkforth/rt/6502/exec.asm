;! provides: rt_execute
;! needs:
; EXECUTE: zw = the xt. Called with JSR, it jumps to the xt, which returns to the caller.
rt_execute:
        jmp     (zw)
