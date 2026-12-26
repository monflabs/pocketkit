;! provides: rt_fcmp rt_fcmpd rt_fscmp
;! needs: rt_fargs2
; f32's comparison, IEEE 754: (FCMP) ( r1 r2 -- n ) and (FSCMP) ( a -- n ), n = -1, 0 or 1 as r1
; is below, equal to or above r2, 2 if one is a NaN (-0 equals 0).
; rt_fcmp: D0 = r1, D1 = r2 -> D7 = n. Changes D0-D4.
; rt_fcmpd: (FCMP) on the data stack.
; rt_fscmp: (FSCMP), D7 = a, the cell that points at the float stack's top: r2 there, r1
; under it, both left in place.
rt_fcmpd:
        jsr     rt_fargs2
        addq.l  #4,a6
        bra     rt_fcmp
rt_fscmp:
        move.l  d7,a0
        move.l  (a0),a0
        move.w  2(a0),d1
        swap    d1
        move.w  6(a0),d1                ; r2
        move.w  10(a0),d0
        swap    d0
        move.w  14(a0),d0               ; r1
rt_fcmp:
        move.l  d0,d2
        add.l   d2,d2                   ; |r1| << 1
        move.l  d1,d3
        add.l   d3,d3                   ; |r2| << 1
        cmp.l   #$FF000000,d2
        bhi.s   rt_fcmp_un
        cmp.l   #$FF000000,d3
        bhi.s   rt_fcmp_un
        moveq   #0,d7
        or.l    d3,d2
        beq.s   rt_fcmp_ret             ; 0 = -0
        tst.l   d0                      ; each as a signed key: -|r| when negative
        bpl.s   rt_fcmp_1
        bclr    #31,d0
        neg.l   d0
rt_fcmp_1:
        tst.l   d1
        bpl.s   rt_fcmp_2
        bclr    #31,d1
        neg.l   d1
rt_fcmp_2:
        cmp.l   d1,d0
        beq.s   rt_fcmp_ret
        blt.s   rt_fcmp_lt
        moveq   #1,d7
        rts
rt_fcmp_lt:
        moveq   #-1,d7
        rts
rt_fcmp_un:
        moveq   #2,d7
rt_fcmp_ret:
        rts
