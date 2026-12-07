;! provides: rt_fill
;! needs:
; FILL: store A into BC bytes from HL. Keeps IX.
rt_fill:
        inc     b
        dec     b
        jr      nz, rt_fill_1
        inc     c
        dec     c
        ret     z
rt_fill_1:
        ld      (hl), a
        dec     bc
        ld      a, b
        or      c
        ret     z
        ld      d, h
        ld      e, l
        inc     de
        ldir
        ret
