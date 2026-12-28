;! provides: rt_fsplus rt_fsminus rt_fsstar rt_fsslash rt_fstrunc rt_fsfloor rt_fsround
;! needs: rt_fplus rt_fminus rt_fstar rt_fslash rt_ftrunc rt_floor rt_fround
; --float f32-stack's arithmetic, in place on the float stack (lib/float/float-stack.fs):
; (FS+) (FS-) (FS*) (FS/) (FSTRUNC) (FSFLOOR) (FSROUND) ( a -- ). BX = a, the cell that
; points at the top float. The float stack is laid out as the data stack is (a float is two
; cells as 2! stores them, the high one first), so SI is pointed at it, the top float's high
; cell popped into BX, and the data stack's word called; its result is pushed back. The
; caller pops the new TOS.
rt_fsplus:
        mov     ax,rt_fplus
        jmp     rt_fsop
rt_fsminus:
        mov     ax,rt_fminus
        jmp     rt_fsop
rt_fsstar:
        mov     ax,rt_fstar
        jmp     rt_fsop
rt_fsslash:
        mov     ax,rt_fslash
        jmp     rt_fsop
rt_fstrunc:
        mov     ax,rt_ftrunc
        jmp     rt_fsop
rt_fsfloor:
        mov     ax,rt_floor
        jmp     rt_fsop
rt_fsround:
        mov     ax,rt_fround
rt_fsop:
        push    si
        push    bx                      ; a
        mov     si,[bx]                 ; the top float
        mov     bx,[si]                 ; its high cell, as the TOS
        inc     si
        inc     si
        call    ax
        dec     si
        dec     si
        mov     [si],bx
        pop     bx
        mov     [bx],si                 ; the float stack's new top
        pop     si
        ret
