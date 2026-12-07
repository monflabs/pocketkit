;! provides: rt_type
;! needs: rt_emit
; TYPE: print BC characters from DE through EMIT. Keeps HL and IX.
rt_type:
        ld      a, b
        or      c
        ret     z
        ld      a, (de)
        call    rt_emit
        inc     de
        dec     bc
        jr      rt_type
