;! provides: rt_m_ovf rt_m_ovf0 rt_m_pack rt_m_packx rt_m_pk1 rt_m_px_c rt_m_px_s rt_m_px_s2 rt_m_px_un rt_m_px_z rt_m_rnd rt_m_rup
;! needs: 
; The Z80's routine (rt/z80/fmath_pack.asm) in ADL mode: its 16-bit ADD, ADC and SBC HL,rr take
; the .SIL suffix, which keeps their carry out of bit 15.
; Floating point, IEEE 754 binary32 complete (see fmath_pack.asm): rounding to the nearest float (ties to even) and packing: the end of every operation.
; A float in BCDE (B: the sign and the exponent's top), the second in BCDE'. Uses AF, BC,
; DE, HL and their shadow copies; keeps IX and IY. src/fmath.c gives the same bits.

;------------------------------------------------------------------ round and pack
; ahl = mantissa (bit 23 set, or clear for a subnormal with b = 1), d = guard byte (bit 7 the
; round bit, bits 6-0 non-zero if anything below), b = biased exponent (1..255);
; the sign is bit 7 of L in the other register bank.

rt_m_rnd:    sla     d
        jr      nc,rt_m_pack
        jr      nz,rt_m_rup
        bit     0,l             ; a tie: to even
        jr      z,rt_m_pack
rt_m_rup:    inc     l
        jr      nz,rt_m_pack
        inc     h
        jr      nz,rt_m_pack
        inc     a
        jr      nz,rt_m_pack
        ld      a,80h
        inc     b
rt_m_pack:   inc     b
        jr      z,rt_m_ovf
        dec     b
        bit     7,a
        jr      nz,rt_m_pk1
        ld      b,0             ; subnormal
rt_m_pk1:    add     a,a
        exx
        rl      l
        exx
        rr      b
        rra
        ld      c,a
        ex      de,hl
        xor     a
        ret
rt_m_ovf:    dec     b               ; infinity
        ld      a,80h
        ld      hl,0
        add     a,a
        exx
        rl      l
        exx
        rr      b
        rra
        ld      c,a
        ex      de,hl
        scf
        ret

; packx: the same with a 16-bit exponent DE (signed) and the guard byte in C
rt_m_packx:  ld      b,e
        bit     7,d
        jr      nz,rt_m_px_un
        inc     d
        dec     d
        jr      nz,rt_m_ovf0
        inc     b
        dec     b
        jr      z,rt_m_px_un
        ld      d,c
        jp      rt_m_rnd
rt_m_ovf0:   ld      b,0
        jr      rt_m_ovf
rt_m_px_un:  ld      b,a             ; exponent <= 0: shift right 1-E bits, exponent 1
        ld      a,d
        or      a
        jr      z,rt_m_px_c
        inc     a
        jr      nz,rt_m_px_z
        ld      a,e
        cp      0E2h
        jr      c,rt_m_px_z          ; below -30: 0
rt_m_px_c:   ld      a,1
        sub     e
        ld      e,a
        ld      a,b
        ld      b,e
rt_m_px_s:   srl     a
        rr      h
        rr      l
        rr      c
        jr      nc,rt_m_px_s2
        set     0,c
rt_m_px_s2:  djnz    rt_m_px_s
        ld      d,c
        ld      b,1
        jp      rt_m_rnd
rt_m_px_z:   xor     a
        ld      h,a
        ld      l,a
        ld      d,a
        ld      b,1
        jp      rt_m_rnd
