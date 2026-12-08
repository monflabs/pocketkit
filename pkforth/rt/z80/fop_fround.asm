;! provides: rt_fround
;! needs: rt_m_fround rt_frange
; FROUND in --size mode: HL = the high cell, on the stack: the return address, the low cell.
rt_fround:
        ld      b, h
        ld      c, l
        pop     hl                      ; return address
        pop     de                      ; BCDE = the argument
        push    hl
        call    rt_m_fround
        jp      c, rt_frange
        pop     hl
        push    de
        push    hl
        ld      h, b
        ld      l, c
        ret
