;! provides: rt_type rt_typer
;! needs: rt_emit rt_pop
; TYPE ( addr u -- ) through EMIT, which keeps every register and the zero page.
rt_type:
        lda     rt_dlo,x
        sta     zw
        lda     rt_dhi,x
        sta     zw+1
        inx
        lda     zr0
        sta     zw+2
        lda     zr0+1
        sta     zw+3
        jsr     rt_pop
; TYPE with its operands in the zero page: zw = addr, zw+2 = u. Keeps X and zr0 to zr5.
rt_typer:
        ldy     #0
rt_typer_1:
        lda     zw+2
        bne     rt_typer_2
        lda     zw+3
        beq     rt_typer_3
        dec     zw+3
rt_typer_2:
        dec     zw+2
        lda     (zw),y
        jsr     rt_emit
        iny
        bne     rt_typer_1
        inc     zw+1
        bne     rt_typer_1
rt_typer_3:
        rts
