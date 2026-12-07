;! provides: rt_umdiv
;! needs:
; UM/MOD: HL:BC / DE -> BC = quotient, HL = remainder (unsigned; undefined when DE = 0
; or the quotient overflows, as in Forth850). Keeps IX. Uses A, DE.
; Algorithm from Forth850 v1.4 (UM/MOD), (c) 2022 Robert van Engelen, BSD 3-Clause.
rt_umdiv:
        xor     a
        sub     e
        ld      e, a
        sbc     a, a
        sub     d
        ld      d, a                    ; DE = -divisor
        ld      a, b                    ; A:C = low dividend
        ld      b, 16
        sla     c
        rla
rt_umdiv_1:
        adc     hl, hl
        jr      c, rt_umdiv_3
        add     hl, de
        jr      c, rt_umdiv_2
        sbc     hl, de                  ; undo, no carry
rt_umdiv_2:
        rl      c
        rla
        djnz    rt_umdiv_1
        ld      b, a                    ; BC = quotient
        ret
rt_umdiv_3:
        add     hl, de
        scf
        jr      rt_umdiv_2
