;! provides: rt_fsplus rt_fsminus rt_fsstar rt_fsslash rt_fstrunc rt_fsfloor rt_fsround
;! needs: rt_fplus rt_fminus rt_fstar rt_fslash rt_ftrunc rt_floor rt_fround
; --float f32-stack's arithmetic, in place on the float stack (lib/float/float-stack.fs):
; (FS+) (FS-) (FS*) (FS/) (FSTRUNC) (FSFLOOR) (FSROUND) ( a -- ). D7 = a, the cell that
; points at the top float. The float stack is laid out as the data stack is (a float is two
; cells as 2! stores them, the high one first), so A6 is pointed at it, the top float's high
; cell popped into D7, and the data stack's word called; its result is pushed back. The
; caller pops the new TOS.
rt_fsplus:
        lea     rt_fplus,a0
        bra     rt_fsop
rt_fsminus:
        lea     rt_fminus,a0
        bra     rt_fsop
rt_fsstar:
        lea     rt_fstar,a0
        bra     rt_fsop
rt_fsslash:
        lea     rt_fslash,a0
        bra     rt_fsop
rt_fstrunc:
        lea     rt_ftrunc,a0
        bra     rt_fsop
rt_fsfloor:
        lea     rt_floor,a0
        bra     rt_fsop
rt_fsround:
        lea     rt_fround,a0
rt_fsop:
        move.l  a6,-(sp)
        move.l  d7,-(sp)                ; a
        move.l  d7,a1
        move.l  (a1),a6                 ; the top float
        move.l  (a6)+,d7                ; its high cell, as the TOS
        jsr     (a0)
        move.l  d7,-(a6)
        move.l  (sp)+,a1
        move.l  a6,(a1)                 ; the float stack's new top
        move.l  (sp)+,a6
        rts
