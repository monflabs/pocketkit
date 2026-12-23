;! provides: rt_cmove rt_cmoveup rt_move rt_fill
;! needs:
; CMOVE CMOVE> MOVE ( src dst n -- ), FILL ( addr n char -- ).
rt_move:
        call    rt_move_args
        jr      z, rt_move_end
        push    hl
        or      a
        sbc     hl, de
        pop     hl
        jr      c, rt_cmoveup_go        ; source below destination: copy from the end
        ldir
        jr      rt_move_end
rt_cmove:
        call    rt_move_args
        jr      z, rt_move_end
        ldir
        jr      rt_move_end
rt_cmoveup:
        call    rt_move_args
        jr      z, rt_move_end
rt_cmoveup_go:
        add     hl, bc
        dec     hl
        ex      de, hl
        add     hl, bc
        dec     hl
        ex      de, hl
        lddr
rt_move_end:
        ld      hl, (ix+6)
        lea     ix, ix+9
        ret
; BC = n, DE = dst, HL = src; Z when n = 0
rt_move_args:
        push    hl
        pop     bc
        ld      de, (ix+0)
        ld      hl, (ix+3)
; Z when BC = 0; keeps every register but F
rt_bc_zero:
        push    hl
        ld      hl, 0
        or      a
        adc     hl, bc
        pop     hl
        ret
rt_fill:
        ld      a, l
        ld      bc, (ix+0)
        ld      hl, (ix+3)
        call    rt_bc_zero
        jr      z, rt_fill_1
        ld      (hl), a
        dec     bc
        call    rt_bc_zero
        jr      z, rt_fill_1
        push    hl
        pop     de
        inc     de
        ldir
rt_fill_1:
        ld      hl, (ix+6)
        lea     ix, ix+9
        ret
