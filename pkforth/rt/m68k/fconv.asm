;! provides: rt_dtof rt_ftod
;! needs: rt_farg1 rt_fret rt_fpack rt_throw
; D>F ( d -- r ): rounded to the nearest. F>D ( r -- d ): toward zero; THROW -11 when r is
; NaN, infinite or out of the double's range.
rt_dtof:
        move.l  d7,d0                   ; D0:D1 = d
        move.l  (a6),d1
        move.l  d0,d2
        and.l   #$80000000,d2           ; the sign
        beq.s   rt_dtof_1
        neg.l   d1
        negx.l  d0
rt_dtof_1:
        move.l  d0,d3
        or.l    d1,d3
        beq.s   rt_dtof_zero
        move.l  #158,d3                 ; the exponent of D1 / 2^31 when D0 is 0
        moveq   #0,d4                   ; sticky
rt_dtof_2:
        tst.l   d0
        beq.s   rt_dtof_3
        lsr.l   #1,d0
        roxr.l  #1,d1
        bcc.s   rt_dtof_4
        moveq   #1,d4
rt_dtof_4:
        addq.l  #1,d3
        bra.s   rt_dtof_2
rt_dtof_3:
        move.l  d1,d0
        or.l    d4,d0
        move.l  d3,d1
        jsr     rt_fpack
        jmp     rt_fret
rt_dtof_zero:
        moveq   #0,d0
        jmp     rt_fret

rt_ftod:
        jsr     rt_farg1
        move.l  d0,d2                   ; the sign in bit 31
        bclr    #31,d0
        cmp.l   #$7F800000,d0
        bcc.s   rt_ftod_err             ; infinite or NaN
        move.l  d0,d3
        swap    d3
        lsr.w   #7,d3                   ; the exponent field
        cmp.w   #127,d3
        bcs.s   rt_ftod_zero
        cmp.w   #190,d3
        bhi.s   rt_ftod_err             ; 2^64 or more
        and.l   #$7FFFFF,d0
        bset    #23,d0
        moveq   #0,d1                   ; D1:D0 = the magnitude
        sub.w   #150,d3
        bmi.s   rt_ftod_right
        bra.s   rt_ftod_2
rt_ftod_1:
        add.l   d0,d0
        addx.l  d1,d1
rt_ftod_2:
        dbf     d3,rt_ftod_1
        bra.s   rt_ftod_3
rt_ftod_right:
        neg.w   d3
        lsr.l   d3,d0
rt_ftod_3:
        tst.l   d1
        bpl.s   rt_ftod_4
        tst.l   d2                      ; 2^63 or more: only -2^63 fits
        bpl.s   rt_ftod_err
        cmp.l   #$80000000,d1
        bne.s   rt_ftod_err
        tst.l   d0
        bne.s   rt_ftod_err
        bra.s   rt_ftod_5
rt_ftod_4:
        tst.l   d2
        bpl.s   rt_ftod_5
        neg.l   d0
        negx.l  d1
rt_ftod_5:
        move.l  d1,d7
        move.l  d0,(a6)
        rts
rt_ftod_zero:
        moveq   #0,d7
        clr.l   (a6)
        rts
rt_ftod_err:
        moveq   #-11,d7
        jmp     rt_throw
