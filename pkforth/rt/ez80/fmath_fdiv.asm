;! provides: rt_m_fd_core rt_m_fd_ex rt_m_fd_f rt_m_fd_g rt_m_fd_l rt_m_fd_one rt_m_fd_q rt_m_fd_sp rt_m_fd_spa rt_m_fd_x0 rt_m_fd_yi rt_m_fdivx rt_m_fdivy
;! needs: rt_m_fcls2 rt_m_fnorm rt_m_packx rt_m_retnan rt_m_sinf rt_m_szero
; The Z80's routine (rt/z80/fmath_fdiv.asm) in ADL mode: its 16-bit ADD, ADC and SBC HL,rr take
; the .SIL suffix, which keeps their carry out of bit 15.
; Floating point, IEEE 754 binary32 complete (see fmath_pack.asm): F/ (rt_m_fdivy: BCDE' / BCDE).
; The loops are those of Forth850 v1.4's mathr.asm, (c) 2022 Robert van Engelen,
; BSD 3-Clause (rt/z80/ext/forth850/).
; A float in BCDE (B: the sign and the exponent's top), the second in BCDE'. Uses AF, BC,
; DE, HL and their shadow copies; keeps IX and IY. src/fmath.c gives the same bits.

;------------------------------------------------------------------ divide

rt_m_fdivx:
        exx
rt_m_fdivy:                     ; divisor x (BCDE), dividend y (BCDE')
        ld      h,b
        ld      l,c
        add.sil hl,hl
        ld      a,h
        inc     a
        cp      2
        jp      c,rt_m_fd_sp
        exx
        ld      h,b
        ld      l,c
        add.sil hl,hl
        ld      a,h
        inc     a
        cp      2
        jp      c,rt_m_fd_spa
        set     7,c
        ld      a,b
        exx
        set     7,c
        xor     b
        ex      af,af'          ; a' = sign
        ld      a,h             ; Ex
        exx
        ld      l,a
        ld      a,h
        sub     l               ; Ey - Ex
        ld      l,a
        sbc     a,a
        ld      h,a
        ld      a,l
        add     a,7Fh
        ld      l,a
        jr      nc,rt_m_fd_core
        inc     h
rt_m_fd_core:                        ; alt active: hl' = exponent, cde' = dividend, cde = divisor
        exx
        xor     a
        ld      h,a
        ld      l,a
        sbc.sil hl,de
        ex      de,hl
        sbc     a,c
        ld      c,a             ; cde = -divisor
        exx
        ld      a,c
        ex      de,hl           ; de' = exponent
        push    hl
        exx
        pop     hl              ; ahl = dividend
        ld      b,a
        push    hl
        add.sil hl,de
        adc     a,c
        pop     hl
        ld      a,b
        ld      b,24
        jr      c,rt_m_fd_l          ; dividend >= divisor: 24 quotient bits
        inc     b               ; else 25, the first 0, and the exponent one less
        exx
        dec     de
        exx
rt_m_fd_l:   add.sil hl,de           ; mathr.asm's loop: quotient in chl'
        adc     a,c
        jr      c,rt_m_fd_q
        sbc.sil hl,de
        sbc     a,c
rt_m_fd_q:   exx
        adc.sil hl,hl
        rl      c
        exx
        add.sil hl,hl
        rla
        jr      c,rt_m_fd_f
        djnz    rt_m_fd_l
        ld      b,a             ; ahl = 2r < 2^24: the round bit is 2r >= divisor
        or      h
        or      l
        jr      z,rt_m_fd_ex
        ld      a,b
        add.sil hl,de
        adc     a,c
        ld      c,1
        jr      nc,rt_m_fd_g
        jr      rt_m_fd_one
rt_m_fd_f:   add.sil hl,de           ; 2r >= 2^24: subtract now
        adc     a,c
        scf
        djnz    rt_m_fd_q
rt_m_fd_one: or      h               ; round bit 1, ahl = what remains
        or      l
        ld      c,80h
        jr      z,rt_m_fd_g
        inc     c
        jr      rt_m_fd_g
rt_m_fd_ex:  ld      c,0
rt_m_fd_g:   exx
        push    hl
        ex      af,af'
        ld      l,a             ; l' = sign
        ld      a,c
        push    de
        exx
        pop     de
        pop     hl
        jp      rt_m_packx

rt_m_fd_spa: exx
rt_m_fd_sp:  call    rt_m_fcls2
        ld      a,l
        cp      4
        jp      z,rt_m_retnan
        exx
        ld      a,l
        exx
        cp      4
        jp      z,rt_m_retnan
        cp      3
        jr      z,rt_m_fd_yi
        ld      a,l
        cp      3
        jp      z,rt_m_szero         ; finite / inf
        or      a
        jr      z,rt_m_fd_x0
        exx
        ld      a,l
        exx
        or      a
        jp      z,rt_m_szero         ; 0 / finite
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
        sub     l
        ld      l,a
        ld      a,b
        sbc     a,h
        ld      h,a
        ld      a,l
        add     a,7Fh
        ld      l,a
        jp      nc,rt_m_fd_core
        inc     h
        jp      rt_m_fd_core
rt_m_fd_yi:  ld      a,l
        cp      3
        jp      z,rt_m_retnan        ; inf / inf
        jp      rt_m_sinf
rt_m_fd_x0:  exx
        ld      a,l
        exx
        or      a
        jp      z,rt_m_retnan        ; 0 / 0
        call    rt_m_sinf            ; x / 0
        scf
        ret
