;! provides: rt_m_fd_1 rt_m_fd_c rt_m_fd_c1 rt_m_fd_end rt_m_fd_f rt_m_fd_go rt_m_fd_hi rt_m_fd_l rt_m_fd_l0 rt_m_fd_lo rt_m_fd_q rt_m_fd_r rt_m_fd_s2 rt_m_fd_sh rt_m_fd_by rt_m_fd_sp rt_m_fd_spx rt_m_fd_up rt_m_fd_x0 rt_m_fd_x1 rt_m_fd_yi rt_m_fdivx rt_m_fdivy
;! needs: rt_m_fcls2 rt_m_fnorm rt_m_packx rt_m_retnan rt_m_sinf rt_m_szero
; The Z80's routine (rt/z80/fmath_fdiv.asm) in ADL mode: its 16-bit ADD, ADC and SBC HL,rr take
; the .SIL suffix, which keeps their carry out of bit 15.
; Floating point, IEEE 754 binary32 complete (see fmath_pack.asm): F/ (rt_m_fdivy: BCDE' / BCDE, rt_m_fdivx: BCDE / BCDE').
; The dividend's significand, doubled first if it is below the divisor's, is divided by
; restoring division: 24 steps, each a quotient bit and the remainder doubled (AHL, its 25th
; bit in the carry). The quotient bits enter B, which starts at 1: when that 1 leaves it, B
; is a byte of the quotient, pushed. One more comparison gives the round bit, and what
; remains the sticky bit.
; A float in BCDE (B: the sign and the exponent's top), the second in BCDE'. Uses AF, BC,
; DE, HL and their shadow copies; keeps IX and IY. src/fmath.c gives the same bits.

;------------------------------------------------------------------ divide

rt_m_fdivx:
        exx
rt_m_fdivy:                     ; the divisor x in BCDE, the dividend y in BCDE'
        ld      a,c
        rla
        ld      a,b
        rla
        ld      h,a
        dec     a
        cp      254
        jp      nc,rt_m_fd_sp   ; 0 or 255: zero, subnormal, infinite, NaN
        exx
        ld      a,c
        rla
        ld      a,b
        rla
        ld      h,a
        dec     a
        cp      254
        jp      nc,rt_m_fd_spx
        set     7,c             ; the implicit bits
        ld      a,b
        exx
        set     7,c
        xor     b
        exx
        ld      b,a             ; B' = the sign
        ld      a,h
        exx
        sub     h               ; HL = y's exponent - x's + 127
        ld      l,a
        sbc     a,a
        ld      h,a
        ld      a,l
        add     a,127
        ld      l,a
        jr      nc,rt_m_fd_x1
        inc     h
rt_m_fd_x1:
        push    hl
rt_m_fd_go:                     ; the divisor in CDE, the dividend in CDE', B' the sign;
        exx                     ; the exponent on the stack
        ld      a,c
        push    de
        exx
        pop     hl              ; AHL = the dividend
        cp      c
        jr      nz,rt_m_fd_c
        ld      a,h
        cp      d
        jr      nz,rt_m_fd_c1
        ld      a,l
        cp      e
rt_m_fd_c1:
        ld      a,c             ; the top bytes were equal
rt_m_fd_c:
        jr      nc,rt_m_fd_l0
        add.sil hl,hl           ; below the divisor: doubled (cf: its 25th bit, 1)
        rla
        ex      (sp),hl
        dec     hl              ; and the exponent one less
        ex      (sp),hl
rt_m_fd_l0:
        ld      b,1
        exx
        ld      e,3             ; E' = the quotient's bytes to make
        exx
rt_m_fd_l:
        jr      c,rt_m_fd_f
        sbc.sil hl,de           ; cf = 0
        sbc     a,c
        jr      nc,rt_m_fd_1
        add.sil hl,de           ; below: back (cf = 1)
        adc     a,c
rt_m_fd_1:
        ccf                     ; the quotient bit
rt_m_fd_q:
        rl      b
        jr      c,rt_m_fd_by
rt_m_fd_sh:
        add.sil hl,hl
        rla
        jr      rt_m_fd_l
rt_m_fd_by:                     ; a byte of the quotient
        push    bc
        ld      b,1
        exx
        dec     e
        exx
        jr      nz,rt_m_fd_sh
        add.sil hl,hl
        rla
        jr      rt_m_fd_r
rt_m_fd_f:                      ; 2^24 or more: above the divisor
        or      a
        sbc.sil hl,de
        sbc     a,c
        scf
        jr      rt_m_fd_q
rt_m_fd_r:                      ; cf.AHL = twice the remainder: B = the guard byte
        ld      b,0
        jr      c,rt_m_fd_up
        sbc.sil hl,de
        sbc     a,c
        jr      c,rt_m_fd_lo
rt_m_fd_hi:                     ; at least half: the round bit, and the sticky bit if more
        ld      b,80h
        or      h
        or      l
        jr      z,rt_m_fd_end
        inc     b
        jr      rt_m_fd_end
rt_m_fd_up:
        or      a
        sbc.sil hl,de
        sbc     a,c
        jr      rt_m_fd_hi
rt_m_fd_lo:                     ; below half: the sticky bit if not 0
        add.sil hl,de
        adc     a,c
        or      h
        or      l
        jr      z,rt_m_fd_end
        inc     b
rt_m_fd_end:                    ; the quotient's bytes on the stack, B the guard byte
        ld      c,b
        pop     hl
        ld      l,h
        pop     de
        ld      h,d
        pop     de
        ld      a,d             ; AHL = the quotient
        pop     de              ; the exponent
        exx
        ld      l,b             ; L' = the sign, for rt_m_packx
        exx
        jp      rt_m_packx

rt_m_fd_spx:
        exx
rt_m_fd_sp:                     ; zero, subnormal, infinite or NaN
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
        jr      z,rt_m_fd_yi    ; the dividend infinite
        ld      a,l
        cp      3
        jp      z,rt_m_szero    ; finite / inf
        or      a
        jr      z,rt_m_fd_x0
        exx
        ld      a,l
        exx
        or      a
        jp      z,rt_m_szero    ; 0 / finite
        ld      a,b             ; finite and not zero: the significands normalized
        exx
        xor     b
        ld      b,a             ; B' = the sign
        call    rt_m_fnorm
        push    hl
        exx
        call    rt_m_fnorm      ; HL = -(x's exponent)
        ld      a,l
        cpl
        ld      l,a
        ld      a,h
        cpl
        ld      h,a
        inc     hl
        ld      a,l
        ld      b,h
        pop     hl              ; + y's + 127
        add     a,l
        ld      l,a
        ld      a,b
        adc     a,h
        ld      h,a
        ld      a,l
        add     a,127
        ld      l,a
        jr      nc,rt_m_fd_s2
        inc     h
rt_m_fd_s2:
        push    hl
        jp      rt_m_fd_go
rt_m_fd_yi:
        ld      a,l
        cp      3
        jp      z,rt_m_retnan   ; inf / inf
        jp      rt_m_sinf
rt_m_fd_x0:                     ; x / 0
        exx
        ld      a,l
        exx
        or      a
        jp      z,rt_m_retnan   ; 0 / 0
        jp      rt_m_sinf
