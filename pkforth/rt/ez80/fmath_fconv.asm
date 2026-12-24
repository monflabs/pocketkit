;! provides: rt_m_ffloor rt_m_fi_big rt_m_fi_dn rt_m_fi_fl rt_m_fi_go rt_m_fi_one rt_m_fi_rn rt_m_fi_s2 rt_m_fi_s3 rt_m_fi_sh rt_m_fi_sm rt_m_fi_up rt_m_fi_z rt_m_fround rt_m_ft_l rt_m_ft_n0 rt_m_ft_neg rt_m_ft_r rt_m_ft_r1 rt_m_ft_rb rt_m_ft_rr rt_m_ft_s rt_m_ft_zero rt_m_ftoi rt_m_ftrunc rt_m_it_bi rt_m_it_by rt_m_it_n rt_m_it_pos rt_m_itof
;! needs: rt_m_retnan rt_m_rnd
; The Z80's routine (rt/z80/fmath_fconv.asm) in ADL mode: its 16-bit ADD, ADC and SBC HL,rr take
; the .SIL suffix, which keeps their carry out of bit 15.
; Floating point, IEEE 754 binary32 complete (see fmath_pack.asm): D>F (rt_m_itof), F>D (rt_m_ftoi: cf set when out of range), FTRUNC FLOOR FROUND.
; A float in BCDE (B: the sign and the exponent's top), the second in BCDE'. Uses AF, BC,
; DE, HL and their shadow copies; keeps IX and IY. src/fmath.c gives the same bits.

;------------------------------------------------------------------ conversions

rt_m_itof:                      ; BCDE: a signed 32-bit integer -> its float, rounded
        ld      a,b
        or      c
        or      d
        or      e
        ret     z               ; 0 -> +0
        ld      a,b
        exx
        ld      l,a             ; l' bit 7: the sign
        exx
        bit     7,b
        jr      z,rt_m_it_pos
        xor     a               ; the magnitude
        sub     e
        ld      e,a
        ld      a,0
        sbc     a,d
        ld      d,a
        ld      a,0
        sbc     a,c
        ld      c,a
        ld      a,0
        sbc     a,b
        ld      b,a
rt_m_it_pos:                         ; BCDE: a non-zero magnitude; sign in l'
        ld      h,158           ; the exponent of bit 31
rt_m_it_by:  ld      a,b
        or      a
        jr      nz,rt_m_it_bi
        ld      b,c
        ld      c,d
        ld      d,e
        ld      e,a
        ld      a,h
        sub     8
        ld      h,a
        jr      rt_m_it_by
rt_m_it_bi:  bit     7,b
        jr      nz,rt_m_it_n
        sla     e
        rl      d
        rl      c
        rl      b
        dec     h
        jr      rt_m_it_bi
rt_m_it_n:   ld      a,h             ; the significand BCD, the guard byte E
        ld      h,c
        ld      l,d
        ld      d,e
        ld      e,a
        ld      a,b
        ld      b,e
        jp      rt_m_rnd

rt_m_ftoi:                      ; BCDE: a float -> a signed 32-bit integer, toward zero; cf: out of range
        ld      h,b
        ld      l,c
        add.sil hl,hl
        ld      a,h             ; the exponent
        cp      127
        jr      c,rt_m_ft_zero       ; |x| < 1
        cp      159
        ccf
        ret     c               ; |x| >= 2^32, infinite or NaN
        ld      l,b             ; l bit 7: the sign
        set     7,c
        ld      b,0
        sub     150
        jr      c,rt_m_ft_r
        jr      z,rt_m_ft_s
rt_m_ft_l:   sla     e               ; times 2^(E-150)
        rl      d
        rl      c
        rl      b
        dec     a
        jr      nz,rt_m_ft_l
        jr      rt_m_ft_s
rt_m_ft_r:   neg                     ; divided by 2^(150-E)
rt_m_ft_rb:  cp      8
        jr      c,rt_m_ft_rr
        ld      e,d
        ld      d,c
        ld      c,0
        sub     8
        jr      rt_m_ft_rb
rt_m_ft_rr:  or      a
        jr      z,rt_m_ft_s
rt_m_ft_r1:  srl     c
        rr      d
        rr      e
        dec     a
        jr      nz,rt_m_ft_r1
rt_m_ft_s:   bit     7,l
        jr      nz,rt_m_ft_neg
        bit     7,b             ; over 2^31 - 1
        scf
        ret     nz
        or      a
        ret
rt_m_ft_neg: xor     a
        sub     e
        ld      e,a
        ld      a,0
        sbc     a,d
        ld      d,a
        ld      a,0
        sbc     a,c
        ld      c,a
        ld      a,0
        sbc     a,b
        ld      b,a
        bit     7,b             ; negative, as it must be (or zero)
        jr      z,rt_m_ft_n0
        or      a
        ret
rt_m_ft_n0:  or      c
        or      d
        or      e
        ret     z               ; 0 (cf reset)
        scf                     ; over 2^31
        ret
rt_m_ft_zero: xor    a
        ld      b,a
        ld      c,a
        ld      d,a
        ld      e,a
        ret

; to an integer value: l = 0 toward zero (FTRUNC), 1 down (FLOOR), 2 to the nearest, ties to even (FROUND)
rt_m_ftrunc:
        ld      l,0
        jr      rt_m_fi_go
rt_m_ffloor:
        ld      l,1
        jr      rt_m_fi_go
rt_m_fround:
        ld      l,2
rt_m_fi_go:  ld      a,c
        add     a,a
        ld      a,b
        adc     a,a
        ld      h,a             ; the exponent
        cp      150
        jp      nc,rt_m_fi_big       ; an integer already, infinite or NaN
        ld      a,b
        exx
        ld      l,a             ; l' bit 7: the sign
        exx
        ld      a,h
        cp      127
        jr      c,rt_m_fi_sm         ; |x| < 1
        set     7,c             ; the significand
        ld      a,150
        sub     h
        ld      h,a             ; 1..23 bits of fraction
        ld      b,0             ; the guard byte
rt_m_fi_sh:  srl     c
        rr      d
        rr      e
        rr      b
        jr      nc,rt_m_fi_s2
        set     0,b
rt_m_fi_s2:  dec     h
        jr      nz,rt_m_fi_sh
        ld      a,l
        or      a
        jr      z,rt_m_fi_dn         ; FTRUNC
        dec     a
        jr      nz,rt_m_fi_rn
        exx                     ; FLOOR: up (in magnitude) if negative and not an integer
        bit     7,l
        exx
        jr      z,rt_m_fi_dn
        ld      a,b
        or      a
        jr      z,rt_m_fi_dn
        jr      rt_m_fi_up
rt_m_fi_rn:  ld      a,b             ; FROUND
        cp      80h
        jr      c,rt_m_fi_dn
        jr      nz,rt_m_fi_up
        bit     0,e
        jr      z,rt_m_fi_dn
rt_m_fi_up:  inc     e
        jr      nz,rt_m_fi_dn
        inc     d
        jr      nz,rt_m_fi_dn
        inc     c
rt_m_fi_dn:  ld      b,0
        ld      a,c
        or      d
        or      e
        jp      nz,rt_m_it_pos       ; the integer, as a float with the sign
rt_m_fi_z:   exx                     ; zero, with the sign
        ld      a,l
        exx
        and     80h
        ld      b,a
        ld      c,0
        ld      de,0
        ret
rt_m_fi_sm:  or      a               ; |x| < 1: a = the exponent
        jr      nz,rt_m_fi_s3
        ld      a,c
        and     7Fh
        or      d
        or      e
        ret     z               ; +-0 stays
rt_m_fi_s3:  ld      a,l
        dec     a
        jr      z,rt_m_fi_fl
        dec     a
        jr      nz,rt_m_fi_z         ; FTRUNC: +-0
        ld      a,h             ; FROUND: (0.5, 1) gives 1
        cp      126
        jr      nz,rt_m_fi_z
        ld      a,c
        and     7Fh
        or      d
        or      e
        jr      z,rt_m_fi_z
rt_m_fi_one: ld      a,b
        and     80h
        or      3Fh
        ld      b,a
        ld      c,80h
        ld      de,0
        ret
rt_m_fi_fl:  bit     7,b             ; FLOOR: -1 if negative, +0 if not
        jr      nz,rt_m_fi_one
        jr      rt_m_fi_z
rt_m_fi_big: inc     a
        ret     nz              ; an integer (cf reset by cp)
        ld      a,c
        and     7Fh
        or      d
        or      e
        ret     z               ; infinite
        jp      rt_m_retnan
