;! provides: rt_fsplus rt_fsminus rt_fsstar rt_fsslash rt_fstrunc rt_fsfloor rt_fsround
;! needs: rt_fplus rt_fminus rt_fstar rt_fslash rt_ftrunc rt_floor rt_fround
; --float f32-stack's arithmetic, in place on the float stack (lib/float/float-stack.fs):
; (FS+) (FS-) (FS*) (FS/) (FSTRUNC) (FSFLOOR) (FSROUND) ( a -- ). HL = a, the cell that
; points at the top float. The float stack is laid out as the data stack is (a float is two
; cells as 2! stores them, the high one first), so IX is pointed at it, the top float's high
; cell loaded as the TOS, and the data stack's word (fop.asm) called; its result is stored
; back. The caller pops the new TOS.
rt_fsplus:
        ld      de, rt_fplus
        jr      rt_fsop
rt_fsminus:
        ld      de, rt_fminus
        jr      rt_fsop
rt_fsstar:
        ld      de, rt_fstar
        jr      rt_fsop
rt_fsslash:
        ld      de, rt_fslash
        jr      rt_fsop
rt_fstrunc:
        ld      de, rt_ftrunc
        jr      rt_fsop
rt_fsfloor:
        ld      de, rt_floor
        jr      rt_fsop
rt_fsround:
        ld      de, rt_fround
rt_fsop:
        push    ix
        push    hl
        ld      ix, (hl)                ; the top float
        ld      hl, (ix+0)              ; its high cell, as the TOS
        lea     ix, ix+3                ; the data stack under it
        call    rt_fs_de
        ld      (ix-3), hl              ; the result's high cell, over its low one
        lea     de, ix-3
        pop     hl
        ld      (hl), de                ; the float stack's new top
        pop     ix
        ret
rt_fs_de:
        push    de
        ret
