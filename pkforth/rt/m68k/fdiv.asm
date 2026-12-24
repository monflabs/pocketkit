;! provides: rt_fslash
;! needs: rt_fargs2 rt_fret rt_fpack rt_funpk rt_fnan
; F/ ( r1 r2 -- r3 ), IEEE 754 binary32.
rt_fslash:
        jsr     rt_fargs2
        move.l  d0,d6
        eor.l   d1,d6
        and.l   #$80000000,d6           ; the sign of the result
        bclr    #31,d0
        bclr    #31,d1
        cmp.l   #$7F800000,d0
        bhi     rt_fslash_nan
        cmp.l   #$7F800000,d1
        bhi     rt_fslash_nan
        beq     rt_fslash_binf
        cmp.l   #$7F800000,d0
        beq     rt_fslash_inf           ; inf / finite
        tst.l   d1
        beq     rt_fslash_bzero
        tst.l   d0
        beq     rt_fslash_sign          ; 0 / finite
        move.l  d1,d4
        jsr     rt_funpk
        move.l  d0,d2                   ; D2 = ma, D3 = ea
        move.l  d1,d3
        move.l  d4,d0
        jsr     rt_funpk
        sub.l   d1,d3                   ; ea - eb
        move.l  d0,d1                   ; D1 = mb
        moveq   #0,d0                   ; the quotient, 32 bits: ma / mb * 2^31
        moveq   #31,d5
rt_fslash_1:
        add.l   d0,d0
        cmp.l   d1,d2
        bcs.s   rt_fslash_2
        sub.l   d1,d2
        addq.l  #1,d0
rt_fslash_2:
        add.l   d2,d2
        dbf     d5,rt_fslash_1
        tst.l   d2
        beq.s   rt_fslash_3
        or.b    #1,d0                   ; sticky
rt_fslash_3:
        move.l  d3,d1
        add.l   #127,d1
        move.l  d6,d2
        jsr     rt_fpack
        jmp     rt_fret
rt_fslash_binf:
        cmp.l   #$7F800000,d0
        beq     rt_fslash_nan           ; inf / inf
        moveq   #0,d0                   ; finite / inf
        bra     rt_fslash_sign
rt_fslash_bzero:
        tst.l   d0
        beq     rt_fslash_nan           ; 0 / 0
rt_fslash_inf:
        move.l  #$7F800000,d0
rt_fslash_sign:
        or.l    d6,d0
        jmp     rt_fret
rt_fslash_nan:
        jsr     rt_fnan
        jmp     rt_fret
