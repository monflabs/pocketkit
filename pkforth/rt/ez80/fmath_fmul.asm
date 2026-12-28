;! provides: rt_m_fm_e1 rt_m_fm_e2 rt_m_fm_go rt_m_fm_s1 rt_m_fm_sp rt_m_fm_spx rt_m_fm_x1 rt_m_fm_xi rt_m_fm_yi rt_m_fmul
;! needs: rt_m_fcls2 rt_m_fnorm rt_m_packx rt_m_retnan rt_m_sinf rt_m_szero
; From the Z80's routine (rt/z80/fmath_fmul.asm), in ADL mode: its 16-bit ADD, ADC and SBC HL,rr take
; the .SIL suffix, which keeps their carry out of bit 15.
; Floating point, IEEE 754 binary32 complete (see fmath_pack.asm): F* (rt_m_fmul: BCDE * BCDE').
; The significands X (CDE) and Y (CDE') are multiplied byte by byte with MLT, in memory under
; the data stack. AHLB gets the product's top 32 bits, once shifted so that bit 31 is 1; the two
; bytes under them are only its sticky bit.
; A float in BCDE (B: the sign and the exponent's top), the second in BCDE'. Uses AF, BC,
; DE, HL and their shadow copies; keeps IX and IY, and changes the 14 bytes under IX. src/fmath.c gives the same bits.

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
        ld      (ix-3),de       ; X at IX-3, Y at IX-12; 0 at IX-6, above the sum's bytes at IX-9
        ld      (ix-1),c
        exx
        ld      (ix-12),de
        ld      (ix-10),c
        exx
        ld      hl,0
        ld      bc,0
        ld      (ix-6),c
        ld      b,(ix-3)
        ld      c,(ix-12)
        mlt     bc
        add     hl,bc
        ld      e,l             ; the product's byte 0
        ld      (ix-9),hl
        ld      hl,(ix-8)       ; the sum >> 8
        ld      b,(ix-3)
        ld      c,(ix-11)
        mlt     bc
        add     hl,bc
        ld      b,(ix-2)
        ld      c,(ix-12)
        mlt     bc
        add     hl,bc
        ld      d,l             ; byte 1
        ld      (ix-9),hl
        ld      hl,(ix-8)       ; the sum >> 8
        ld      b,(ix-3)
        ld      c,(ix-10)
        mlt     bc
        add     hl,bc
        ld      b,(ix-2)
        ld      c,(ix-11)
        mlt     bc
        add     hl,bc
        ld      b,(ix-1)
        ld      c,(ix-12)
        mlt     bc
        add     hl,bc
        ld      (ix-13),l       ; byte 2
        ld      (ix-9),hl
        ld      hl,(ix-8)       ; the sum >> 8
        ld      b,(ix-2)
        ld      c,(ix-10)
        mlt     bc
        add     hl,bc
        ld      b,(ix-1)
        ld      c,(ix-11)
        mlt     bc
        add     hl,bc
        ld      (ix-14),l       ; byte 3
        ld      (ix-9),hl
        ld      hl,(ix-8)       ; the sum >> 8
        ld      b,(ix-1)
        ld      c,(ix-10)
        mlt     bc
        add     hl,bc
        ld      a,h             ; AHLB: the top 32 bits, D and E the two bytes under them
        ld      h,l
        ld      l,(ix-14)
        ld      b,(ix-13)
        ld      c,1
        or      a
        jp      m,rt_m_fm_e1
        sla     d               ; below 2^47: one bit left
        rl      b
        rl      l
        rl      h
        rla
        dec     c
rt_m_fm_e1:
        ld      (ix-1),a
        ld      a,d
        or      e
        jr      z,rt_m_fm_e2
        set     0,b             ; B: the guard byte with the sticky bit
rt_m_fm_e2:
        exx
        ld      l,b             ; L' = the sign, for rt_m_packx
        exx
        ld      e,c
        ld      c,b
        ld      b,(ix-1)
        ld      d,0
        ex      (sp),hl
        add.sil hl,de           ; the exponent, plus 1 after a shift
        ex      de,hl
        pop     hl
        ld      a,b
        jp      rt_m_packx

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
