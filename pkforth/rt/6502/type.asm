;! provides: rt_type
;! needs: rt_emit rt_pop
; TYPE ( addr u -- ) through EMIT, which keeps every register: zw the address, Y the offset in
; its page, the count in zr0.
rt_type:
        lda     rt_dlo,x
        sta     zw
        lda     rt_dhi,x
        sta     zw+1
        inx
        ldy     #0
rt_type_1:
        lda     zr0
        bne     rt_type_2
        lda     zr0+1
        beq     rt_type_4
        dec     zr0+1
rt_type_2:
        dec     zr0
        lda     (zw),y
        jsr     rt_emit
        iny
        bne     rt_type_1
        inc     zw+1
        jmp     rt_type_1
rt_type_4:
        jmp     rt_pop
