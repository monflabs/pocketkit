;! provides: rt_lshift rt_rshift
;! needs:
; LSHIFT RSHIFT ( x u -- x' ): 0 when u is 16 or more; a whole byte moved for 8 and more.

rt_lshift:
        jsr     rt_shift_a
        bcs     rt_shift_z
        cpy     #8
        bcc     rt_lshift_1
        lda     zr0
        sta     zr0+1
        lda     #0
        sta     zr0
        tya
        sbc     #8                      ; (C is set)
        tay
rt_lshift_1:
        dey
        bmi     rt_shift_r
        asl     zr0
        rol     zr0+1
        jmp     rt_lshift_1

rt_rshift:
        jsr     rt_shift_a
        bcs     rt_shift_z
        cpy     #8
        bcc     rt_rshift_1
        lda     zr0+1
        sta     zr0
        lda     #0
        sta     zr0+1
        tya
        sbc     #8
        tay
rt_rshift_1:
        dey
        bmi     rt_shift_r
        lsr     zr0+1
        ror     zr0
        jmp     rt_rshift_1

; Y = the count, x popped into zr0; C set when the count is 16 or more
rt_shift_a:
        ldy     zr0
        lda     rt_dlo,x
        sta     zr0
        lda     zr0+1
        pha
        lda     rt_dhi,x
        sta     zr0+1
        inx
        pla
        bne     rt_shift_a1
        cpy     #16
        rts
rt_shift_a1:
        sec
        rts
rt_shift_z:
        lda     #0
        sta     zr0
        sta     zr0+1
rt_shift_r:
        rts
