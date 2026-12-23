;! provides: rt_lshift rt_rshift rt_twoslash
;! needs:
; LSHIFT RSHIFT ( x u -- x' ): 0 when u >= 24. 2/ ( x -- x' ): arithmetic. A right shift
; goes byte by byte through memory, on the return stack.
rt_lshift:
        ex      de, hl
        ld      hl, (ix+0)
        lea     ix, ix+3
        call    rt_shift_count
        ret     z
rt_lshift_1:
        add     hl, hl
        dec     a
        jr      nz, rt_lshift_1
        ret
rt_rshift:
        ex      de, hl
        ld      hl, (ix+0)
        lea     ix, ix+3
        call    rt_shift_count
        ret     z
        push    hl
        ld      iy, 0
        add     iy, sp
rt_rshift_1:
        srl     (iy+2)
        rr      (iy+1)
        rr      (iy+0)
        dec     a
        jr      nz, rt_rshift_1
        pop     hl
        ret
; A = DE when DE < 24 (Z when 0), else HL = 0, Z, and the caller returns
rt_shift_count:
        push    hl
        ld      hl, 23
        or      a
        sbc     hl, de
        pop     hl
        jr      c, rt_shift_zero
        ld      a, e
        or      a
        ret
rt_shift_zero:
        or      a
        sbc     hl, hl                  ; Z
        ret
rt_twoslash:
        push    hl
        ld      iy, 0
        add     iy, sp
        sra     (iy+2)
        rr      (iy+1)
        rr      (iy+0)
        pop     hl
        ret
