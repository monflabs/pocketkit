;! provides: rt_uncaught
;! needs: rt_emit rt_exit rt_udiv64
; An exception reached the top: show "ERROR n" (silent for -1 ABORT, -2 ABORT" and
; -56 QUIT, as in Forth850) and leave the program. D7 = n.
rt_uncaught:
        moveq   #-1,d0
        cmp.l   d0,d7
        beq.s   rt_uncaught_q
        moveq   #-2,d0
        cmp.l   d0,d7
        beq.s   rt_uncaught_q
        moveq   #-56,d0
        cmp.l   d0,d7
        beq.s   rt_uncaught_q
        lea     rt_uncaught_msg,a2
rt_uncaught_1:
        move.b  (a2)+,d0
        beq.s   rt_uncaught_2
        jsr     rt_emit
        bra.s   rt_uncaught_1
rt_uncaught_2:
        move.l  d7,d1
        bpl.s   rt_uncaught_3
        moveq   #'-',d0
        jsr     rt_emit
        neg.l   d1
rt_uncaught_3:
        moveq   #0,d6                   ; digits pushed
rt_uncaught_4:
        moveq   #0,d0
        moveq   #10,d2
        bsr     rt_udiv64               ; D1 = n / 10, D0 = n mod 10
        add.b   #'0',d0
        move.w  d0,-(sp)
        addq.w  #1,d6
        tst.l   d1
        bne.s   rt_uncaught_4
rt_uncaught_5:
        move.w  (sp)+,d0
        jsr     rt_emit
        subq.w  #1,d6
        bne.s   rt_uncaught_5
        moveq   #10,d0
        jsr     rt_emit
rt_uncaught_q:
        jmp     rt_exit
rt_uncaught_msg:
        dc.b    "ERROR ",0
        even
