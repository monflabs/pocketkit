;! provides: rt_dneg
;! needs:
; DNEGATE: DE:HL = -(DE:HL) (DE = high cell). Uses A.
rt_dneg:
        xor     a
        sub     l
        ld      l, a
        ld      a, 0
        sbc     a, h
        ld      h, a
        ld      a, 0
        sbc     a, e
        ld      e, a
        ld      a, 0
        sbc     a, d
        ld      d, a
        ret
