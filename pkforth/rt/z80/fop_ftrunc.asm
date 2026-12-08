;! provides: rt_ftrunc
;! needs: rt_m_ftrunc
; FTRUNC in --size mode: HL = the high cell, on the stack: the return address, the low cell.
rt_ftrunc:
        ld      b, h
        ld      c, l
        pop     hl                      ; return address
        pop     de                      ; BCDE = the argument
        push    hl
        call    rt_m_ftrunc
        pop     hl
        push    de
        push    hl
        ld      h, b
        ld      l, c
        ret
