;! provides: rt_fargs2 rt_farg1 rt_fret rt_fpack rt_funpk rt_fnan
;! needs:
; IEEE 754 binary32 on the 68000: what the float routines share. A float is two cells on the
; data stack, its high 16 bits sign-extended on top, its low 16 bits under it. The routines
; work on the float in one register. They may change D0-D6 and A0-A4.
; rt_fargs2: r1 r2 on the data stack -> D0 = r1, D1 = r2, the two floats' cells popped but
;   one (the result's low cell goes at (A6)).
; rt_farg1: r -> D0 = r, the stack unchanged.
; rt_fret: D0 -> the float in D7 and (A6).
; rt_fpack: D0 = m (not 0), D1 = e, D2 = the sign (bit 31, the other bits 0) -> D0 = the float
;   sign * m / 2^31 * 2^(e-127), rounded to the nearest (ties to even): infinite when too
;   large, subnormal or zero when too small. Changes D1, D3-D5.
; rt_funpk: D0 = a finite float, not zero, its sign clear -> D0 = its significand (bit 23
;   set) and D1 = its exponent, a = D0 * 2^(D1-150) (D1 below 1 for a subnormal number).
; rt_fnan: D0 = the NaN (7FC00000h).
rt_fargs2:
        move.l  d7,d1
        swap    d1
        move.w  2(a6),d1                ; r2
        move.l  4(a6),d0
        swap    d0
        move.w  10(a6),d0               ; r1
        addq.l  #8,a6
        rts
rt_farg1:
        move.l  d7,d0
        swap    d0
        move.w  2(a6),d0
        rts
rt_fret:
        move.l  d0,d7
        swap    d7
        ext.l   d7
        and.l   #$FFFF,d0
        move.l  d0,(a6)
        rts
rt_fnan:
        move.l  #$7FC00000,d0
        rts

rt_fpack:
        tst.l   d0
        bmi.s   rt_fpack_2
rt_fpack_1:
        subq.l  #1,d1                   ; up to bit 31
        add.l   d0,d0
        bpl.s   rt_fpack_1
rt_fpack_2:
        cmp.l   #255,d1
        bge.s   rt_fpack_inf
        tst.l   d1
        bgt.s   rt_fpack_4
        moveq   #1,d3                   ; below the normal range: shift right 1 - e
        sub.l   d1,d3
        moveq   #1,d1
        cmp.l   #32,d3
        bcc.s   rt_fpack_tiny
        move.l  d0,d4
        lsr.l   d3,d0
        moveq   #32,d5
        sub.l   d3,d5
        lsl.l   d5,d4                   ; the bits shifted out
        beq.s   rt_fpack_4
        or.b    #1,d0                   ; sticky
        bra.s   rt_fpack_4
rt_fpack_tiny:
        moveq   #1,d0
rt_fpack_4:
        moveq   #0,d3
        move.b  d0,d3                   ; the 8 bits under the significand
        lsr.l   #8,d0
        cmp.w   #$80,d3
        bcs.s   rt_fpack_6
        bhi.s   rt_fpack_5
        btst    #0,d0                   ; half: to even
        beq.s   rt_fpack_6
rt_fpack_5:
        addq.l  #1,d0
rt_fpack_6:
        subq.l  #1,d1                   ; bit 23 of the significand adds 1 to the exponent
        moveq   #23,d3
        lsl.l   d3,d1
        add.l   d1,d0
        or.l    d2,d0
        rts
rt_fpack_inf:
        move.l  #$7F800000,d0
        or.l    d2,d0
        rts

rt_funpk:
        move.l  d0,d1
        swap    d1
        lsr.w   #7,d1
        ext.l   d1                      ; the exponent field
        and.l   #$7FFFFF,d0
        tst.w   d1
        beq.s   rt_funpk_1
        bset    #23,d0
        rts
rt_funpk_1:
        moveq   #1,d1                   ; subnormal: normalise
rt_funpk_2:
        add.l   d0,d0
        subq.l  #1,d1
        btst    #23,d0
        beq.s   rt_funpk_2
        rts
