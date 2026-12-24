;! provides: rt_m_fc_lo rt_m_fclass rt_m_fcls2 rt_m_fn_l rt_m_fn_s rt_m_fnorm rt_m_retnan rt_m_sinf rt_m_szero
;! needs: 
; The Z80's routine (rt/z80/fmath_fspec.asm) in ADL mode: its 16-bit ADD, ADC and SBC HL,rr take
; the .SIL suffix, which keeps their carry out of bit 15.
; Floating point, IEEE 754 binary32 complete (see fmath_pack.asm): zeros, subnormal numbers, infinities and NaN: the classes and results of the slow paths.
; A float in BCDE (B: the sign and the exponent's top), the second in BCDE'. Uses AF, BC,
; DE, HL and their shadow copies; keeps IX and IY. src/fmath.c gives the same bits.

;------------------------------------------------------------------ the other cases

; class of BCDE: a = 0 zero, 1 subnormal, 2 normal, 3 infinity, 4 NaN; h = exponent
rt_m_fclass: ld      h,b
        ld      l,c
        add.sil hl,hl
        ld      a,c
        and     7Fh
        or      d
        or      e
        ld      l,a
        ld      a,h
        or      a
        jr      z,rt_m_fc_lo
        inc     a
        ld      a,2
        ret     nz
        ld      a,l
        or      a
        ld      a,3
        ret     z
        inc     a
        ret
rt_m_fc_lo:  ld      a,l
        or      a
        ret     z
        ld      a,1
        ret

; l = class of x, l' = class of y, h and h' their exponents
rt_m_fcls2:  call    rt_m_fclass
        ld      l,a
        exx
        call    rt_m_fclass
        ld      l,a
        exx
        ret

; mantissa with its implicit bit, normalized, and the exponent in hl (signed)
rt_m_fnorm:  ld      a,l
        dec     a
        jr      z,rt_m_fn_s
        set     7,c
        ld      l,h
        ld      h,0
        ret
rt_m_fn_s:   ld      hl,1
rt_m_fn_l:   dec     hl
        sla     e
        rl      d
        rl      c
        jp      p,rt_m_fn_l
        ret

rt_m_retnan: ld      bc,7FC0h
        ld      de,0
        scf
        ret
rt_m_sinf:   ld      a,b             ; infinity with the sign of x*y
        exx
        xor     b
        exx
        or      7Fh
        ld      b,a
        ld      c,80h
        ld      de,0
        ret
rt_m_szero:  ld      a,b             ; zero with the sign of x*y
        exx
        xor     b
        exx
        and     80h
        ld      b,a
        ld      c,0
        ld      de,0
        ret
