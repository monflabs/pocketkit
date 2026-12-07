;! provides: rt_lshift rt_rshift
;! needs:
; LSHIFT / RSHIFT: HL shifted by E bits (0 when E >= 16). Keep IX.
rt_lshift:
        ld      a, e
        cp      16
        jr      nc, rt_shift_zero
        or      a
        ret     z
rt_lshift_1:
        add     hl, hl
        dec     a
        jr      nz, rt_lshift_1
        ret
rt_rshift:
        ld      a, e
        cp      16
        jr      nc, rt_shift_zero
        or      a
        ret     z
rt_rshift_1:
        srl     h
        rr      l
        dec     a
        jr      nz, rt_rshift_1
        ret
rt_shift_zero:
        ld      hl, 0
        ret
