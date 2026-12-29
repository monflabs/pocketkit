;! provides: rt_fsplus rt_fsminus rt_fsstar rt_fsslash rt_fstrunc rt_fsfloor rt_fsround
;! needs: rt_fplus rt_fminus rt_fstar rt_fslash rt_ftrunc rt_floor rt_fround
; --float f32-stack's arithmetic, in place on the float stack (lib/float/float-stack.fs):
; (FS+) (FS-) (FS*) (FS/) (FSTRUNC) (FSFLOOR) (FSROUND) ( a -- ). D = a, the cell that
; points at the top float. The float stack is laid out as the data stack is (a float is two
; cells as 2! stores them, the high one first), so U is pointed at it, the top float's high
; cell popped into D, and the data stack's word called; its result is pushed back. The
; caller pops the new TOS.
rt_fsplus:
        ldx     #rt_fplus
        bra     rt_fsop
rt_fsminus:
        ldx     #rt_fminus
        bra     rt_fsop
rt_fsstar:
        ldx     #rt_fstar
        bra     rt_fsop
rt_fsslash:
        ldx     #rt_fslash
        bra     rt_fsop
rt_fstrunc:
        ldx     #rt_ftrunc
        bra     rt_fsop
rt_fsfloor:
        ldx     #rt_floor
        bra     rt_fsop
rt_fsround:
        ldx     #rt_fround
rt_fsop:
        pshs    d,u
        ldu     [,s]                    ; the top float
        pulu    d                       ; its high cell, as the TOS
        jsr     ,x
        pshu    d
        stu     [,s]                    ; the float stack's new top
        puls    d,u,pc
