;! provides: rt_m_fm_core rt_m_fm_e rt_m_fm_l rt_m_fm_n rt_m_fm_nc rt_m_fm_s2 rt_m_fm_s3 rt_m_fm_sp rt_m_fm_spa rt_m_fm_st rt_m_fm_xi rt_m_fm_yi rt_m_fmul
;! needs: rt_m_fcls2 rt_m_fnorm rt_m_packx rt_m_retnan rt_m_sinf rt_m_szero
; The Z80's routine (rt/z80/fmath_fmul.asm) in ADL mode: its 16-bit ADD, ADC and SBC HL,rr take
; the .SIL suffix, which keeps their carry out of bit 15.
; Floating point, IEEE 754 binary32 complete (see fmath_pack.asm): F* (rt_m_fmul: BCDE * BCDE').
; The loops are those of Forth850 v1.4's mathr.asm, (c) 2022 Robert van Engelen,
; BSD 3-Clause (rt/z80/ext/forth850/).
; A float in BCDE (B: the sign and the exponent's top), the second in BCDE'. Uses AF, BC,
; DE, HL and their shadow copies; keeps IX and IY. src/fmath.c gives the same bits.

;------------------------------------------------------------------ multiply

rt_m_fmul:
        ld      h,b
        ld      l,c
        add.sil hl,hl
        ld      a,h
        inc     a
        cp      2
        jp      c,rt_m_fm_sp
        exx
        ld      h,b
        ld      l,c
        add.sil hl,hl
        ld      a,h
        inc     a
        cp      2
        jp      c,rt_m_fm_spa
        set     7,c
        ld      a,b
        exx
        set     7,c
        xor     b
        ex      af,af'          ; a' = sign
        ld      a,h             ; Ex
        exx
        add     a,h             ; + Ey
        ld      l,a
        ld      a,0
        adc     a,a
        ld      h,a
        ld      a,l
        sub     7Fh
        ld      l,a
        jr      nc,rt_m_fm_e
        dec     h
rt_m_fm_e:   ex      af,af'
        ld      b,a             ; b' = sign, hl' = exponent
        exx
rt_m_fm_core:                        ; mathr.asm's loop: cde * cde' -> cf.ahl.cde' (twice the product)
        xor     a
        ld      l,a
        ld      h,a
        ld      b,24
rt_m_fm_l:   rra
        rr      h
        rr      l
        exx
        rr      c
        rr      d
        rr      e
        exx
        jr      nc,rt_m_fm_n
        add.sil hl,de
        adc     a,c
rt_m_fm_n:   djnz    rt_m_fm_l
        jr      nc,rt_m_fm_nc
        rra
        rr      h
        rr      l
        exx
        inc     hl
        rr      c
        jr      nc,rt_m_fm_st
        set     0,c
        jr      rt_m_fm_st
rt_m_fm_nc:  exx
rt_m_fm_st:  ex      af,af'
        ld      a,d
        or      e
        jr      z,rt_m_fm_s2
        set     0,c             ; c' = guard byte
rt_m_fm_s2:  push    hl
        ld      l,b             ; l' = sign
        push    bc
        exx
        pop     bc
        pop     de
        ex      af,af'
        jp      rt_m_packx

rt_m_fm_spa: exx
rt_m_fm_sp:  call    rt_m_fcls2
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
        ld      a,b             ; subnormal: normalize
        exx
        xor     b
        exx
        ex      af,af'
        call    rt_m_fnorm
        push    hl
        exx
        call    rt_m_fnorm
        ld      b,h
        ld      a,l
        pop     hl
        add     a,l
        ld      l,a
        ld      a,b
        adc     a,h
        ld      h,a
        ld      a,l
        sub     7Fh
        ld      l,a
        jr      nc,rt_m_fm_s3
        dec     h
rt_m_fm_s3:  ex      af,af'
        ld      b,a
        exx
        jp      rt_m_fm_core
rt_m_fm_yi:  ld      a,l
        or      a
        jp      z,rt_m_retnan        ; 0 * inf
        jp      rt_m_sinf
rt_m_fm_xi:  exx
        ld      a,l
        exx
        or      a
        jp      z,rt_m_retnan
        jp      rt_m_sinf
