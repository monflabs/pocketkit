;! provides: rt_execute
;! needs:
; EXECUTE: X = the xt. Called with SJP, it jumps to the xt, which returns to the caller.
rt_execute:
        STX     P
