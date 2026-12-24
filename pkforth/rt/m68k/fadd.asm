;! provides: rt_fplus rt_fminus rt_fadd
;! needs: rt_fargs2 rt_fret rt_fpack rt_funpk rt_fnan
; F+ and F- ( r1 r2 -- r3 ), and rt_fadd: D0 = D0 + D1, IEEE 754 binary32.
rt_fminus:
        jsr     rt_fargs2
        bchg    #31,d1
        bra     rt_fplus_1
rt_fplus:
        jsr     rt_fargs2
rt_fplus_1:
        bsr.s   rt_fadd
        jmp     rt_fret

rt_fadd:
        move.l  d0,d2
        add.l   d2,d2                   ; |a| << 1
        move.l  d1,d3
        add.l   d3,d3                   ; |b| << 1
        cmp.l   #$FF000000,d2
        bhi     rt_fadd_nan
        cmp.l   #$FF000000,d3
        bhi     rt_fadd_nan
        beq     rt_fadd_binf
        cmp.l   #$FF000000,d2
        beq     rt_fadd_ret             ; a infinite, b finite
        tst.l   d2
        beq     rt_fadd_azero
        tst.l   d3
        beq     rt_fadd_ret             ; b zero: a
        cmp.l   d3,d2
        bcc.s   rt_fadd_1
        exg     d0,d1                   ; a: the larger magnitude
rt_fadd_1:
        move.l  d0,d6
        and.l   #$80000000,d6           ; the sign of the result
        move.l  d0,d5
        eor.l   d1,d5                   ; bit 31: subtract the magnitudes
        move.l  d1,d4
        bclr    #31,d0
        jsr     rt_funpk
        move.l  d0,d2                   ; D2 = ma, D3 = ea
        move.l  d1,d3
        move.l  d4,d0
        bclr    #31,d0
        jsr     rt_funpk                ; D0 = mb, D1 = eb
        sub.l   d3,d1
        neg.l   d1                      ; d = ea - eb
        lsl.l   #7,d2                   ; the leading bit at 30
        lsl.l   #7,d0
        cmp.l   #31,d1
        bcs.s   rt_fadd_2
        moveq   #1,d0                   ; only a sticky bit left of b
        bra.s   rt_fadd_3
rt_fadd_2:
        tst.l   d1
        beq.s   rt_fadd_3
        move.l  d0,d4
        lsr.l   d1,d0
        neg.l   d1
        add.l   #32,d1
        lsl.l   d1,d4                   ; the bits shifted out
        beq.s   rt_fadd_3
        or.b    #1,d0
rt_fadd_3:
        tst.l   d5
        bmi.s   rt_fadd_4
        add.l   d0,d2
        bra.s   rt_fadd_5
rt_fadd_4:
        sub.l   d0,d2
        beq.s   rt_fadd_zero            ; x - x = +0
rt_fadd_5:
        move.l  d2,d0
        move.l  d3,d1
        addq.l  #1,d1
        move.l  d6,d2
        jmp     rt_fpack
rt_fadd_zero:
        moveq   #0,d0
        rts
rt_fadd_nan:
        jmp     rt_fnan
rt_fadd_binf:
        cmp.l   #$FF000000,d2
        bne     rt_fadd_retb            ; a finite: b
        move.l  d0,d4
        eor.l   d1,d4
        bmi     rt_fadd_nan             ; inf - inf
rt_fadd_retb:
        move.l  d1,d0
rt_fadd_ret:
        rts
rt_fadd_azero:
        tst.l   d3
        bne     rt_fadd_retb
        and.l   d1,d0                   ; -0 + -0 = -0, else +0
        rts
