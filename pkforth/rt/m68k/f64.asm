;! provides: rt_f64add rt_f64sub rt_f64mul rt_f64div rt_f64cmp
;! needs:
; --float f64's arithmetic and comparison on the 68000, IEEE 754 binary64: the primitives
; (F64+) (F64-) (F64*) (F64/) (F64CMP) of src/ir/prims.h, which the compiler names F+ F- F* F/
; and (CMP) on this processor (src/cpu.h's f64_native). The same bits as src/fmath.c's f64_add()
; f64_sub() f64_mul() f64_div() f64_cmp(), and as lib/float/f64-ops.fs on the other processors:
; every result rounded to the nearest (ties to even), subnormal numbers, -0, infinities, and
; one NaN, 7FF8000000000000h.
; A double is four cells on the data stack, of 16 bits each, the highest on top (sign-extended).
; The routines work on it in two registers, high:low. They may change D0-D6 and A0-A4.
; rt_f64args: r1 r2 on the data stack -> D0:D1 = r1, D2:D3 = r2, the cells popped but three
;   (the result's low cells go at (A6), 4(A6), 8(A6)).
; rt_f64ret: D0:D1 -> the double in D7 and those three cells.
; rt_f64unpk: D0:D1 = a finite double, not zero, its sign clear -> D0:D1 = its significand (bit
;   52 set) and D4 = its exponent: a = D0:D1 * 2^(D4-1075) (D4 below 1 for a subnormal number).
;   Changes only D0, D1, D4.
; rt_f64pack: D0:D1 = m (not 0), D4 = b, D6 = the sign (bit 31, the other bits 0) -> D0:D1 =
;   sign * m * 2^(b-1086), rounded to the nearest (ties to even): infinite when too large,
;   subnormal or zero when too small. Changes D2-D5, D7.
; rt_f64shr: D2:D3 (not 0) shifted right by D5 (0 or more), the bits shifted out ORed into
;   bit 0. Changes D5, D7.
; rt_f64mul32: D0 * D1 (unsigned) -> D0:D1, 64 bits. Changes D2, D3, D5.
rt_f64args:
        move.l  d7,d2
        swap    d2
        move.w  2(a6),d2
        move.w  6(a6),d3
        swap    d3
        move.w  10(a6),d3               ; r2
        move.w  14(a6),d0
        swap    d0
        move.w  18(a6),d0
        move.w  22(a6),d1
        swap    d1
        move.w  26(a6),d1               ; r1
        lea     16(a6),a6
        rts
rt_f64ret:
        move.l  d0,d7
        swap    d7
        ext.l   d7
        and.l   #$FFFF,d0
        move.l  d0,(a6)
        move.l  d1,d0
        clr.w   d0
        swap    d0
        move.l  d0,4(a6)
        and.l   #$FFFF,d1
        move.l  d1,8(a6)
        rts
rt_f64nan:
        move.l  #$7FF80000,d0
        moveq   #0,d1
        rts

; F+ and F- ( r1 r2 -- r3 )
rt_f64sub:
        jsr     rt_f64args
        bchg    #31,d2
        bra     rt_f64add_1
rt_f64add:
        jsr     rt_f64args
rt_f64add_1:
        jsr     rt_f64a
        jmp     rt_f64ret

; D0:D1 = D0:D1 + D2:D3
rt_f64a:
        move.l  d0,d4
        bclr    #31,d4                  ; |a|'s high
        move.l  d2,d5
        bclr    #31,d5                  ; |b|'s high
        cmp.l   #$7FF00000,d4
        bcs     rt_f64a_afin
        bhi     rt_f64nan
        tst.l   d1
        bne     rt_f64nan
        cmp.l   #$7FF00000,d5           ; a infinite
        bcs     rt_f64a_ret             ; b finite: a
        bhi     rt_f64nan
        tst.l   d3
        bne     rt_f64nan
        move.l  d0,d6
        eor.l   d2,d6
        bmi     rt_f64nan               ; inf - inf
        rts
rt_f64a_afin:
        cmp.l   #$7FF00000,d5
        bcs     rt_f64a_bfin
        bhi     rt_f64nan
        tst.l   d3
        bne     rt_f64nan
rt_f64a_retb:
        move.l  d2,d0                   ; b infinite, or a zero: b
        move.l  d3,d1
rt_f64a_ret:
        rts
rt_f64a_bfin:
        move.l  d4,d6
        or.l    d1,d6
        bne     rt_f64a_anz
        move.l  d5,d6                   ; a zero
        or.l    d3,d6
        bne     rt_f64a_retb
        and.l   d2,d0                   ; -0 + -0 = -0, else +0
        rts
rt_f64a_anz:
        move.l  d5,d6
        or.l    d3,d6
        beq     rt_f64a_ret             ; b zero: a
        cmp.l   d5,d4                   ; a: the larger magnitude
        bhi     rt_f64a_1
        bcs     rt_f64a_swap
        cmp.l   d3,d1
        bcc     rt_f64a_1
rt_f64a_swap:
        exg     d0,d2
        exg     d1,d3
        exg     d4,d5
rt_f64a_1:
        move.l  d0,d6
        eor.l   d2,d6
        move.l  d6,a0                   ; bit 31: subtract the magnitudes
        move.l  d0,d6
        and.l   #$80000000,d6           ; the sign of the result
        move.l  d4,d0
        jsr     rt_f64unpk
        move.l  d0,a2                   ; A2:A3 = ma, A4 = ea
        move.l  d1,a3
        move.l  d4,a4
        move.l  d5,d0
        move.l  d3,d1
        jsr     rt_f64unpk              ; D0:D1 = mb, D4 = eb
        move.l  a4,d5
        sub.l   d4,d5                   ; d = ea - eb
        move.l  d1,d7                   ; mb << 10 (the leading bit at 62) into D2:D3
        lsr.l   #8,d7
        lsr.l   #8,d7
        lsr.l   #6,d7
        move.l  d0,d2
        lsl.l   #8,d2
        lsl.l   #2,d2
        or.l    d7,d2
        move.l  d1,d3
        lsl.l   #8,d3
        lsl.l   #2,d3
        jsr     rt_f64shr               ; then right by d, with a sticky bit
        move.l  a3,d1                   ; ma << 10 into D0:D1
        move.l  d1,d7
        lsr.l   #8,d7
        lsr.l   #8,d7
        lsr.l   #6,d7
        move.l  a2,d0
        lsl.l   #8,d0
        lsl.l   #2,d0
        or.l    d7,d0
        lsl.l   #8,d1
        lsl.l   #2,d1
        move.l  a0,d7
        bmi     rt_f64a_sub
        add.l   d3,d1
        addx.l  d2,d0
        bra     rt_f64a_pack
rt_f64a_sub:
        sub.l   d3,d1
        subx.l  d2,d0
        bne     rt_f64a_pack
        moveq   #0,d0                   ; x - x = +0
        moveq   #0,d1
        rts
rt_f64a_pack:
        move.l  a4,d4
        addq.l  #1,d4
        jmp     rt_f64pack

; F* ( r1 r2 -- r3 )
rt_f64mul:
        jsr     rt_f64args
        jsr     rt_f64m
        jmp     rt_f64ret

; D0:D1 = D0:D1 * D2:D3
rt_f64m:
        move.l  d0,d6
        eor.l   d2,d6
        and.l   #$80000000,d6           ; the sign
        move.l  d0,d4
        bclr    #31,d4
        move.l  d2,d5
        bclr    #31,d5
        jsr     rt_f64nans
        bne     rt_f64nan
        cmp.l   #$7FF00000,d4
        beq     rt_f64m_inf
        cmp.l   #$7FF00000,d5
        beq     rt_f64m_inf
        move.l  d4,d7
        or.l    d1,d7
        beq     rt_f64m_zero
        move.l  d5,d7
        or.l    d3,d7
        beq     rt_f64m_zero
        move.l  d6,-(sp)
        move.l  d4,d0
        jsr     rt_f64unpk
        move.l  d0,a2                   ; A2:A3 = ma, A1 = ea
        move.l  d1,a3
        move.l  d4,a1
        move.l  d5,d0
        move.l  d3,d1
        jsr     rt_f64unpk
        move.l  d0,a4                   ; A4:A0 = mb
        move.l  d1,a0
        move.l  a1,d5
        add.l   d4,d5
        move.l  d5,a1                   ; ea + eb
        move.l  a3,d0                   ; the product, 32 bits by 32: D0:D6:D4:D7
        move.l  a0,d1
        jsr     rt_f64mul32             ; low * low
        move.l  d1,d7
        move.l  d0,d4
        move.l  a2,d0
        move.l  a0,d1
        jsr     rt_f64mul32             ; high * low
        move.l  d0,d6
        add.l   d1,d4
        bcc     rt_f64m_1
        addq.l  #1,d6
rt_f64m_1:
        move.l  a3,d0
        move.l  a4,d1
        jsr     rt_f64mul32             ; low * high
        add.l   d1,d4
        bcc     rt_f64m_2
        addq.l  #1,d0
rt_f64m_2:
        add.l   d0,d6
        move.l  a2,d0
        move.l  a4,d1
        jsr     rt_f64mul32             ; high * high
        add.l   d1,d6
        moveq   #0,d5
        addx.l  d5,d0
        move.l  d4,d1                   ; its bits 105..42 into D0:D1
        and.l   #$3FF,d4
        or.l    d7,d4                   ; the bits under them: not 0, a sticky bit
        moveq   #10,d5
        lsr.l   d5,d1
        move.l  d6,d2
        moveq   #22,d5
        lsl.l   d5,d2
        or.l    d2,d1
        moveq   #10,d5
        lsr.l   d5,d6
        moveq   #22,d5
        lsl.l   d5,d0
        or.l    d6,d0
        tst.l   d4
        beq     rt_f64m_3
        or.b    #1,d1
rt_f64m_3:
        move.l  a1,d4
        sub.l   #1022,d4
        move.l  (sp)+,d6
        jmp     rt_f64pack
rt_f64m_inf:
        move.l  d4,d7                   ; infinite: NaN if the other is 0
        or.l    d1,d7
        beq     rt_f64nan
        move.l  d5,d7
        or.l    d3,d7
        beq     rt_f64nan
rt_f64m_infs:
        move.l  #$7FF00000,d0
        or.l    d6,d0
        moveq   #0,d1
        rts
rt_f64m_zero:
        move.l  d6,d0
        moveq   #0,d1
        rts

; F/ ( r1 r2 -- r3 )
rt_f64div:
        jsr     rt_f64args
        jsr     rt_f64d
        jmp     rt_f64ret

; D0:D1 = D0:D1 / D2:D3
rt_f64d:
        move.l  d0,d6
        eor.l   d2,d6
        and.l   #$80000000,d6           ; the sign
        move.l  d0,d4
        bclr    #31,d4
        move.l  d2,d5
        bclr    #31,d5
        jsr     rt_f64nans
        bne     rt_f64nan
        cmp.l   #$7FF00000,d4
        bne     rt_f64d_1
        cmp.l   #$7FF00000,d5           ; a infinite
        beq     rt_f64nan
        bra     rt_f64m_infs
rt_f64d_1:
        cmp.l   #$7FF00000,d5
        beq     rt_f64m_zero            ; b infinite: 0
        move.l  d5,d7
        or.l    d3,d7
        bne     rt_f64d_2
        move.l  d4,d7                   ; b zero
        or.l    d1,d7
        beq     rt_f64nan
        bra     rt_f64m_infs
rt_f64d_2:
        move.l  d4,d7
        or.l    d1,d7
        beq     rt_f64m_zero            ; a zero
        move.l  d6,a1
        move.l  d4,d0
        jsr     rt_f64unpk
        move.l  d0,a2                   ; A2:A3 = ma, A4 = ea
        move.l  d1,a3
        move.l  d4,a4
        move.l  d5,d0
        move.l  d3,d1
        jsr     rt_f64unpk
        move.l  d0,d2                   ; D2:D3 = mb
        move.l  d1,d3
        move.l  a4,d6
        sub.l   d4,d6
        add.l   #1023,d6
        move.l  d6,a4                   ; ea - eb + 1023
        move.l  a2,d0                   ; D0:D1 = the remainder, ma first
        move.l  a3,d1
        moveq   #0,d4                   ; D4:D5 = the quotient: ma / mb * 2^55, bit by bit,
        moveq   #0,d5                   ; each bit a borrow (inverted at the end): 56 bits,
        moveq   #55,d7                  ; the 53 kept, the rounding bit and one more
rt_f64d_3:
        sub.l   d3,d1
        subx.l  d2,d0
        addx.l  d5,d5
        addx.l  d4,d4
        btst    #0,d5
        beq     rt_f64d_4
        add.l   d3,d1                   ; it went below 0: back
        addx.l  d2,d0
rt_f64d_4:
        add.l   d1,d1
        addx.l  d0,d0
        dbra    d7,rt_f64d_3
        not.l   d4
        and.l   #$FFFFFF,d4
        not.l   d5
        lsl.l   #8,d4                   ; times 2^8: ma / mb * 2^63
        rol.l   #8,d5
        move.b  d5,d4
        clr.b   d5
        or.l    d1,d0
        beq     rt_f64d_5
        or.b    #1,d5                   ; a remainder: a sticky bit
rt_f64d_5:
        move.l  d4,d0
        move.l  d5,d1
        move.l  a4,d4
        move.l  a1,d6
        jmp     rt_f64pack

; Z clear if D4:D1 or D5:D3, the magnitudes of a and b, is a NaN
rt_f64nans:
        cmp.l   #$7FF00000,d4
        bhi     rt_f64nans_y
        bne     rt_f64nans_1
        tst.l   d1
        bne     rt_f64nans_y
rt_f64nans_1:
        cmp.l   #$7FF00000,d5
        bhi     rt_f64nans_y
        bne     rt_f64nans_n
        tst.l   d3
        bne     rt_f64nans_y
rt_f64nans_n:
        cmp.l   d0,d0                   ; Z set
        rts
rt_f64nans_y:
        moveq   #1,d7                   ; Z clear
        rts

; (CMP) ( r1 r2 -- n ): -1, 0 or 1 as r1 is below, equal to or above r2, 2 if one is a NaN
; (-0 equals 0)
rt_f64cmp:
        jsr     rt_f64args
        lea     12(a6),a6
        move.l  d0,d4
        bclr    #31,d4
        move.l  d2,d5
        bclr    #31,d5
        jsr     rt_f64nans
        bne     rt_f64cmp_un
        moveq   #0,d7
        move.l  d4,d6
        or.l    d1,d6
        or.l    d5,d6
        or.l    d3,d6
        beq     rt_f64cmp_ret           ; 0 = -0
        tst.l   d0                      ; each as a signed key: -|r| when negative
        bpl     rt_f64cmp_1
        neg.l   d1
        negx.l  d4
rt_f64cmp_1:
        tst.l   d2
        bpl     rt_f64cmp_2
        neg.l   d3
        negx.l  d5
rt_f64cmp_2:
        cmp.l   d5,d4
        bgt     rt_f64cmp_gt
        blt     rt_f64cmp_lt
        cmp.l   d3,d1
        beq     rt_f64cmp_ret
        bhi     rt_f64cmp_gt
rt_f64cmp_lt:
        moveq   #-1,d7
        rts
rt_f64cmp_gt:
        moveq   #1,d7
        rts
rt_f64cmp_un:
        moveq   #2,d7
rt_f64cmp_ret:
        rts

rt_f64unpk:
        move.l  d0,d4
        swap    d4
        and.l   #$7FF0,d4
        lsr.w   #4,d4                   ; the exponent field
        and.l   #$FFFFF,d0
        tst.w   d4
        beq     rt_f64unpk_1
        bset    #20,d0
        rts
rt_f64unpk_1:
        moveq   #1,d4                   ; subnormal: normalised
        tst.l   d0
        bne     rt_f64unpk_2
        move.l  d1,d0                   ; the high is 0: up by 21 at once
        lsr.l   #8,d0
        lsr.l   #3,d0
        lsl.l   #8,d1
        lsl.l   #8,d1
        lsl.l   #5,d1
        moveq   #-20,d4
        btst    #20,d0
        bne     rt_f64unpk_3
rt_f64unpk_2:
        add.l   d1,d1
        addx.l  d0,d0
        subq.l  #1,d4
        btst    #20,d0
        beq     rt_f64unpk_2
rt_f64unpk_3:
        rts

rt_f64pack:
        tst.l   d0
        bne     rt_f64pack_1
        move.l  d1,d0                   ; the high is 0: up by 32
        moveq   #0,d1
        sub.l   #32,d4
rt_f64pack_1:
        tst.l   d0
        bmi     rt_f64pack_3
rt_f64pack_2:
        subq.l  #1,d4                   ; up to bit 63
        add.l   d1,d1
        addx.l  d0,d0
        bpl     rt_f64pack_2
rt_f64pack_3:
        cmp.l   #2047,d4
        bge     rt_f64pack_inf
        tst.l   d4
        bgt     rt_f64pack_4
        moveq   #1,d5                   ; below the normal range: right by 1 - b
        sub.l   d4,d5
        moveq   #1,d4
        move.l  d0,d2
        move.l  d1,d3
        jsr     rt_f64shr
        move.l  d2,d0
        move.l  d3,d1
rt_f64pack_4:
        move.l  d1,d3
        and.l   #$7FF,d3                ; the 11 bits under the significand
        moveq   #11,d5
        lsr.l   d5,d1
        move.l  d0,d2
        moveq   #21,d5
        lsl.l   d5,d2
        or.l    d2,d1
        moveq   #11,d5
        lsr.l   d5,d0                   ; D0:D1 = m >> 11
        cmp.w   #$400,d3
        bcs     rt_f64pack_6
        bhi     rt_f64pack_5
        btst    #0,d1                   ; half: to even
        beq     rt_f64pack_6
rt_f64pack_5:
        moveq   #0,d5
        addq.l  #1,d1
        addx.l  d5,d0
rt_f64pack_6:
        subq.l  #1,d4                   ; bit 52 of the significand adds 1 to the exponent
        moveq   #20,d5
        lsl.l   d5,d4
        add.l   d4,d0
        or.l    d6,d0
        rts
rt_f64pack_inf:
        move.l  #$7FF00000,d0
        or.l    d6,d0
        moveq   #0,d1
        rts

rt_f64shr:
        tst.l   d5
        beq     rt_f64shr_ret
        cmp.l   #64,d5
        bcs     rt_f64shr_1
        moveq   #0,d2                   ; only a sticky bit left
        moveq   #1,d3
        rts
rt_f64shr_1:
        cmp.l   #32,d5
        bcs     rt_f64shr_2
        sub.l   #32,d5                  ; 32 or more: the low is the high >> (d - 32)
        move.l  d2,d7
        lsr.l   d5,d7
        neg.l   d5
        add.l   #32,d5
        lsl.l   d5,d2                   ; the high's bits shifted out (a count of 32: 0)
        or.l    d3,d2                   ; and the whole low
        move.l  d7,d3
        tst.l   d2
        beq     rt_f64shr_3
        or.b    #1,d3
rt_f64shr_3:
        moveq   #0,d2
rt_f64shr_ret:
        rts
rt_f64shr_2:
        move.l  d3,d7
        lsr.l   d5,d3                   ; low >> d
        neg.l   d5
        add.l   #32,d5                  ; 32 - d
        lsl.l   d5,d7                   ; the bits shifted out
        beq     rt_f64shr_4
        or.b    #1,d3
rt_f64shr_4:
        move.l  d2,d7
        lsl.l   d5,d7
        or.l    d7,d3                   ; and the high's low bits
        neg.l   d5
        add.l   #32,d5
        lsr.l   d5,d2
        rts

rt_f64mul32:
        move.l  d0,d2
        swap    d2                      ; xh
        move.l  d1,d3
        swap    d3                      ; yh
        move.l  d1,d5
        mulu.w  d0,d5                   ; xl * yl
        mulu.w  d3,d0                   ; xl * yh
        mulu.w  d2,d1                   ; xh * yl
        mulu.w  d2,d3                   ; xh * yh
        add.l   d1,d0                   ; the middle
        bcc     rt_f64mul32_1
        add.l   #$10000,d3
rt_f64mul32_1:
        move.l  d0,d1
        swap    d1
        clr.w   d1                      ; middle << 16
        clr.w   d0
        swap    d0                      ; middle >> 16
        add.l   d5,d1
        addx.l  d3,d0
        rts
