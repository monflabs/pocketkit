;! provides: rt_ftod
;! needs: rt_m_ftoi rt_fdrange
; F>D in --size mode: HL = the high cell, on the stack: the return address, the low cell.
rt_ftod:
        ld      b, h
        ld      c, l
        pop     hl                      ; return address
        pop     de                      ; BCDE = the argument
        push    hl
        call    rt_m_ftoi
        jp      c, rt_fdrange
        pop     hl
        push    de
        push    hl
        ld      h, b
        ld      l, c
        ret
