;! provides: rt_fcmp rt_fscmp
;! needs: rt_fs2_in
; f32's comparison, IEEE 754: (FCMP) ( r1 r2 -- n ) and (FSCMP) ( a -- n ), n = -1, 0 or 1 as r1
; is below, equal to or above r2, 2 if one is a NaN (-0 equals 0).
; rt_fcmp: BCDE = r2 (BC its high cell), BCDE' = r1 -> HL = n. Changes AF, BC, DE, HL and the
; alternate registers.
; rt_fscmp: HL = a, the cell that points at the float stack's top: r2 there, r1 under it,
; both left in place (fstack.asm's rt_fs2_in loads them).
rt_fscmp:
        call    rt_fs2_in
rt_fcmp:
        call    rt_fcmp_nan
        jr      c, rt_fcmp_un
        exx
        call    rt_fcmp_nan
        jr      c, rt_fcmp_un
        ld      a, b                    ; r1 zero?
        and     7Fh
        or      c
        or      d
        or      e
        exx
        jr      nz, rt_fcmp_1
        ld      a, b                    ; and r2?
        and     7Fh
        or      c
        or      d
        or      e
        jr      z, rt_fcmp_eq           ; 0 = -0
rt_fcmp_1:
        ld      a, b
        exx                             ; BCDE = r1
        xor     b
        jp      p, rt_fcmp_2            ; the same sign
        ld      a, b                    ; r1 negative: below
        jr      rt_fcmp_s
rt_fcmp_2:
        exx                             ; r2 on the stack, its high cell on top
        push    de
        push    bc
        exx
        pop     hl
        ld      a, b
        cp      h
        jr      nz, rt_fcmp_3
        ld      a, c
        cp      l
        jr      nz, rt_fcmp_3
        pop     hl
        ld      a, d
        cp      h
        jr      nz, rt_fcmp_4
        ld      a, e
        cp      l
        jr      nz, rt_fcmp_4
rt_fcmp_eq:
        ld      hl, 0
        ret
rt_fcmp_un:
        ld      hl, 2
        ret
rt_fcmp_3:
        pop     hl
rt_fcmp_4:                              ; C: r1's bits below r2's
        sbc     a, a
        xor     b                       ; negative numbers: the other way
; A's bit 7: -1, otherwise 1
rt_fcmp_s:
        add     a, a
        sbc     hl, hl
        ld      a, l
        or      1
        ld      l, a
        ret
; C if BCDE is a NaN: its bits, but the sign, above 7F800000h
rt_fcmp_nan:
        ld      a, b
        and     7Fh
        ld      h, a
        xor     a
        sub     e
        ld      a, 0
        sbc     a, d
        ld      a, 80h
        sbc     a, c
        ld      a, 7Fh
        sbc     a, h
        ret
