;! provides: rt_type
;! needs: rt_emit
; TYPE: X = addr, D = u, through EMIT, which keeps every register. Keeps Y.
rt_type:
        std     z1
        beq     rt_type_2
rt_type_1:
        ldb     ,x+
        bsr     rt_emit
        ldd     z1
        subd    #1
        std     z1
        bne     rt_type_1
rt_type_2:
        rts
