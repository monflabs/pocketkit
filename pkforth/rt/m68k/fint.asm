;! provides: rt_ftrunc rt_floor rt_fround
;! needs: rt_farg1 rt_fret rt_fnan
; FTRUNC FLOOR FROUND ( r1 -- r2 ): to an integer value toward zero, down, and to the
; nearest (ties to even). Infinities and zeros stay as they are; NaN gives NaN.
rt_ftrunc:
        moveq   #0,d1
        bra     rt_fint
rt_floor:
        moveq   #1,d1
        bra     rt_fint
rt_fround:
        moveq   #2,d1
rt_fint:
        jsr     rt_farg1
        bsr.s   rt_fint_0
        jmp     rt_fret
rt_fint_0:
        move.l  d0,d2
        add.l   d2,d2                   ; |a| << 1
        cmp.l   #$FF000000,d2
        bhi     rt_fint_nan
        beq     rt_fint_ret             ; infinite
        tst.l   d2
        beq     rt_fint_ret             ; zero
        move.l  d2,d3
        swap    d3
        lsr.w   #8,d3                   ; the exponent field
        and.w   #$FF,d3
        cmp.w   #150,d3
        bcc     rt_fint_ret             ; already an integer
        move.l  d0,d4
        and.l   #$80000000,d4           ; the sign
        cmp.w   #127,d3
        bcc     rt_fint_frac
        cmp.w   #1,d1                   ; |a| < 1
        bne.s   rt_fint_1
        tst.l   d4
        beq     rt_fint_zero
        move.l  #$BF800000,d0           ; FLOOR: -1
        rts
rt_fint_1:
        cmp.w   #2,d1
        bne     rt_fint_zero
        cmp.w   #126,d3
        bne     rt_fint_zero            ; FROUND: below 0.5
        and.l   #$7FFFFF,d0
        beq     rt_fint_zero            ; 0.5 exactly: to 0, the even one
        move.l  #$3F800000,d0
        or.l    d4,d0
        rts
rt_fint_zero:
        move.l  d4,d0
        rts
rt_fint_frac:
        move.w  #150,d2
        sub.w   d3,d2                   ; the bits of the fraction: 1-23
        moveq   #1,d5
        lsl.l   d2,d5                   ; D5 = the unit
        move.l  d5,d2
        subq.l  #1,d2                   ; D2 = the mask of the fraction
        move.l  d0,d6
        and.l   d2,d6                   ; D6 = the fraction
        beq     rt_fint_ret
        cmp.w   #1,d1
        bne.s   rt_fint_2
        tst.l   d4                      ; FLOOR: up in magnitude when negative
        bne     rt_fint_up
        bra     rt_fint_down
rt_fint_2:
        cmp.w   #2,d1
        bne     rt_fint_down
        move.l  d5,d3
        lsr.l   #1,d3                   ; half
        cmp.l   d3,d6
        bhi     rt_fint_up
        bcs     rt_fint_down
        move.l  d0,d3
        and.l   d5,d3                   ; half: to even
        beq     rt_fint_down
rt_fint_up:
        not.l   d2
        and.l   d2,d0
        add.l   d5,d0
        rts
rt_fint_down:
        not.l   d2
        and.l   d2,d0
rt_fint_ret:
        rts
rt_fint_nan:
        jmp     rt_fnan
