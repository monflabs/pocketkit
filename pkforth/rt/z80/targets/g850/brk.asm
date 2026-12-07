;! provides: rt_break
;! needs: rt_throw
; BREAK pressed (checked with "in a,(1Fh)" bit 7 on backward branches): THROW -28.
rt_break:
        ld      hl, -28
        jp      rt_throw
