;! provides: rt_umstar rt_mul rt_mstar
;! needs: rt_dnegate
; Multiplication by shift and add.

; UM* ( u1 u2 -- ud ): u1 (the multiplier) shifted out of zw+4, the product in zw..zw+3
rt_umstar:
        lda     rt_dlo,x
        sta     zw+4
        lda     rt_dhi,x
        sta     zw+5
        lda     #0
        sta     zw+2
        sta     zw+3
        ldy     #16
rt_umstar_1:
        lsr     zw+5                    ; the multiplier's next bit
        ror     zw+4
        lda     zw+3
        bcc     rt_umstar_2
        clc                             ; the high half + u2
        lda     zw+2
        adc     zr0
        sta     zw+2
        lda     zw+3
        adc     zr0+1
rt_umstar_2:
        ror     a                       ; the product one bit right, the carry into its top
        sta     zw+3
        ror     zw+2
        ror     zw+1
        ror     zw
        dey
        bne     rt_umstar_1
        lda     zw                      ; the low cell under the high one
        sta     rt_dlo,x
        lda     zw+1
        sta     rt_dhi,x
        lda     zw+2
        sta     zr0
        lda     zw+3
        sta     zr0+1
        rts

; * ( n1 n2 -- n ): n1 shifted left in zw, added to zw+2 for each bit of n2, until n2 is 0
rt_mul:
        lda     rt_dlo,x
        sta     zw
        lda     rt_dhi,x
        sta     zw+1
        inx
        lda     #0
        sta     zw+2
        sta     zw+3
rt_mul_1:
        lda     zr0
        ora     zr0+1
        beq     rt_mul_3
        lsr     zr0+1
        ror     zr0
        bcc     rt_mul_2
        clc
        lda     zw+2
        adc     zw
        sta     zw+2
        lda     zw+3
        adc     zw+1
        sta     zw+3
rt_mul_2:
        asl     zw
        rol     zw+1
        jmp     rt_mul_1
rt_mul_3:
        lda     zw+2
        sta     zr0
        lda     zw+3
        sta     zr0+1
        rts

; M* ( n1 n2 -- d ): UM* of the magnitudes, negated when the signs differ (zr1)
rt_mstar:
        lda     rt_dhi,x
        eor     zr0+1
        sta     zr1
        lda     rt_dhi,x
        bpl     rt_mstar_1
        sec
        lda     #0
        sbc     rt_dlo,x
        sta     rt_dlo,x
        lda     #0
        sbc     rt_dhi,x
        sta     rt_dhi,x
rt_mstar_1:
        lda     zr0+1
        bpl     rt_mstar_2
        sec
        lda     #0
        sbc     zr0
        sta     zr0
        lda     #0
        sbc     zr0+1
        sta     zr0+1
rt_mstar_2:
        jsr     rt_umstar
        lda     zr1
        bpl     rt_mstar_3
        jmp     rt_dnegate
rt_mstar_3:
        rts
