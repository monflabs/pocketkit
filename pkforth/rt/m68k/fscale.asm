;! provides: rt_fscale
;! needs:
; F.SCALE ( r n -- ud flag ), for REPRESENT: |r| * 10^n rounded to the nearest, ties to even,
; and true if it was rounded up; 2^32 or more gives 2^32-1 and false. The steps of
; f32_scale10() in src/fmath.c, on 18 words (rt_fsb, the highest first) and with the point at
; 2^160 (word 7 the integer's low word): m * 2^(e2+n+160), times or divided by 5^6 then by the
; 5s left, which give the same integer, as DIVU and MULU take 16 bits.
; D7 = n, (A6) r's high cell, 4(A6) its low cell. ud replaces r, and D7 = the flag. Changes
; D0-D6 and A0.
rt_fscale:
        lea     rt_fsb,a0               ; B := 0
        moveq   #8,d0
rt_fscale_clr:
        clr.l   (a0)+
        dbf     d0,rt_fscale_clr
        move.l  d7,d6                   ; D6 = n, kept between -64 and 64
        moveq   #64,d0
        cmp.l   d0,d6
        ble.s   rt_fscale_1
        move.l  d0,d6
rt_fscale_1:
        moveq   #-64,d0
        cmp.l   d0,d6
        bge.s   rt_fscale_2
        move.l  d0,d6
rt_fscale_2:
        moveq   #0,d7                   ; D7: the sticky bit
        move.w  2(a6),d0
        swap    d0
        move.w  6(a6),d0                ; D0 = the float
        move.l  d0,d2
        swap    d2
        lsr.w   #7,d2
        and.l   #$FF,d2                 ; D2 = the exponent field
        and.l   #$7FFFFF,d0
        tst.l   d2
        beq.s   rt_fscale_sub
        bset    #23,d0
        bra.s   rt_fscale_e
rt_fscale_sub:
        tst.l   d0
        beq     rt_fscale_zero
        moveq   #1,d2
rt_fscale_e:
        add.l   d6,d2
        sub.l   #150,d2                 ; D2 = t = e2 + n
        tst.l   d6
        bmi.s   rt_fscale_3
        moveq   #32,d1                  ; n >= 0 and t >= 32: 2^32 or more
        cmp.l   d1,d2
        bge     rt_fscale_sat
rt_fscale_3:
        add.l   #160,d2                 ; D2 = s = t + 160
        bmi     rt_fscale_zero          ; less than 1/2
        moveq   #15,d3
        and.l   d2,d3                   ; D3 = s mod 16
        lsr.l   #4,d2                   ; D2 = s / 16, the word of m's low bits
        move.l  d0,d5                   ; D5:D0 = m * 2^(s mod 16)
        swap    d5
        and.l   #$FF,d5
        moveq   #16,d1
        sub.l   d3,d1
        lsr.l   d1,d5
        lsl.l   d3,d0
        lea     rt_fsb+34,a0
        sub.l   d2,a0
        sub.l   d2,a0
        move.w  d0,(a0)
        swap    d0
        move.w  d0,-2(a0)
        tst.w   d5
        beq.s   rt_fscale_4
        move.w  d5,-4(a0)               ; only below word 16 (s mod 16 > 8)
rt_fscale_4:
        move.l  d6,d4                   ; D4 = |n|, the factors of 5 still to do
        bpl.s   rt_fscale_pass
        neg.l   d4
rt_fscale_pass:
        tst.l   d4
        beq.s   rt_fscale_done
        move.l  #15625,d3               ; D3 = 5^6, or 5^D4
        subq.l  #6,d4
        bcc.s   rt_fscale_5
        addq.l  #6,d4
        add.l   d4,d4
        lea     rt_fsp5,a0
        move.w  0(a0,d4.l),d3
        moveq   #0,d4
rt_fscale_5:
        tst.l   d6
        bmi.s   rt_fscale_div
        lea     rt_fsb+36,a0            ; B := B * D3, from the lowest word: D2 the carry
        moveq   #0,d2
        moveq   #17,d5
rt_fscale_m:
        move.w  -(a0),d0
        mulu    d3,d0
        add.l   d2,d0
        move.w  d0,(a0)
        clr.w   d0
        swap    d0
        move.l  d0,d2
        dbf     d5,rt_fscale_m
        lea     rt_fsb,a0
        move.l  (a0)+,d0
        or.l    (a0)+,d0
        or.l    (a0)+,d0
        bne.s   rt_fscale_sat           ; 2^192 or more: 2^32 or more
        bra.s   rt_fscale_pass
rt_fscale_div:
        lea     rt_fsb,a0               ; B := B / D3, from the highest word: D2 the remainder
        moveq   #0,d2
        moveq   #17,d5
rt_fscale_d:
        move.l  d2,d0
        swap    d0
        move.w  (a0),d0
        divu    d3,d0                   ; the quotient < 2^16: the remainder < D3
        move.w  d0,(a0)+
        swap    d0
        move.w  d0,d2
        dbf     d5,rt_fscale_d
        or.w    d2,d7
        bra.s   rt_fscale_pass
rt_fscale_done:
        lea     rt_fsb,a0
        move.l  (a0)+,d0
        or.l    (a0)+,d0
        or.l    (a0)+,d0
        bne.s   rt_fscale_sat
        move.l  (a0)+,d1                ; D1 = the integer, words 6 and 7
        move.w  (a0)+,d0                ; word 8: the half, then the rest
        move.w  d0,d2
        and.w   #$7FFF,d2
        or.w    d2,d7
        moveq   #8,d5
rt_fscale_r:
        or.w    (a0)+,d7
        dbf     d5,rt_fscale_r
        tst.w   d0
        bpl.s   rt_fscale_down
        tst.w   d7
        bne.s   rt_fscale_up
        btst    #0,d1
        beq.s   rt_fscale_down          ; a half, and the integer even
rt_fscale_up:
        addq.l  #1,d1
        beq.s   rt_fscale_sat           ; it was 2^32-1
        moveq   #-1,d7
        bra.s   rt_fscale_out
rt_fscale_sat:
        moveq   #-1,d1
        bra.s   rt_fscale_down
rt_fscale_zero:
        moveq   #0,d1
rt_fscale_down:
        moveq   #0,d7
rt_fscale_out:
        clr.l   (a6)
        move.l  d1,4(a6)
        rts
rt_fsp5:
        dc.w    1,5,25,125,625,3125
rt_fsb:
        ds.w    18
