;! provides: rt_fstar
;! needs: rt_fargs2 rt_fret rt_fpack rt_funpk rt_fnan
; F* ( r1 r2 -- r3 ), IEEE 754 binary32.
rt_fstar:
        jsr     rt_fargs2
        move.l  d0,d6
        eor.l   d1,d6
        and.l   #$80000000,d6           ; the sign of the result
        bclr    #31,d0
        bclr    #31,d1
        cmp.l   #$7F800000,d0
        bhi     rt_fstar_nan
        cmp.l   #$7F800000,d1
        bhi     rt_fstar_nan
        beq     rt_fstar_inf
        cmp.l   #$7F800000,d0
        beq     rt_fstar_inf
        tst.l   d0
        beq     rt_fstar_zero
        tst.l   d1
        beq     rt_fstar_zero
        move.l  d1,d4
        jsr     rt_funpk
        move.l  d0,d2                   ; D2 = ma, D3 = ea
        move.l  d1,d3
        move.l  d4,d0
        jsr     rt_funpk
        add.l   d1,d3                   ; ea + eb
        move.l  d0,d1                   ; D1 = mb
        ; the 48-bit product, >> 16, and a sticky bit for the 16 bits below
        move.l  d2,d4
        swap    d4                      ; D4.w = ma's high byte
        move.l  d1,d5
        swap    d5                      ; D5.w = mb's high byte
        move.w  d4,d0
        mulu    d5,d0
        swap    d0
        clr.w   d0                      ; high * high << 16
        mulu    d1,d4
        add.l   d4,d0                   ; + ma.high * mb.low
        mulu    d2,d5
        add.l   d5,d0                   ; + ma.low * mb.high
        mulu    d1,d2                   ; ma.low * mb.low
        move.l  d2,d4
        clr.w   d4
        swap    d4
        add.l   d4,d0
        tst.w   d2
        beq.s   rt_fstar_1
        or.b    #1,d0
rt_fstar_1:
        move.l  d3,d1
        sub.l   #126,d1
        move.l  d6,d2
        jsr     rt_fpack
        jmp     rt_fret
rt_fstar_inf:
        tst.l   d0                      ; inf * 0 is NaN
        beq     rt_fstar_nan
        tst.l   d1
        beq     rt_fstar_nan
        move.l  #$7F800000,d0
        bra     rt_fstar_sign
rt_fstar_zero:
        moveq   #0,d0
rt_fstar_sign:
        or.l    d6,d0
        jmp     rt_fret
rt_fstar_nan:
        jsr     rt_fnan
        jmp     rt_fret
