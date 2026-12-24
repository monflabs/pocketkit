;! provides: rt_floor
;! needs: rt_m_ffloor
; FLOOR in --size mode: HL = the high cell, on the stack: the return address, the low cell.
rt_floor:
        ld      b, h
        ld      c, l
        pop     hl                      ; return address
        pop     de                      ; BCDE = the argument
        push    hl
        call    rt_m_ffloor
        pop     hl
        push    de
        push    hl
        ld      h, b
        ld      l, c
        ret
