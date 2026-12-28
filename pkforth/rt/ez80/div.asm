;! provides: rt_udiv rt_sdivmod rt_umslmod rt_smrem rt_fmmod rt_slmod rt_starslmod rt_starslash
;! needs: rt_smul
; Division, 24 bits.
; rt_udiv: HL:IY / DE unsigned -> IY = quotient, HL = remainder; undefined when DE = 0 or
;   the quotient does not fit (as in Forth850). Uses A.
; rt_sdivmod: the same, signed, rounded toward zero. Uses A, BC.
; The others are the Forth words on the data stack (TOS in HL, the rest at IX):
;   UM/MOD SM/REM FM/MOD ( d n -- rem quot ), */MOD ( n1 n2 n3 -- rem quot ), */.
rt_udiv:
        ld      a, 24
rt_udiv_1:
        add     iy, iy
        adc     hl, hl
        jr      c, rt_udiv_3            ; 25 bits: certainly not below the divisor
        or      a
        sbc     hl, de
        jr      nc, rt_udiv_2
        add     hl, de
        jr      rt_udiv_4
rt_udiv_3:
        or      a
        sbc     hl, de
rt_udiv_2:
        inc     iy
rt_udiv_4:
        dec     a
        jr      nz, rt_udiv_1
        ret
rt_sdivmod:
        xor     a
        ld      (rt_sdivmod_s), a
        push    hl
        add     hl, hl
        pop     hl
        jr      nc, rt_sdivmod_1
        ld      a, 3                    ; quotient and remainder negative
        ld      (rt_sdivmod_s), a
        push    hl                      ; negate HL:IY
        push    iy
        pop     bc
        or      a
        sbc     hl, hl
        sbc     hl, bc
        push    hl
        pop     iy
        pop     bc
        ld      hl, 0
        sbc     hl, bc
rt_sdivmod_1:
        ex      de, hl
        push    hl
        add     hl, hl
        pop     hl
        jr      nc, rt_sdivmod_2
        ld      a, (rt_sdivmod_s)
        xor     1                       ; the quotient changes sign
        ld      (rt_sdivmod_s), a
        push    de
        ex      de, hl
        or      a
        sbc     hl, hl
        sbc     hl, de
        pop     de
rt_sdivmod_2:
        ex      de, hl
        call    rt_udiv
        ld      a, (rt_sdivmod_s)
        bit     1, a
        jr      z, rt_sdivmod_3
        ex      de, hl                  ; negate the remainder
        or      a
        sbc     hl, hl
        sbc     hl, de
rt_sdivmod_3:
        bit     0, a
        ret     z
        push    hl                      ; negate the quotient
        push    iy
        pop     de
        or      a
        sbc     hl, hl
        sbc     hl, de
        push    hl
        pop     iy
        pop     hl
        ret
rt_sdivmod_s:
        defb    0
rt_umslmod:
        ex      de, hl
        ld      hl, (ix+3)
        push    hl
        pop     iy
        ld      hl, (ix+0)
        call    rt_udiv
        jr      rt_div_out
rt_smrem:
        ex      de, hl
        ld      hl, (ix+3)
        push    hl
        pop     iy
        ld      hl, (ix+0)
        call    rt_sdivmod
rt_div_out:
        lea     ix, ix+3
        ld      (ix+0), hl
        push    iy
        pop     hl
        ret
; FM/MOD: floored. After SM/REM, when the remainder is non-zero and its sign differs from
; the divisor's: remainder + divisor, quotient - 1.
rt_fmmod:
        push    hl                      ; the divisor
        call    rt_smrem                ; HL = quotient, (IX+0) = remainder
        pop     de
        push    hl
        ld      hl, (ix+0)
        ld      bc, 0
        or      a
        adc     hl, bc                  ; Z: exact; S: the remainder is negative
        jr      z, rt_fmmod_1
        ld      a, 0
        jp      p, rt_fmmod_2
        dec     a                       ; A = FFh: negative
rt_fmmod_2:
        ex      de, hl
        push    hl
        add     hl, hl                  ; C = the divisor is negative
        pop     hl
        ex      de, hl
        adc     a, 0                    ; 0 when the signs are the same
        jr      z, rt_fmmod_1
        add     hl, de
        ld      (ix+0), hl
        pop     hl
        dec     hl
        ret
rt_fmmod_1:
        pop     hl
        ret
; n / m, in registers: DE = n, HL = m -> HL = quotient, DE = remainder. Uses A, IY.
;! speed
rt_slmod:
        push    bc
        ld      (ix-3), hl
        ld      (ix-6), de
        ld      a, (ix-4)
        ld      b, a                    ; bit 7: the sign of the remainder
        xor     (ix-1)
        ld      c, a                    ; bit 7: the sign of the quotient
        bit     7, b
        jr      z, rt_slmod_1
        push    hl                      ; DE = -DE
        or      a
        sbc     hl, hl
        sbc     hl, de
        ex      de, hl
        pop     hl
rt_slmod_1:
        ex      de, hl                  ; HL = n, DE = m
        bit     7, (ix-1)
        jr      z, rt_slmod_2
        push    hl
        or      a
        sbc     hl, hl
        sbc     hl, de
        ex      de, hl
        pop     hl
rt_slmod_2:
        ld      (ix-5), hl
        push    hl
        pop     iy
        ld      a, (ix-3)
        or      a                       ; (clears C)
        sbc     hl, hl
        or      a
        ld      a, 24
        jr      nz, rt_slmod_3
        ld      (ix-6), 0               ; below 65536: 16 steps are enough
        ld      iy, (ix-6)
        ld      a, 16
rt_slmod_3:
        call    rt_udiv_1
        ex      de, hl                  ; DE = remainder
        bit     7, b
        jr      z, rt_slmod_4
        or      a
        sbc     hl, hl
        sbc     hl, de
        ex      de, hl
rt_slmod_4:
        push    iy
        pop     hl
        bit     7, c
        pop     bc
        ret     z
        push    de                      ; HL = -HL
        ex      de, hl
        or      a
        sbc     hl, hl
        sbc     hl, de
        pop     de
        ret
;! size
rt_slmod:
        push    bc
        ex      de, hl
        push    hl
        pop     iy
        add     hl, hl
        sbc     hl, hl                  ; the sign, as the high cell
        call    rt_sdivmod
        ex      de, hl
        push    iy
        pop     hl
        pop     bc
        ret
;! end
rt_starslmod:
        push    hl                      ; n3
        ld      hl, (ix+0)
        ld      de, (ix+3)
        call    rt_smul                 ; HL:DE = n1 * n2
        push    de
        pop     iy
        pop     de
        call    rt_sdivmod
        lea     ix, ix+3
        ld      (ix+0), hl
        push    iy
        pop     hl
        ret
rt_starslash:
        call    rt_starslmod
        lea     ix, ix+3
        ret
