;! provides: rt_m_fa_a1 rt_m_fa_ar rt_m_fa_b1 rt_m_fa_bi rt_m_fa_bl rt_m_fa_by rt_m_fa_cmp rt_m_fa_far rt_m_fa_go rt_m_fa_n0 rt_m_fa_n1 rt_m_fa_nb rt_m_fa_nl rt_m_fa_sp rt_m_fa_sub rt_m_fa_c0 rt_m_fa_rx rt_m_fa_ry rt_m_fa_sx rt_m_fa_sy rt_m_fa_x0 rt_m_fa_y rt_m_fa_y0 rt_m_fa_zero rt_m_fadd rt_m_fsubx rt_m_fsuby
;! needs: rt_m_fcls2 rt_m_retnan rt_m_rnd
; The Z80's routine (rt/z80/fmath_fadd.asm) in ADL mode: its 16-bit ADD, ADC and SBC HL,rr take
; the .SIL suffix, which keeps their carry out of bit 15.
; Floating point, IEEE 754 binary32 complete (see fmath_pack.asm): F+ and F- (rt_m_fadd: BCDE + BCDE', rt_m_fsuby: BCDE' - BCDE, rt_m_fsubx: BCDE - BCDE').
; Both operands are unpacked (exponent, 24-bit significand, sign), and the one of larger
; magnitude, L, is kept: the other, S, is shifted right to L's exponent, with a guard byte
; whose bit 0 holds the bits shifted out of it (sticky), then added to L or subtracted from
; it, which cannot go below 0. rt_m_rnd rounds the result.
; A float in BCDE (B: the sign and the exponent's top), the second in BCDE'. Uses AF, BC,
; DE, HL and their shadow copies; keeps IX and IY. src/fmath.c gives the same bits.

;------------------------------------------------------------------ add, subtract

rt_m_fsubx:
        exx
rt_m_fsuby:
        ld      a,b
        xor     80h
        ld      b,a
rt_m_fadd:                      ; unpacked: B = the exponent (1 for 0 and the subnormal
        ld      l,b             ; numbers), CDE = the significand, L bit 7 = the sign
        ld      a,c
        rla
        ld      a,b
        rla
        ld      b,a
        inc     a
        jp      z,rt_m_fa_sx    ; x infinite or NaN
        dec     a
        jr      z,rt_m_fa_x0
        set     7,c
        jr      rt_m_fa_y
rt_m_fa_x0:
        inc     b
rt_m_fa_y:
        exx
        ld      l,b
        ld      a,c
        rla
        ld      a,b
        rla
        ld      b,a
        inc     a
        jp      z,rt_m_fa_sy    ; y infinite or NaN
        dec     a
        jr      z,rt_m_fa_y0
        set     7,c
        jr      rt_m_fa_c0
rt_m_fa_y0:
        inc     b
rt_m_fa_c0:
        ld      a,b             ; |y| against |x|: the exponents, then the significands
        exx
        cp      b
        jr      nz,rt_m_fa_cmp
        exx
        ld      a,c
        exx
        cp      c
        jr      nz,rt_m_fa_cmp
        exx
        ld      a,d
        exx
        cp      d
        jr      nz,rt_m_fa_cmp
        exx
        ld      a,e
        exx
        cp      e
rt_m_fa_cmp:                    ; x active; cf: |y| < |x|, then y is S
        jr      nc,rt_m_fa_go
        exx
rt_m_fa_go:                     ; S active, L in the other bank
        exx
        push    bc              ; L's exponent and significand
        push    de
        ld      a,l
        exx
        xor     l               ; bit 7: the signs differ
        ex      af,af'
        exx
        ld      a,b
        exx
        sub     b               ; the exponents' difference
        cp      26
        jp      nc,rt_m_fa_far
        ld      b,a
        ld      h,0             ; S's guard byte
rt_m_fa_by:                     ; S right by bytes
        ld      a,b
        sub     8
        jr      c,rt_m_fa_bi
        ld      b,a
        ld      a,h
        ld      h,e
        ld      e,d
        ld      d,c
        ld      c,0
        or      a
        jr      z,rt_m_fa_by
        set     0,h             ; a byte that was not 0 went out
        jr      rt_m_fa_by
rt_m_fa_bi:                     ; then by bits
        inc     b
        dec     b
        jr      z,rt_m_fa_ar
rt_m_fa_bl:
        srl     c
        rr      d
        rr      e
        rr      h
        jr      nc,rt_m_fa_b1
        set     0,h
rt_m_fa_b1:
        djnz    rt_m_fa_bl
rt_m_fa_ar:                     ; S = CDE.H; on the stack L's DE, then its BC
        ex      af,af'
        rla
        jr      c,rt_m_fa_sub
        ld      a,c             ; L + S
        ex      (sp),hl
        add.sil hl,de
        pop     de              ; D = the guard byte
        pop     bc              ; B = the exponent
        adc     a,c
        jp      nc,rt_m_rnd
        rra                     ; 2^24 or more: one bit right
        rr      h
        rr      l
        rr      d
        jr      nc,rt_m_fa_a1
        set     0,d
rt_m_fa_a1:
        inc     b
        jp      rt_m_rnd
rt_m_fa_sub:                    ; L - S
        xor     a
        sub     h
        ld      b,a             ; the guard byte
        ld      a,c
        ex      (sp),hl
        sbc.sil hl,de
        ld      d,b
        ld      e,a
        pop     bc
        pop     bc              ; B = the exponent
        ld      a,c
        sbc     a,e
        ld      c,a
        or      h
        or      l
        or      d
        jr      z,rt_m_fa_zero  ; x - x = +0
        ld      a,c
rt_m_fa_nb:                     ; normalize, down to the exponent 1: by bytes
        or      a
        jr      nz,rt_m_fa_nl
        ld      a,b
        cp      9
        jr      c,rt_m_fa_n0
        sub     8
        ld      b,a
        ld      a,h
        ld      h,l
        ld      l,d
        ld      d,0
        jr      rt_m_fa_nb
rt_m_fa_n0:
        xor     a
rt_m_fa_nl:                     ; then by bits
        or      a
        jp      m,rt_m_rnd
        dec     b
        jr      z,rt_m_fa_n1
        sla     d
        adc.sil hl,hl
        rla
        jr      rt_m_fa_nl
rt_m_fa_n1:
        inc     b
        jp      rt_m_rnd
rt_m_fa_zero:
        ld      b,a
        ld      c,a
        ld      d,a
        ld      e,a
        ret
rt_m_fa_far:                    ; S under a quarter of L's last unit: L
        pop     hl
        pop     bc
        ld      a,c
        ld      d,0
        jp      rt_m_rnd

rt_m_fa_sy:                     ; y infinite or NaN: y, then x, packed again
        ld      b,l
        exx
        bit     7,c             ; C's bit 7 is the exponent field's bit 0
        jr      z,rt_m_fa_sx
        res     7,c
        bit     0,b
        jr      z,rt_m_fa_sx
        set     7,c
rt_m_fa_sx:
        ld      b,l
rt_m_fa_sp:                     ; an infinity or a NaN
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
        jr      nz,rt_m_fa_rx   ; y finite: x is infinite
        ld      a,l
        cp      3
        jr      nz,rt_m_fa_ry   ; only y
        ld      a,b             ; both: NaN if their signs differ
        exx
        xor     b
        exx
        jp      m,rt_m_retnan
rt_m_fa_rx:
        ret
rt_m_fa_ry:
        exx
        ret
