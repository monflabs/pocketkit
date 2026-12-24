;! provides: rt_mul rt_umul64 rt_umstar rt_mstar
;! needs:
; Multiplication, from the 68000's 16 x 16 -> 32 MULU. Runtime routines may change D0-D6
; and A0-A4.
; rt_mul: D7 = (A6)+ * D7, the low cell (*).
; rt_umul64: D0 * D1 unsigned -> D0 = high cell, D1 = low cell. Changes D2-D5.
; rt_umstar, rt_mstar: UM* and M* ( x1 x2 -- d ) on the data stack.
rt_mul:
        move.l  (a6)+,d0                ; a
        move.l  d0,d1
        swap    d1
        mulu    d7,d1                   ; a.hi * b.lo
        move.l  d7,d2
        swap    d2
        mulu    d0,d2                   ; a.lo * b.hi
        add.w   d2,d1                   ; only the low 16 bits of the middle sum count
        swap    d1
        clr.w   d1                      ; << 16
        mulu    d0,d7                   ; a.lo * b.lo
        add.l   d1,d7
        rts
rt_umul64:
        move.l  d0,d2
        swap    d2                      ; d2.w = a.hi
        move.l  d1,d3
        swap    d3                      ; d3.w = b.hi
        move.w  d0,d4
        mulu    d1,d4                   ; low = a.lo * b.lo
        move.w  d2,d5
        mulu    d1,d5                   ; a.hi * b.lo
        mulu    d3,d0                   ; a.lo * b.hi
        mulu    d2,d3                   ; high = a.hi * b.hi
        add.l   d0,d5                   ; the middle sum, 33 bits
        bcc.s   rt_umul64_1
        add.l   #$10000,d3              ; its carry is bit 48 of the product
rt_umul64_1:
        move.l  d5,d0
        swap    d0
        clr.w   d0                      ; middle << 16
        add.l   d0,d4                   ; low
        clr.w   d5
        swap    d5                      ; middle >> 16
        addx.l  d5,d3                   ; high, with the carry of the low cell
        move.l  d3,d0
        move.l  d4,d1
        rts
rt_umstar:
        move.l  (a6),d0
        move.l  d7,d1
        bsr     rt_umul64
        move.l  d1,(a6)
        move.l  d0,d7
        rts
rt_mstar:
        move.l  (a6),d0
        move.l  d7,d1
        move.l  d0,d6
        eor.l   d1,d6                   ; the sign of the product
        tst.l   d0
        bpl.s   rt_mstar_1
        neg.l   d0
rt_mstar_1:
        tst.l   d1
        bpl.s   rt_mstar_2
        neg.l   d1
rt_mstar_2:
        bsr     rt_umul64
        tst.l   d6
        bpl.s   rt_mstar_3
        neg.l   d1
        negx.l  d0
rt_mstar_3:
        move.l  d1,(a6)
        move.l  d0,d7
        rts
