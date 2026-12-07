;! provides: rt_mul
;! needs:
; *: HL = HL * DE (low 16 bits; same for signed and unsigned). Keeps IX. Uses A, BC, DE.
rt_mul:
        ld      b, h
        ld      c, l                    ; BC = multiplicand
        ld      hl, 0
        ld      a, 16
rt_mul_1:
        add     hl, hl
        sla     e
        rl      d                       ; next multiplier bit, most significant first
        jr      nc, rt_mul_2
        add     hl, bc
rt_mul_2:
        dec     a
        jr      nz, rt_mul_1
        ret
