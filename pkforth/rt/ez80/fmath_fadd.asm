;! provides: rt_m_fa_1 rt_m_fa_a2 rt_m_fa_add rt_m_fa_b2 rt_m_fa_bi rt_m_fa_bl rt_m_fa_by rt_m_fa_dif rt_m_fa_far rt_m_fa_go rt_m_fa_j2 rt_m_fa_jam rt_m_fa_nl rt_m_fa_nz rt_m_fa_pos rt_m_fa_prep rt_m_fa_retx rt_m_fa_rety rt_m_fa_s1 rt_m_fa_s2 rt_m_fa_sp rt_m_fa_spa rt_m_fa_xz rt_m_fa_zero rt_m_fadd rt_m_fp_s rt_m_fsubx rt_m_fsuby
;! needs: rt_m_fcls2 rt_m_retnan rt_m_rnd
; The Z80's routine (rt/z80/fmath_fadd.asm) in ADL mode: its 16-bit ADD, ADC and SBC HL,rr take
; the .SIL suffix, which keeps their carry out of bit 15.
; Floating point, IEEE 754 binary32 complete (see fmath_pack.asm): F+ and F- (rt_m_fadd: BCDE + BCDE', rt_m_fsuby: BCDE' - BCDE).
; The loops are those of Forth850 v1.4's mathr.asm, (c) 2022 Robert van Engelen,
; BSD 3-Clause (rt/z80/ext/forth850/).
; A float in BCDE (B: the sign and the exponent's top), the second in BCDE'. Uses AF, BC,
; DE, HL and their shadow copies; keeps IX and IY. src/fmath.c gives the same bits.

;------------------------------------------------------------------ add, subtract

rt_m_fsubx:
        exx
rt_m_fsuby:
        ld      a,b
        xor     80h
        ld      b,a
rt_m_fadd:
        ld      h,b
        ld      l,c
        add.sil hl,hl           ; h = exponent of x
        ld      a,h
        inc     a
        cp      2
        jp      c,rt_m_fa_sp         ; x is 0, subnormal, inf or NaN
        exx
        ld      h,b
        ld      l,c
        add.sil hl,hl           ; h' = exponent of y
        ld      a,h
        inc     a
        cp      2
        jp      c,rt_m_fa_spa
        ld      a,h
        exx
        sub     h               ; Ey - Ex
        jr      nc,rt_m_fa_1         ; x (active) is the smaller
        neg
        exx                     ; y (active) is the smaller
rt_m_fa_1:   cp      26
        jp      nc,rt_m_fa_far
        set     7,c             ; implicit bits
        exx
        set     7,c
        exx
        ; active: the smaller operand S (B = its sign byte); the other: L (H = its exponent)
        ; a = difference of the exponents (0..25)
rt_m_fa_go:  ld      l,a
        ld      a,b
        exx
        xor     b               ; a bit 7: the signs differ
        ld      l,b             ; L.l: sign of the result
        ld      b,h             ; L.b: exponent of the result
        exx
        push    af
        ld      a,l
        ld      hl,0            ; h: guard byte of S, l: sticky
rt_m_fa_by:  cp      8               ; shift S right by bytes
        jr      c,rt_m_fa_bi
        ld      b,a
        ld      a,l
        or      h
        ld      l,a
        ld      h,e
        ld      e,d
        ld      d,c
        ld      c,0
        ld      a,b
        sub     8
        jr      rt_m_fa_by
rt_m_fa_bi:  or      a               ; then by bits
        jr      z,rt_m_fa_jam
        ld      b,a
rt_m_fa_bl:  srl     c
        rr      d
        rr      e
        rr      h
        jr      nc,rt_m_fa_b2
        set     0,l
rt_m_fa_b2:  djnz    rt_m_fa_bl
rt_m_fa_jam: ld      a,l
        or      a
        jr      z,rt_m_fa_j2
        set     0,h             ; sticky into the guard byte's bit 0
rt_m_fa_j2:  exx
        ld      a,l
        exx
        ld      l,a             ; S.l: sign of the result (for pack)
        pop     af
        ld      b,a             ; S.b bit 7: the signs differ
        rla
        jr      nc,rt_m_fa_add
        xor     a               ; signs differ: negate S (cdeh)
        sub     h
        ld      h,a
        ld      a,0
        sbc     a,e
        ld      e,a
        ld      a,0
        sbc     a,d
        ld      d,a
        ld      a,0
        sbc     a,c
        ld      c,a
rt_m_fa_add: ld      a,h
        ex      af,af'          ; a' = guard
        ld      a,c
        push    de
        exx                     ; L
        pop     hl
        add.sil hl,de
        adc     a,c             ; ahl = L + S
        ex      af,af'
        ld      d,a             ; d = guard
        ex      af,af'
        exx
        bit     7,b
        exx
        jr      nz,rt_m_fa_dif
        jp      nc,rt_m_rnd          ; same signs
        rra                     ; carry: shift right
        rr      h
        rr      l
        rr      d
        jr      nc,rt_m_fa_a2
        set     0,d
rt_m_fa_a2:  inc     b
        jp      rt_m_rnd
rt_m_fa_dif: jr      c,rt_m_fa_pos        ; L - S >= 0
        ld      c,a             ; negative (equal exponents): negate, other sign
        xor     a
        sub     d
        ld      d,a
        ld      a,0
        sbc     a,l
        ld      l,a
        ld      a,0
        sbc     a,h
        ld      h,a
        ld      a,0
        sbc     a,c
        exx
        rl      l
        ccf
        rr      l
        exx
rt_m_fa_pos: ld      c,a
        or      h
        or      l
        or      d
        jr      z,rt_m_fa_zero       ; x - x = +0
        ld      a,c
rt_m_fa_nl:  or      a               ; normalize, down to exponent 1
        jp      m,rt_m_rnd
        dec     b
        jr      z,rt_m_fa_nz
        sla     d
        adc.sil hl,hl
        rla
        jr      rt_m_fa_nl
rt_m_fa_nz:  inc     b
        jp      rt_m_rnd
rt_m_fa_zero: ld     b,a
        ld      c,a
        ld      d,a
        ld      e,a
        ret
rt_m_fa_far: exx                     ; the smaller is below half an ulp: the larger
        ret

rt_m_fa_spa: exx
rt_m_fa_sp:  call    rt_m_fcls2
        ld      a,l
        cp      4
        jp      z,rt_m_retnan
        exx
        ld      a,l
        exx
        cp      4
        jp      z,rt_m_retnan
        cp      3
        jr      nz,rt_m_fa_s1
        ld      a,l             ; y infinite
        cp      3
        jr      nz,rt_m_fa_rety
        ld      a,b
        exx
        xor     b
        exx
        jp      m,rt_m_retnan        ; inf - inf
rt_m_fa_rety: exx
        or      a
        ret
rt_m_fa_s1:  ld      a,l
        cp      3
        jr      z,rt_m_fa_retx
        or      a
        jr      z,rt_m_fa_xz
        exx
        ld      a,l
        exx
        or      a
        jr      z,rt_m_fa_retx
        call    rt_m_fa_prep         ; subnormal: exponent 1, no implicit bit
        exx
        call    rt_m_fa_prep
        ld      a,h
        exx
        sub     h
        jr      nc,rt_m_fa_s2
        neg
        exx
rt_m_fa_s2:  cp      26
        jp      c,rt_m_fa_go
        exx                     ; the larger is normal: its bit 7 of C back
        res     7,c
        bit     0,h
        jr      z,rt_m_fa_retx
        set     7,c
rt_m_fa_retx: or     a
        ret
rt_m_fa_xz:  exx
        ld      a,l
        exx
        or      a
        jr      nz,rt_m_fa_rety
        ld      a,b             ; 0 + 0: -0 only if both are
        exx
        and     b
        exx
        and     80h
        ld      b,a
        ld      c,0
        ld      d,c
        ld      e,c
        ret
rt_m_fa_prep: ld     a,l
        dec     a
        jr      z,rt_m_fp_s
        set     7,c
        ret
rt_m_fp_s:   ld      h,1
        ret
