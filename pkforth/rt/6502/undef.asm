;! provides: rt_undef
;! needs: rt_throw
; A DEFER word used before IS: THROW -256.
rt_undef:
        dex
        lda     zr0
        sta     rt_dlo,x
        lda     zr0+1
        sta     rt_dhi,x
        lda     #0
        sta     zr0
        lda     #$FF
        sta     zr0+1
        jmp     rt_throw
