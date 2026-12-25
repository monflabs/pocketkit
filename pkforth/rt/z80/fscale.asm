;! provides: rt_fscale
;! needs:
; F.SCALE ( r n -- ud flag ), for REPRESENT: |r| * 10^n rounded to the nearest, ties to even,
; and true if it was rounded up; 2^32 or more gives 2^32-1 and false. The steps of
; f32_scale10() in src/fmath.c, on the same 36-byte number rt_fsb (its lowest byte first):
; m * 2^(e2+n+152), times or divided by 125 and 5, then rounded at byte 19 (2^152).
; HL = n; on the stack: the return address, r's high cell, r's low cell. ud replaces r, and
; HL = the flag. Changes AF, BC, DE, HL and their shadow copies; keeps IX and IY.
rt_fscale:
        ld      a, h                    ; A = n, kept between -64 and 64
        add     a, a
        jr      c, rt_fscale_neg
        ld      a, h
        or      a
        ld      a, 64
        jr      nz, rt_fscale_n
        ld      a, l
        cp      65
        jr      c, rt_fscale_n
        ld      a, 64
        jr      rt_fscale_n
rt_fscale_neg:
        ld      a, h
        inc     a
        ld      a, -64
        jr      nz, rt_fscale_n
        ld      a, l
        cp      0C0h
        jr      nc, rt_fscale_n
        ld      a, -64
rt_fscale_n:
        ld      (rt_fsn), a
        ld      hl, rt_fsb              ; B := 0, and the sticky bit
        ld      b, 36
        xor     a
rt_fscale_clr:
        ld      (hl), a
        inc     hl
        djnz    rt_fscale_clr
        ld      (rt_fss), a
        ld      hl, 2
        add     hl, sp
        ld      e, (hl)
        inc     hl
        ld      d, (hl)                 ; DE = the high cell
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)                 ; BC = the low cell
        ld      a, e
        rla
        ld      a, d
        rla                             ; A = the exponent field
        res     7, e                    ; EBC = the fraction
        or      a
        jr      z, rt_fscale_sub
        set     7, e
        jr      rt_fscale_e
rt_fscale_sub:
        ld      a, e
        or      b
        or      c
        jp      z, rt_fscale_zero
        ld      a, 1                    ; a subnormal number: the exponent of the field 1
rt_fscale_e:
        ld      l, a                    ; HL = t = field - 150 + n = e2 + n
        ld      h, 0
        push    de
        ld      a, (rt_fsn)
        ld      e, a
        add     a, a
        sbc     a, a
        ld      d, a
        add     hl, de
        ld      de, -150
        add     hl, de
        ld      a, (rt_fsn)
        or      a
        jp      m, rt_fscale_s
        bit     7, h                    ; n >= 0 and t >= 32: 2^32 or more
        jr      nz, rt_fscale_s
        ld      a, h
        or      a
        jp      nz, rt_fscale_sat1
        ld      a, l
        cp      32
        jp      nc, rt_fscale_sat1
rt_fscale_s:
        ld      de, 152
        add     hl, de                  ; HL = s = t + 152
        pop     de
        bit     7, h
        jp      nz, rt_fscale_zero      ; s < 0: less than 1/2
        ld      a, l
        and     7                       ; A = s mod 8
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l                       ; L = s / 8, H = 0
        push    hl
        or      a
        jr      z, rt_fscale_put
rt_fscale_shl:
        sla     c
        rl      b
        rl      e
        rl      h
        dec     a
        jr      nz, rt_fscale_shl
rt_fscale_put:
        ld      d, h                    ; DEBC = m * 2^(s mod 8)
        pop     hl
        push    de
        ld      de, rt_fsb
        add     hl, de
        pop     de
        ld      (hl), c
        inc     hl
        ld      (hl), b
        inc     hl
        ld      (hl), e
        inc     hl
        ld      (hl), d
        ld      a, (rt_fsn)             ; A = |n|, the factors of 5 still to do
        or      a
        jp      p, rt_fscale_pass
        neg
rt_fscale_pass:
        or      a
        jr      z, rt_fscale_done
        ld      c, 125
        ld      b, 3
        sub     3
        jr      nc, rt_fscale_k3
        add     a, 2
        ld      c, 5
        ld      b, 1
rt_fscale_k3:
        ld      (rt_fsk), a
        ld      a, c
        ld      (rt_fsd), a
        ld      a, b
        ld      (rt_fst), a
        ld      a, (rt_fsn)
        or      a
        jp      m, rt_fscale_div
        exx                             ; B := B * 5^t: B' the carry, C' the count
        ld      bc, 36
        exx
        ld      de, rt_fsb
