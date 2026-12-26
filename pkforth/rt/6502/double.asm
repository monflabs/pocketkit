;! provides: rt_dnegate rt_dabs rt_stod rt_mplus rt_dplus rt_dminus rt_d2star rt_d2slash rt_dtos rt_dzeq rt_dzlt rt_deq rt_dlt rt_dult
;! needs: rt_throw rt_true rt_false
; Double cells: the high cell on top (in zr0 when it is the TOS), the low cell under it.

; DNEGATE
rt_dnegate:
        sec
        lda     #0
        sbc     rt_dlo,x
        sta     rt_dlo,x
        lda     #0
        sbc     rt_dhi,x
        sta     rt_dhi,x
        lda     #0
        sbc     zr0
        sta     zr0
        lda     #0
        sbc     zr0+1
        sta     zr0+1
        rts

; DABS
rt_dabs:
        lda     zr0+1
        bmi     rt_dnegate
        rts

; S>D: the TOS under its sign
rt_stod:
        dex
        lda     zr0
        sta     rt_dlo,x
        lda     zr0+1
        sta     rt_dhi,x
        asl     a
        lda     #0
        adc     #$FF
        eor     #$FF
        sta     zr0
        sta     zr0+1
        rts

; M+ ( d n -- d ): n with its sign (zw) added
rt_mplus:
        lda     zr0+1
        asl     a
        lda     #0
        adc     #$FF
        eor     #$FF
        sta     zw
        clc
        lda     rt_dlo+1,x
        adc     zr0
        sta     rt_dlo+1,x
        lda     rt_dhi+1,x
        adc     zr0+1
        sta     rt_dhi+1,x
        lda     rt_dlo,x
        adc     zw
        sta     zr0
        lda     rt_dhi,x
        adc     zw
        sta     zr0+1
        inx
        rts

; D+ D- ( d1 d2 -- d ): d1's low cell at X+2, its high at X+1; d2's low at X, its high in zr0
rt_dplus:
        clc
        lda     rt_dlo+2,x
        adc     rt_dlo,x
        sta     rt_dlo+2,x
        lda     rt_dhi+2,x
        adc     rt_dhi,x
        sta     rt_dhi+2,x
        lda     rt_dlo+1,x
        adc     zr0
        sta     zr0
        lda     rt_dhi+1,x
        adc     zr0+1
        sta     zr0+1
        inx
        inx
        rts
rt_dminus:
        sec
        lda     rt_dlo+2,x
        sbc     rt_dlo,x
        sta     rt_dlo+2,x
        lda     rt_dhi+2,x
        sbc     rt_dhi,x
        sta     rt_dhi+2,x
        lda     rt_dlo+1,x
        sbc     zr0
        sta     zr0
        lda     rt_dhi+1,x
        sbc     zr0+1
        sta     zr0+1
        inx
        inx
        rts

; D2* D2/
rt_d2star:
        asl     rt_dlo,x
        rol     rt_dhi,x
        rol     zr0
        rol     zr0+1
        rts
rt_d2slash:
        lda     zr0+1
        cmp     #$80
        ror     zr0+1
        ror     zr0
        ror     rt_dhi,x
        ror     rt_dlo,x
        rts

; D>S: the double must fit in a cell, signed or unsigned (-32768 .. 65535), else THROW -11
rt_dtos:
        lda     zr0+1
        bne     rt_dtos_n
        lda     zr0
        bne     rt_dtos_e
rt_dtos_ok:
        lda     rt_dlo,x
        sta     zr0
        lda     rt_dhi,x
        sta     zr0+1
        inx
        rts
rt_dtos_n:
        cmp     #$FF
        bne     rt_dtos_e
        lda     zr0
        cmp     #$FF
        bne     rt_dtos_e
        lda     rt_dhi,x
        bmi     rt_dtos_ok
rt_dtos_e:
        inx
        lda     #$F5
        sta     zr0
        lda     #$FF
        sta     zr0+1
        jmp     rt_throw

; D0= D0<
rt_dzeq:
        lda     zr0
        ora     zr0+1
        ora     rt_dlo,x
        ora     rt_dhi,x
        inx
        tay
        beq     rt_dzeq_t
        jmp     rt_false
rt_dzeq_t:
        jmp     rt_true
rt_dzlt:
        inx
        lda     zr0+1
        bmi     rt_dzeq_t
        jmp     rt_false

; D= D< DU< ( d1 d2 -- f )
rt_deq:
        lda     rt_dlo+2,x
        cmp     rt_dlo,x
        bne     rt_deq_f
        lda     rt_dhi+2,x
        cmp     rt_dhi,x
        bne     rt_deq_f
        lda     rt_dlo+1,x
        cmp     zr0
        bne     rt_deq_f
        lda     rt_dhi+1,x
        cmp     zr0+1
        bne     rt_deq_f
        inx
        inx
        inx
        jmp     rt_true
rt_deq_f:
        inx
        inx
        inx
        jmp     rt_false
rt_dlt:
        jsr     rt_dsub
        bvc     rt_dlt_1
        eor     #$80
rt_dlt_1:
        bmi     rt_dzeq_t
        jmp     rt_false
rt_dult:
        jsr     rt_dsub
        bcc     rt_dzeq_t
        jmp     rt_false
; C, V, N and A: d1 - d2's high byte; the three cells under the TOS popped first (their bytes
; stay below X)
rt_dsub:
        inx
        inx
        inx
        lda     rt_dlo-1,x
        cmp     rt_dlo-3,x
        lda     rt_dhi-1,x
        sbc     rt_dhi-3,x
        lda     rt_dlo-2,x
        sbc     zr0
        lda     rt_dhi-2,x
        sbc     zr0+1
        rts
