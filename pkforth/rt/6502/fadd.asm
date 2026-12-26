;! provides: rt_fplus rt_fminus rt_fplus_0
;! needs: rt_fget2 rt_fret rt_fcls rt_funpk rt_fpack rt_fnan rt_fspec
; F+ and F- ( r1 r2 -- r3 ), IEEE 754 binary32, as fmath.c's f32_add(). The smaller operand's
; significand is shifted right to the larger's exponent, the bits out kept as a sticky bit,
; then added or subtracted, and rounded once (rt_fpack).
rt_fplus:
        jsr     rt_fget2
        jsr     rt_fplus_0
        jmp     rt_fret
rt_fminus:
        jsr     rt_fget2
        lda     f_b+3                   ; a - b = a + -b
        eor     #$80
        sta     f_b+3
        jsr     rt_fplus_0
        jmp     rt_fret

; f_r = f_a + f_b
rt_fplus_0:
        ldx     #4
        jsr     rt_fcls
        sta     f_y                     ; b's class
        ldx     #0
        jsr     rt_fcls
        cmp     #3
        beq     rt_fplus_nan
        ldy     f_y
        cpy     #3
        beq     rt_fplus_nan
        cmp     #2
        bne     rt_fplus_1
        cpy     #2                      ; a infinite: NaN if b is the opposite infinity, else a
        bne     rt_fplus_a
        lda     f_a+3
        eor     f_b+3
        bmi     rt_fplus_nan
        bpl     rt_fplus_a
rt_fplus_1:
        cpy     #2
        beq     rt_fplus_b              ; b infinite
        cmp     #0
        bne     rt_fplus_2
        cpy     #0                      ; a zero: b, or -0 when both are -0
        bne     rt_fplus_b
        lda     f_a+3
        and     f_b+3
        and     #$80
        sta     f_sg
        lda     #0
        jmp     rt_fplus_z
rt_fplus_2:
        cpy     #0
        beq     rt_fplus_a              ; b zero
        jmp     rt_fplus_3
rt_fplus_nan:
        jmp     rt_fnan
rt_fplus_a:
        ldx     #0
        beq     rt_fplus_c
rt_fplus_b:
        ldx     #4
rt_fplus_c:
        lda     f_a,x                   ; f_r = the operand at f_a,X
        sta     f_r
        lda     f_a+1,x
        sta     f_r+1
        lda     f_a+2,x
        sta     f_r+2
        lda     f_a+3,x
        sta     f_r+3
        rts
rt_fplus_3:
        ldx     #0
        jsr     rt_funpk
        ldx     #4
        jsr     rt_funpk
        lda     f_a+3                   ; the signs: f_sg a's, f_y b's
        and     #$80
        sta     f_sg
        lda     f_b+3
        and     #$80
        sta     f_y
        sec                             ; a the larger magnitude: exponent, then significand
        lda     f_ea
        sbc     f_eb
        lda     f_ea+1
        sbc     f_eb+1
        bvc     rt_fplus_4
        eor     #$80
rt_fplus_4:
        bmi     rt_fplus_sw
        lda     f_ea
        cmp     f_eb
        bne     rt_fplus_6
        lda     f_ea+1
        cmp     f_eb+1
        bne     rt_fplus_6
        lda     f_ma
        cmp     f_mb
        lda     f_ma+1
        sbc     f_mb+1
        lda     f_ma+2
        sbc     f_mb+2
        lda     f_ma+3
        sbc     f_mb+3
        bcs     rt_fplus_6
rt_fplus_sw:
        ldx     #3                      ; exchange: significands, exponents and signs
rt_fplus_5:
        lda     f_ma,x
        ldy     f_mb,x
        sta     f_mb,x
        sty     f_ma,x
        dex
        bpl     rt_fplus_5
        lda     f_ea
        ldy     f_eb
        sta     f_eb
        sty     f_ea
        lda     f_ea+1
        ldy     f_eb+1
        sta     f_eb+1
        sty     f_ea+1
        lda     f_sg
        ldy     f_y
        sta     f_y
        sty     f_sg
rt_fplus_6:
        sec                             ; d = the exponents' difference, in f_k (32: all out)
        lda     f_ea
        sbc     f_eb
        tay
        lda     f_ea+1
        sbc     f_eb+1
        bne     rt_fplus_far
        cpy     #32
        bcs     rt_fplus_far
        sty     f_k
        lda     #0
        sta     f_eb                    ; (the sticky bit, in f_eb now)
rt_fplus_7:
        lda     f_k                     ; whole bytes
        cmp     #8
        bcc     rt_fplus_8
        lda     f_mb
        ora     f_eb
        sta     f_eb
        lda     f_mb+1
        sta     f_mb
        lda     f_mb+2
        sta     f_mb+1
        lda     f_mb+3
        sta     f_mb+2
        lda     #0
        sta     f_mb+3
        lda     f_k
        sbc     #8
        sta     f_k
        jmp     rt_fplus_7
rt_fplus_8:
        ldy     f_k                     ; then bits
        beq     rt_fplus_10
rt_fplus_9:
        lsr     f_mb+3
        ror     f_mb+2
        ror     f_mb+1
        ror     f_mb
        bcc     rt_fplus_9a
        lda     #1
        sta     f_eb
rt_fplus_9a:
        dey
        bne     rt_fplus_9
rt_fplus_10:
        lda     f_eb                    ; the sticky bit into bit 0
        beq     rt_fplus_11
        lda     f_mb
        ora     #1
        sta     f_mb
        jmp     rt_fplus_11
rt_fplus_far:
        lda     #1                      ; b only a sticky bit
        sta     f_mb
        lda     #0
        sta     f_mb+1
        sta     f_mb+2
        sta     f_mb+3
rt_fplus_11:
        lda     f_sg
        eor     f_y
        bmi     rt_fplus_sub
        clc                             ; the same signs: added
        lda     f_ma
        adc     f_mb
        sta     f_ma
        lda     f_ma+1
        adc     f_mb+1
        sta     f_ma+1
        lda     f_ma+2
        adc     f_mb+2
        sta     f_ma+2
        lda     f_ma+3
        adc     f_mb+3
        sta     f_ma+3
        bcc     rt_fplus_p
        ror     f_ma+3                  ; a carry out: one bit right, the bit out kept as sticky
        ror     f_ma+2
        ror     f_ma+1
        ror     f_ma
        bcc     rt_fplus_12
        lda     f_ma
        ora     #1
        sta     f_ma
rt_fplus_12:
        inc     f_ea
        bne     rt_fplus_p
        inc     f_ea+1
rt_fplus_p:
        jmp     rt_fpack
rt_fplus_sub:
        sec                             ; different signs: the smaller subtracted
        lda     f_ma
        sbc     f_mb
        sta     f_ma
        lda     f_ma+1
        sbc     f_mb+1
        sta     f_ma+1
        lda     f_ma+2
        sbc     f_mb+2
        sta     f_ma+2
        lda     f_ma+3
        sbc     f_mb+3
        sta     f_ma+3
        ora     f_ma+2
        ora     f_ma+1
        ora     f_ma
        bne     rt_fplus_p
        sta     f_sg                    ; x - x = +0
rt_fplus_z:
        jmp     rt_fspec
