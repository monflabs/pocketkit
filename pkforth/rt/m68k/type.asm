;! provides: rt_type
;! needs: rt_emit
; TYPE ( addr u -- ) through EMIT.
rt_type:
        move.l  d7,d1
        move.l  (a6)+,a0
        move.l  (a6)+,d7
        bra.s   rt_type_2
rt_type_1:
        move.b  (a0)+,d0
        jsr     rt_emit
rt_type_2:
        subq.l  #1,d1
        bcc.s   rt_type_1
        rts
