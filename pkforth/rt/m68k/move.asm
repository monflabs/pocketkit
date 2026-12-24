;! provides: rt_move rt_cmove rt_cmoveup rt_fill
;! needs:
; MOVE CMOVE CMOVE> ( src dst u -- ), FILL ( addr u char -- ), byte by byte.
rt_move:
        move.l  (a6),d0                 ; dst
        cmp.l   4(a6),d0
        bhi.s   rt_cmoveup              ; above the source: copy from the end
rt_cmove:
        move.l  (a6)+,a1
        move.l  (a6)+,a0
        move.l  d7,d0
        move.l  (a6)+,d7
        bra.s   rt_cmove_2
rt_cmove_1:
        move.b  (a0)+,(a1)+
rt_cmove_2:
        subq.l  #1,d0
        bcc.s   rt_cmove_1
        rts
rt_cmoveup:
        move.l  (a6)+,a1
        move.l  (a6)+,a0
        move.l  d7,d0
        move.l  (a6)+,d7
        add.l   d0,a0
        add.l   d0,a1
        bra.s   rt_cmoveup_2
rt_cmoveup_1:
        move.b  -(a0),-(a1)
rt_cmoveup_2:
        subq.l  #1,d0
        bcc.s   rt_cmoveup_1
        rts
rt_fill:
        move.l  d7,d1
        move.l  (a6)+,d0
        move.l  (a6)+,a0
        move.l  (a6)+,d7
        bra.s   rt_fill_2
rt_fill_1:
        move.b  d1,(a0)+
rt_fill_2:
        subq.l  #1,d0
        bcc.s   rt_fill_1
        rts
