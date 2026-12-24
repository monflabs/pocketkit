;! provides: rt_fop2
;! needs:
; The binary floating-point words in --size mode (rt_fplus ...): HL = the routine of
; float runtime to call (fmath_*.asm), BC = the high cell of r2, on the stack: the return
; address, r2's low cell, r1. Calls the routine with BCDE = r2, BCDE' = r1 and leaves the
; result as the TOS.
rt_fop2:
        exx
        pop     hl                      ; HL' = return address
        exx
        pop     de                      ; BCDE = r2
        exx
        pop     bc
        pop     de                      ; BCDE' = r1
        push    hl                      ; the return address back
        exx
        call    rt_fop2_hl
        pop     hl
        push    de                      ; the low cell of the result
        push    hl
        ld      h, b
        ld      l, c                    ; the high cell
        ret
rt_fop2_hl:
        jp      (hl)
