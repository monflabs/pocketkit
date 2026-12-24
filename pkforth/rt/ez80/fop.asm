;! provides: rt_fplus rt_fminus rt_fstar rt_fslash rt_ftrunc rt_floor rt_fround rt_dtof rt_ftod rt_fop_ret
;! needs: rt_m_fadd rt_m_fsuby rt_m_fmul rt_m_fdivy rt_m_ftrunc rt_m_ffloor rt_m_fround rt_m_it_pos rt_m_rnd rt_dneg_hlde rt_throw
; The float words on the eZ80: IEEE 754 binary32 in two cells, the high 16 bits sign-extended
; on top (HL), the low 16 bits under it, computed by the Z80's routines (fmath_*.asm, a float
; in BCDE, the second in BCDE'). The memory below IX is scratch.
; F+ F- F* F/ ( r1 r2 -- r3 ): HL = r2's high cell, (IX+0) its low cell, (IX+3) and (IX+6) r1's.
rt_fplus:
        ld      iy, rt_m_fadd
        jr      rt_fop2
rt_fminus:
        ld      iy, rt_m_fsuby          ; y - x: r1 - r2
        jr      rt_fop2
rt_fstar:
        ld      iy, rt_m_fmul
        jr      rt_fop2
rt_fslash:
        ld      iy, rt_m_fdivy          ; y / x: r1 / r2
rt_fop2:
        ld      b, h
        ld      c, l
        ld      de, (ix+0)              ; BCDE = x = r2
        exx
        ld      bc, (ix+3)
        ld      de, (ix+6)              ; BCDE' = y = r1
        exx
        lea     ix, ix+6
        call    rt_fop_iy
; the result BCDE as the TOS: HL = its high cell, (IX+0) its low cell
rt_fop_ret:
        ld      (ix+0), e
        ld      (ix+1), d
        ld      (ix+2), 0
        ld      a, b
        rla
        sbc     hl, hl                  ; 0 or -1, 24 bits
        ld      h, b
        ld      l, c
        ret
rt_fop_iy:
        jp      (iy)

; FTRUNC FLOOR FROUND ( r1 -- r2 )
rt_ftrunc:
        ld      iy, rt_m_ftrunc
        jr      rt_fop1
rt_floor:
        ld      iy, rt_m_ffloor
        jr      rt_fop1
rt_fround:
        ld      iy, rt_m_fround
rt_fop1:
        ld      b, h
        ld      c, l
        ld      de, (ix+0)
        call    rt_fop_iy
        jp      rt_fop_ret

; D>F ( d -- r ), rounded to the nearest: d's 48 bits, HL the high cell, (IX+0) the low one
rt_dtof:
        ld      de, (ix+0)
        xor     a
        push    hl
        add     hl, hl
        pop     hl
        jr      nc, rt_dtof_1
        call    rt_dneg_hlde            ; the magnitude
        ld      a, 80h
rt_dtof_1:
        exx
        ld      l, a                    ; l' bit 7: the sign, for rt_m_rnd
        exx
        ld      (ix-6), de              ; its bytes at IX-6 (low) .. IX-1 (high)
        ld      (ix-3), hl
        ld      h, 174                  ; the exponent of bit 31 of BCDE, from bit 47
        ld      a, (ix-1)
        or      a
        jr      nz, rt_dtof_2
        ld      h, 166                  ; from bit 39
        ld      a, (ix-2)
        or      a
        jr      z, rt_dtof_small
        ld      b, a
        ld      c, (ix-3)
        ld      d, (ix-4)
        ld      e, (ix-5)
        ld      a, (ix-6)               ; the bits below E: a sticky bit
        jr      rt_dtof_3
rt_dtof_2:
        ld      b, a
        ld      c, (ix-2)
        ld      d, (ix-3)
        ld      e, (ix-4)
        ld      a, (ix-5)
        or      (ix-6)
rt_dtof_3:
        ld      l, a                    ; L: non-zero when something is below E
rt_dtof_4:
        bit     7, b                    ; B is not zero: normalise
        jr      nz, rt_dtof_5
        sla     e
        rl      d
        rl      c
        rl      b
        dec     h
        jr      rt_dtof_4
rt_dtof_5:
        ld      a, l
        or      a
        jr      z, rt_dtof_6
        set     0, e                    ; sticky, under the guard byte's round bit
rt_dtof_6:
        ld      a, h                    ; as rt_m_itof: the significand BCD, the guard byte E
        ld      h, c
        ld      l, d
        ld      d, e
        ld      e, a
        ld      a, b
        ld      b, e
        call    rt_m_rnd
        jp      rt_fop_ret
rt_dtof_small:                          ; 32 bits at most: rt_m_itof's magnitude path
        ld      b, (ix-3)
        ld      c, (ix-4)
        ld      d, (ix-5)
        ld      e, (ix-6)
        ld      a, b
        or      c
        or      d
        or      e
        jp      z, rt_fop_ret           ; 0 -> +0
        call    rt_m_it_pos
        jp      rt_fop_ret

; F>D ( r -- d ): toward zero, to 48 bits; THROW -11 when r is NaN, infinite or out of range
rt_ftod:
        ld      de, (ix+0)
        ld      b, h                    ; B bit 7: the sign
        ld      a, l
        or      80h
        ld      (ix-1), a               ; the significand at IX-3 .. IX-1
        ld      (ix-2), d
        ld      (ix-3), e
        add.sil hl, hl
        ld      a, h                    ; the exponent
        cp      127
        jr      c, rt_ftod_zero         ; |r| < 1
        cp      175
        jr      nc, rt_ftod_err         ; 2^48 or more, infinite or NaN
        sub     150
        jr      nc, rt_ftod_left
        neg                             ; shift right 1-23 bits
rt_ftod_r:
        srl     (ix-1)
        rr      (ix-2)
        rr      (ix-3)
        dec     a
        jr      nz, rt_ftod_r
rt_ftod_left:
        ld      de, (ix-3)              ; HL:DE = the significand
        ld      hl, 0
        or      a
        jr      z, rt_ftod_2
rt_ftod_1:
        ex      de, hl                  ; times 2^(e-150): 1-24 bits
        add     hl, hl
        ex      de, hl
        adc     hl, hl
        dec     a
        jr      nz, rt_ftod_1
rt_ftod_2:
        push    hl
        add     hl, hl                  ; cf: 2^47 or more
        pop     hl
        jr      nc, rt_ftod_3
        bit     7, b
        jr      z, rt_ftod_err
        ld      (ix-3), de              ; only -2^47 fits: HL = 800000h, DE = 0
        ld      a, (ix-1)
        or      (ix-2)
        or      (ix-3)
        jr      nz, rt_ftod_err
        ld      (ix-3), hl
        ld      a, (ix-1)
        xor     80h
        or      (ix-2)
        or      (ix-3)
        jr      nz, rt_ftod_err
        jr      rt_ftod_4
rt_ftod_3:
        bit     7, b
        call    nz, rt_dneg_hlde
rt_ftod_4:
        ld      (ix+0), de
        ret
rt_ftod_zero:
        ld      hl, 0
        ld      (ix+0), hl
        ret
rt_ftod_err:
        ld      hl, -11
        jp      rt_throw
