;! provides: rt_m_fm_4 rt_m_fm_b rt_m_fm_e1 rt_m_fm_e2 rt_m_fm_go rt_m_fm_k1 rt_m_fm_k2 rt_m_fm_k3 rt_m_fm_k4 rt_m_fm_s1 rt_m_fm_sp rt_m_fm_spx rt_m_fm_x1 rt_m_fm_xi rt_m_fm_yi rt_m_fmul
;! needs: rt_m_fcls2 rt_m_fnorm rt_m_packx rt_m_retnan rt_m_sinf rt_m_szero
; The Z80's routine (rt/z80/fmath_fmul.asm) in ADL mode: its 16-bit ADD, ADC and SBC HL,rr take
; the .SIL suffix, which keeps their carry out of bit 15.
; Floating point, IEEE 754 binary32 complete (see fmath_pack.asm): F* (rt_m_fmul: BCDE * BCDE').
; The significands X (CDE) and Y (CDE') are multiplied by the bytes of Y, from the lowest:
; the byte in B, the product's high 24 bits in AHL, 8 steps (shift AHLB right, add X if the
; bit that left B is 1) leave in B the product's next byte. After the 24 steps, the carry and
; AHLB are the top 33 bits of 2 * X * Y, and the two bytes under them (kept in D' and E')
; are only its sticky bit.
; A float in BCDE (B: the sign and the exponent's top), the second in BCDE'. Uses AF, BC,
; DE, HL and their shadow copies; keeps IX and IY. src/fmath.c gives the same bits.

;------------------------------------------------------------------ multiply

rt_m_fmul:
        ld      a,c             ; x's exponent field
        rla
        ld      a,b
        rla
        ld      h,a
        dec     a
        cp      254
        jp      nc,rt_m_fm_sp   ; 0 or 255: zero, subnormal, infinite, NaN
        exx
        ld      a,c
        rla
        ld      a,b
        rla
        ld      h,a
        dec     a
        cp      254
        jp      nc,rt_m_fm_spx
        set     7,c             ; the implicit bits
        ld      a,b
        exx
        set     7,c
        xor     b
        exx
        ld      b,a             ; B' = the sign
        ld      a,h
        exx
        add     a,h             ; HL = x's exponent + y's - 127
        ld      l,a
        ld      a,0
        adc     a,a
        ld      h,a
        ld      a,l
        sub     127
        ld      l,a
        jr      nc,rt_m_fm_x1
        dec     h
rt_m_fm_x1:
        push    hl
rt_m_fm_go:                     ; X in CDE, Y in CDE', B' the sign; the exponent on the stack
        exx
        ld      a,e
        exx
        ld      b,a             ; Y's low byte
        xor     a
        ld      h,a
        ld      l,a
        call    rt_m_fm_b
        push    bc              ; B: the product's first byte, to E'; Y's next to B
        exx
        pop     hl
        ld      e,h
        ld      h,d
        push    hl
        exx
        pop     bc
        call    rt_m_fm_b
        push    bc              ; the second byte, to D'; Y's high byte to B
        exx
        pop     hl
        ld      d,h
        ld      h,c
        push    hl
        exx
        pop     bc
        call    rt_m_fm_b
        ld      c,0             ; cf: 2XY >= 2^48, one bit right
        jr      nc,rt_m_fm_e1
        rra
        rr      h
        rr      l
        rr      b
        inc     c
rt_m_fm_e1:
        ld      e,a
        ld      a,0
        rla                     ; the bit that left B
        exx
        or      d
        or      e
        ld      l,b             ; L' = the sign, for rt_m_packx
        exx
        jr      z,rt_m_fm_e2
        set     0,b             ; B: the guard byte with the sticky bit
rt_m_fm_e2:
        ld      a,c
        ld      c,b
        ld      b,e
        ld      e,a
        ld      d,0
        ex      (sp),hl
        add.sil hl,de           ; the exponent, plus 1 after a shift
        ex      de,hl
        pop     hl
        ld      a,b
        jp      rt_m_packx

rt_m_fm_b:                      ; 8 steps: rt_m_fm_4, and rt_m_fm_4 again as it returns
        call    rt_m_fm_4
rt_m_fm_4:
        rra
        rr      h
        rr      l
        rr      b
        jr      nc,rt_m_fm_k1
        add.sil hl,de
        adc     a,c
rt_m_fm_k1:
        rra
        rr      h
        rr      l
        rr      b
        jr      nc,rt_m_fm_k2
        add.sil hl,de
        adc     a,c
rt_m_fm_k2:
        rra
        rr      h
        rr      l
        rr      b
        jr      nc,rt_m_fm_k3
        add.sil hl,de
        adc     a,c
rt_m_fm_k3:
        rra
        rr      h
        rr      l
        rr      b
        jr      nc,rt_m_fm_k4
        add.sil hl,de
        adc     a,c
rt_m_fm_k4:
        ret

rt_m_fm_spx:
        exx
rt_m_fm_sp:                     ; zero, subnormal, infinite or NaN
        call    rt_m_fcls2
        ld      a,l
        cp      4
        jp      z,rt_m_retnan
        exx
        ld      a,l
        exx
        cp      4
        jp      z,rt_m_retnan
        cp      3
        jr      z,rt_m_fm_yi
        ld      a,l
        cp      3
        jr      z,rt_m_fm_xi
        or      a
        jp      z,rt_m_szero
        exx
        ld      a,l
        exx
        or      a
        jp      z,rt_m_szero
        ld      a,b             ; finite and not zero: the significands normalized
        exx
        xor     b
        ld      b,a             ; B' = the sign
        call    rt_m_fnorm
        push    hl
        exx
        call    rt_m_fnorm
        ld      a,l
        ld      b,h
        pop     hl
        add     a,l
        ld      l,a
        ld      a,b
        adc     a,h
        ld      h,a
        ld      a,l
        sub     127
        ld      l,a
        jr      nc,rt_m_fm_s1
        dec     h
rt_m_fm_s1:
        push    hl
        jp      rt_m_fm_go
rt_m_fm_yi:                     ; y infinite
        ld      a,l
        or      a
        jp      z,rt_m_retnan   ; 0 * inf
        jp      rt_m_sinf
rt_m_fm_xi:
        exx
        ld      a,l
        exx
        or      a
        jp      z,rt_m_retnan
        jp      rt_m_sinf
