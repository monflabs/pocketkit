;! provides: rt_fslash rt_fslash_0
;! needs: rt_fget2 rt_fret rt_fcls rt_funpk rt_fpack rt_fnan rt_fspec rt_fsign2
; F/ ( r1 r2 -- r3 ), IEEE 754 binary32, as fmath.c's f32_div(): the significands' quotient,
; 32 bits by restoring division, the remainder a sticky bit.
rt_fslash:
        jsr     rt_fget2
        jsr     rt_fslash_0
        jmp     rt_fret

; f_r = f_a / f_b
rt_fslash_0:
        jsr     rt_fsign2
        ldx     #4
        jsr     rt_fcls
        sta     f_y
        ldx     #0
        jsr     rt_fcls
        cmp     #3
        beq     rt_fslash_nan
        ldy     f_y
        cpy     #3
        beq     rt_fslash_nan
        cmp     #2
        bne     rt_fslash_1
        cpy     #2                      ; infinite / infinite: NaN; infinite / x: infinite
        beq     rt_fslash_nan
        lda     #1
        jmp     rt_fspec
rt_fslash_1:
        cpy     #2                      ; x / infinite: zero
        beq     rt_fslash_z
        cpy     #0
        bne     rt_fslash_2
        cmp     #0                      ; 0 / 0: NaN; x / 0: infinite
        beq     rt_fslash_nan
        lda     #1
        jmp     rt_fspec
rt_fslash_2:
        cmp     #0                      ; 0 / x: zero
        beq     rt_fslash_z
        ldx     #0
        jsr     rt_funpk
        ldx     #4
        jsr     rt_funpk
        sec                             ; the exponent: ea - eb + 127
        lda     f_ea
        sbc     f_eb
        sta     f_ea
        lda     f_ea+1
        sbc     f_eb+1
        sta     f_ea+1
        clc
        lda     f_ea
        adc     #127
        sta     f_ea
        lda     f_ea+1
        adc     #0
        sta     f_ea+1
        lda     f_ma+1                  ; the remainder f_mp+4..7 = a's 24 bits
        sta     f_mp+4
        lda     f_ma+2
        sta     f_mp+5
        lda     f_ma+3
        sta     f_mp+6
        lda     #0
        sta     f_mp+7
        ldx     #32
rt_fslash_3:
        sec                             ; the remainder minus b's 24 bits, kept if no borrow
        lda     f_mp+4
        sbc     f_mb+1
        sta     f_y
        lda     f_mp+5
        sbc     f_mb+2
        sta     f_k
        lda     f_mp+6
        sbc     f_mb+3
        tay
        lda     f_mp+7
        sbc     #0
        bcc     rt_fslash_4
        sta     f_mp+7
        sty     f_mp+6
        lda     f_k
        sta     f_mp+5
        lda     f_y
        sta     f_mp+4
rt_fslash_4:
        rol     f_mp                    ; the quotient's bit: C
        rol     f_mp+1
        rol     f_mp+2
        rol     f_mp+3
        asl     f_mp+4                  ; the remainder one bit left
        rol     f_mp+5
        rol     f_mp+6
        rol     f_mp+7
        dex
        bne     rt_fslash_3
        lda     f_mp                    ; the quotient, the remainder a sticky bit
        sta     f_ma
        lda     f_mp+1
        sta     f_ma+1
        lda     f_mp+2
        sta     f_ma+2
        lda     f_mp+3
        sta     f_ma+3
        lda     f_mp+4
        ora     f_mp+5
        ora     f_mp+6
        ora     f_mp+7
        beq     rt_fslash_5
        lda     f_ma
        ora     #1
        sta     f_ma
rt_fslash_5:
        jmp     rt_fpack
rt_fslash_nan:
        jmp     rt_fnan
rt_fslash_z:
        lda     #0
        jmp     rt_fspec
