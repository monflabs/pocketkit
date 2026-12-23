;! provides: rt_depth
;! needs: rt_udiv rt_sp0
; DEPTH, after the TOS was pushed: HL = (rt_sp0 - IX) / 3 - 1.
rt_depth:
        push    ix
        pop     de
        ld      hl, (rt_sp0)
        or      a
        sbc     hl, de
        push    hl
        pop     iy
        or      a
        sbc     hl, hl
        ld      de, 3
        call    rt_udiv
        push    iy
        pop     hl
        dec     hl
        ret
