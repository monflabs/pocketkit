;! provides: rt_udiv64 rt_sdivmod rt_umslmod rt_smrem rt_fmmod rt_slmod rt_slash rt_mod rt_starslmod rt_starslash
;! needs: rt_mstar
; Division, 64 by 32 bits. The 68000's DIVU divides 32 by 16 bits, with a quotient of 16 bits:
; two of them do when the high cell is 0 and the divisor is below 65536; else shift and subtract.
; rt_udiv64: D0:D1 (high:low) / D2 unsigned -> D1 = quotient, D0 = remainder; undefined when
;   D2 = 0 or the quotient does not fit (as in Forth850). Changes D3.
; rt_sdivmod: the same, signed, rounded toward zero. Changes D3-D5.
; The others are the Forth words on the data stack (TOS in D7, the rest at A6):
;   UM/MOD SM/REM FM/MOD ( d n -- rem quot ), /MOD ( n m -- rem quot ), / MOD,
;   */MOD ( n1 n2 n3 -- rem quot ), */.
rt_udiv64:
;! speed
        tst.l   d0
        bne.s   rt_udiv64_0
        tst.l   d2                      ; (DIVU by 0 is an exception)
        beq.s   rt_udiv64_0
        cmp.l   #$10000,d2
        bcc.s   rt_udiv64_0
        move.l  d1,d3
        clr.w   d3
        swap    d3                      ; the high word / D2, its remainder
        divu    d2,d3
        move.w  d3,d0                   ; the quotient's high word
        move.w  d1,d3                   ; the remainder and the low word, / D2
        divu    d2,d3
        swap    d0
        move.w  d3,d0
        move.l  d0,d1
        clr.w   d3
        swap    d3
        move.l  d3,d0
        rts
rt_udiv64_0:
;! end
        moveq   #31,d3
rt_udiv64_1:
        add.l   d1,d1
        addx.l  d0,d0                   ; C: a 33rd bit, certainly not below the divisor
        bcs.s   rt_udiv64_2
        cmp.l   d2,d0
        bcs.s   rt_udiv64_3
rt_udiv64_2:
        sub.l   d2,d0
        addq.l  #1,d1
rt_udiv64_3:
        dbf     d3,rt_udiv64_1
        rts
rt_sdivmod:
        move.l  d0,d4                   ; the sign of the remainder
        move.l  d0,d5
        eor.l   d2,d5                   ; the sign of the quotient
        tst.l   d0
        bpl.s   rt_sdivmod_1
        neg.l   d1
        negx.l  d0
rt_sdivmod_1:
        tst.l   d2
        bpl.s   rt_sdivmod_2
        neg.l   d2
rt_sdivmod_2:
        bsr     rt_udiv64
        tst.l   d4
        bpl.s   rt_sdivmod_3
        neg.l   d0
rt_sdivmod_3:
        tst.l   d5
        bpl.s   rt_sdivmod_4
        neg.l   d1
rt_sdivmod_4:
        rts
rt_umslmod:
        move.l  d7,d2
        move.l  (a6)+,d0
        move.l  (a6),d1
        bsr     rt_udiv64
        move.l  d0,(a6)
        move.l  d1,d7
        rts
rt_smrem:
        move.l  d7,d2
        move.l  (a6)+,d0
        move.l  (a6),d1
        bsr     rt_sdivmod
        move.l  d0,(a6)
        move.l  d1,d7
        rts
; FM/MOD: floored. After SM/REM, when the remainder is not zero and its sign differs from
; the divisor's: remainder + divisor, quotient - 1.
rt_fmmod:
        move.l  d7,d6
        bsr     rt_smrem
        move.l  (a6),d0
        beq.s   rt_fmmod_1
        eor.l   d6,d0
        bpl.s   rt_fmmod_1
        add.l   d6,(a6)
        subq.l  #1,d7
rt_fmmod_1:
        rts
rt_slmod:
        move.l  d7,d2
        move.l  (a6),d1
        move.l  d1,d0
        add.l   d0,d0
        subx.l  d0,d0                   ; the sign, as the high cell
        bsr     rt_sdivmod
        move.l  d0,(a6)
        move.l  d1,d7
        rts
rt_slash:
        bsr     rt_slmod
        addq.l  #4,a6
        rts
rt_mod:
        bsr     rt_slmod
        move.l  (a6)+,d7
        rts
rt_starslmod:
        move.l  d7,-(sp)                ; n3
        move.l  (a6)+,d7                ; n2, with n1 at (A6)
        bsr     rt_mstar                ; (A6) = low, D7 = high
        move.l  (sp)+,d2
        move.l  d7,d0
        move.l  (a6),d1
        bsr     rt_sdivmod
        move.l  d0,(a6)
        move.l  d1,d7
        rts
rt_starslash:
        bsr     rt_starslmod
        addq.l  #4,a6
        rts
