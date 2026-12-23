;! provides: rt_max rt_min
;! needs:
; MAX MIN ( n1 n2 -- n ), signed.
rt_max:
        call    rt_minmax
        ret     c                       ; n1 < n2: n2
        ex      de, hl
        ret
rt_min:
        call    rt_minmax
        ret     nc                      ; n1 >= n2: n2
        ex      de, hl
        ret
; DE = n1, HL = n2, C = n1 < n2; the stack loses n1
rt_minmax:
        ld      de, (ix+0)
        lea     ix, ix+3
        push    hl
        push    de
        ld      bc, 800000h
        add     hl, bc
        ex      de, hl
        add     hl, bc
        or      a
        sbc     hl, de
        pop     de
        pop     hl
        ret
