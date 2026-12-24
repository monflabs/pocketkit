;! provides: rt_dtos
;! needs: rt_throw
; D>S: the double (D7 high, (A6) low) must fit in a cell, signed or unsigned
; (-2147483648 .. 4294967295), else THROW -11, as in Forth850.
rt_dtos:
        move.l  (a6)+,d0
        tst.l   d7
        beq.s   rt_dtos_ok              ; 0 .. 4294967295
        addq.l  #1,d7
        bne.s   rt_dtos_err             ; the high cell is not -1
        tst.l   d0
        bpl.s   rt_dtos_err
rt_dtos_ok:
        move.l  d0,d7
        rts
rt_dtos_err:
        moveq   #-11,d7
        jmp     rt_throw
