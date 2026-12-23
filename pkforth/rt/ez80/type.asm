;! provides: rt_type
;! needs: rt_emit
; TYPE ( addr n -- ) through EMIT.
rt_type:
        push    hl
        pop     bc
        ld      de, (ix+0)
rt_type_1:
        push    hl
        ld      hl, 0
        or      a
        adc     hl, bc
        pop     hl
        jr      z, rt_type_2
        ld      a, (de)
        call    rt_emit
        inc     de
        dec     bc
        jr      rt_type_1
rt_type_2:
        ld      hl, (ix+3)
        lea     ix, ix+6
        ret
