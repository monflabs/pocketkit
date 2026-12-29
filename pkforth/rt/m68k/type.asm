;! provides: rt_type rt_typer
;! needs: rt_emit
; TYPE ( addr u -- ) through EMIT, which keeps every register.
rt_type:
        move.l  d7,d1
        move.l  (a6)+,a0
        move.l  (a6)+,d7
; TYPE with its operands in registers: A0 = addr, D1 = u. Keeps the others but D0.
rt_typer:
        bra.s   rt_typer_2
rt_typer_1:
        move.b  (a0)+,d0
        jsr     rt_emit
rt_typer_2:
        subq.l  #1,d1
        bcc.s   rt_typer_1
        rts
