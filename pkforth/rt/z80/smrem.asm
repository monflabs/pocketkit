;! provides: rt_smrem rt_fmmod rt_sdiv
;! needs: rt_umdiv
; SM/REM: HL:BC / DE signed, rounded toward zero -> BC = quotient, HL = remainder.
; FM/MOD: the same, floored. Undefined when DE = 0 (as in Forth850). Keeps IX.
; rt_sdiv: BC / DE for single cells (/ MOD /MOD): sign-extends BC into HL first.
rt_sdiv:
        ld      a, b
        rla
        sbc     a, a
        ld      h, a
        ld      l, a
rt_smrem:
        ld      a, h
        xor     d
        push    af                      ; sign of the quotient (bit 7)
        ld      a, h
        push    af                      ; sign of the remainder = sign of the dividend
        bit     7, h
        jr      z, rt_smrem_1
        xor     a                       ; negate the dividend HL:BC
        sub     c
        ld      c, a
        ld      a, 0
        sbc     a, b
        ld      b, a
        ld      a, 0
        sbc     a, l
        ld      l, a
        ld      a, 0
        sbc     a, h
        ld      h, a
rt_smrem_1:
        bit     7, d
        jr      z, rt_smrem_2
        xor     a
        sub     e
        ld      e, a
        sbc     a, a
        sub     d
        ld      d, a
rt_smrem_2:
        call    rt_umdiv
        pop     af
        or      a
        jp      p, rt_smrem_3
        xor     a                       ; negate the remainder
        sub     l
        ld      l, a
        sbc     a, a
        sub     h
        ld      h, a
rt_smrem_3:
        pop     af
        or      a
        ret     p
        xor     a                       ; negate the quotient
        sub     c
        ld      c, a
        sbc     a, a
        sub     b
        ld      b, a
        ret

; FM/MOD: floored. After SM/REM, when the remainder is non-zero and its sign differs from
; the divisor's: remainder + divisor, quotient - 1.
; (Forth850 1.4 adjusts whenever the quotient is negative, which is wrong for exact
; divisions such as -4 2 FM/MOD; this follows the standard instead.)
rt_fmmod:
        push    de                      ; divisor
        call    rt_smrem
        pop     de
        ld      a, h
        or      l
        ret     z                       ; exact
        ld      a, h
        xor     d
        ret     p                       ; same signs
        add     hl, de                  ; remainder + divisor
        dec     bc                      ; quotient - 1
        ret