rt_fscale_m1:
        ld      a, (de)
        ld      l, a
        ld      h, 0
        ld      a, (rt_fst)
rt_fscale_m2:
        ld      b, h
        ld      c, l
        add     hl, hl
        add     hl, hl
        add     hl, bc
        dec     a
        jr      nz, rt_fscale_m2
        exx
        ld      a, b
        exx
        add     a, l
        ld      l, a
        jr      nc, rt_fscale_m3
        inc     h
rt_fscale_m3:
        ld      (de), a
        ld      a, h
        exx
        ld      b, a
        dec     c
        exx
        inc     de
        jr      nz, rt_fscale_m1
        call    rt_fscale_top
        jr      nz, rt_fscale_sat
        jr      rt_fscale_next
rt_fscale_div:
        exx                             ; B := B / D, from the top byte: C the remainder,
        ld      b, 36                   ; B' the count
        exx
        ld      hl, rt_fsb+35
        ld      a, (rt_fsd)
        ld      d, a
        ld      c, 0
rt_fscale_d1:
        ld      e, (hl)
        ld      b, 8
rt_fscale_d2:
        sla     e
        rl      c                       ; 2 * C + 1 < 256: C < D <= 125
        ld      a, c
        sub     d
        jr      c, rt_fscale_d3
        ld      c, a
        inc     e
rt_fscale_d3:
        djnz    rt_fscale_d2
        ld      (hl), e
        dec     hl
        exx
        dec     b
        exx
        jr      nz, rt_fscale_d1
        ld      a, c
        or      a
        jr      z, rt_fscale_next
        ld      (rt_fss), a
rt_fscale_next:
        ld      a, (rt_fsk)
        jp      rt_fscale_pass
rt_fscale_done:
        call    rt_fscale_top
        jr      nz, rt_fscale_sat
        ld      hl, rt_fsb              ; C := the bits under the half, or the sticky bit
        ld      b, 18
        ld      a, (rt_fss)
rt_fscale_r1:
        or      (hl)
        inc     hl
        djnz    rt_fscale_r1
        ld      c, a
        ld      a, (hl)                 ; byte 18: the half
        inc     hl
        add     a, a
        jr      nc, rt_fscale_out0
        or      c
        jr      nz, rt_fscale_up        ; more than a half
        bit     0, (hl)
        jr      z, rt_fscale_out0       ; a half, and the integer even
rt_fscale_up:
        ld      b, 4
rt_fscale_u1:
        inc     (hl)
        jr      nz, rt_fscale_u2
        inc     hl
        djnz    rt_fscale_u1
        jr      rt_fscale_sat           ; it was 2^32-1
rt_fscale_u2:
        ld      de, -1
        jr      rt_fscale_out
rt_fscale_sat1:
        pop     de
rt_fscale_sat:
        ld      a, 0FFh
        jr      rt_fscale_fill
rt_fscale_zero:
        xor     a
rt_fscale_fill:
        ld      hl, rt_fsb+19
        ld      (hl), a
        inc     hl
        ld      (hl), a
        inc     hl
        ld      (hl), a
        inc     hl
        ld      (hl), a
rt_fscale_out0:
        ld      de, 0
rt_fscale_out:                          ; bytes 19 to 22 replace r, DE = the flag
        ld      hl, 2
        add     hl, sp
        ld      a, (rt_fsb+21)
        ld      (hl), a
        inc     hl
        ld      a, (rt_fsb+22)
        ld      (hl), a
        inc     hl
        ld      a, (rt_fsb+19)
        ld      (hl), a
        inc     hl
        ld      a, (rt_fsb+20)
        ld      (hl), a
        ex      de, hl
        ret
rt_fscale_top:                          ; NZ: a byte at 2^184 or above is not 0
        ld      hl, rt_fsb+23
        ld      b, 13
        xor     a
rt_fscale_t1:
        or      (hl)
        inc     hl
        djnz    rt_fscale_t1
        or      a
        ret
rt_fsb: defs    36
rt_fsn: defb    0                       ; n, between -64 and 64
rt_fsk: defb    0                       ; the factors of 5 still to do
rt_fsd: defb    0                       ; the divisor of a pass: 125 or 5
rt_fst: defb    0                       ; a pass's factors of 5: 3 or 1
rt_fss: defb    0                       ; the sticky bit: a remainder was not 0
