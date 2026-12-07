;! provides: rt_cmove rt_cmoveup rt_move
;! needs:
; CMOVE: copy BC bytes from HL to DE, upward. CMOVE>: downward from the end.
; MOVE: the direction that is safe for overlapping areas. Keep IX.
rt_move:
        ld      a, b
        or      c
        ret     z
        push    hl
        or      a
        sbc     hl, de
        pop     hl
        jr      c, rt_cmoveup_go        ; source below destination: copy from the end
rt_cmove:
        ld      a, b
        or      c
        ret     z
        ldir
        ret
rt_cmoveup:
        ld      a, b
        or      c
        ret     z
rt_cmoveup_go:
        add     hl, bc
        dec     hl
        ex      de, hl
        add     hl, bc
        dec     hl
        ex      de, hl
        lddr
        ret
