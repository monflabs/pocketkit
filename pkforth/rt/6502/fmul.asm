;! provides: rt_fstar rt_fstar_0
;! needs: rt_fget2 rt_fret rt_fcls rt_funpk rt_fpack rt_fnan rt_fspec rt_fsign2
; F* ( r1 r2 -- r3 ), IEEE 754 binary32, as fmath.c's f32_mul(): the significands' product,
; 48 bits by shift and add, its top 32 bits rounded (the 16 under them a sticky bit).
rt_fstar:
        jsr     rt_fget2
        jsr     rt_fstar_0
        jmp     rt_fret

; f_r = f_a * f_b
rt_fstar_0:
        jsr     rt_fsign2
        ldx     #4
        jsr     rt_fcls
        sta     f_y
        ldx     #0
        jsr     rt_fcls
        cmp     #3
        beq     rt_fstar_nan
        ldy     f_y
        cpy     #3
        beq     rt_fstar_nan
        cmp     #2                      ; an infinity: NaN times a zero, else infinite
        beq     rt_fstar_i
        cpy     #2
        beq     rt_fstar_i
        cmp     #0                      ; a zero: zero
        beq     rt_fstar_z
        cpy     #0
        beq     rt_fstar_z
        ldx     #0
        jsr     rt_funpk
        ldx     #4
        jsr     rt_funpk
        clc                             ; the exponent: ea + eb - 126
        lda     f_ea
        adc     f_eb
        sta     f_ea
        lda     f_ea+1
        adc     f_eb+1
        sta     f_ea+1
        sec
        lda     f_ea
        sbc     #126
        sta     f_ea
        lda     f_ea+1
        sbc     #0
        sta     f_ea+1
        lda     #0                      ; f_mp = (f_ma >> 8) * (f_mb >> 8), 48 bits
        sta     f_mp+3
        sta     f_mp+4
        sta     f_mp+5
        ldx     #24
rt_fstar_1:
        lsr     f_mb+3                  ; the multiplier's next bit
        ror     f_mb+2
        ror     f_mb+1
        lda     f_mp+5
        bcc     rt_fstar_2
        clc
        lda     f_mp+3
        adc     f_ma+1
        sta     f_mp+3
        lda     f_mp+4
        adc     f_ma+2
        sta     f_mp+4
        lda     f_mp+5
        adc     f_ma+3
rt_fstar_2:
        ror     a                       ; the product one bit right, the carry into its top
        sta     f_mp+5
        ror     f_mp+4
        ror     f_mp+3
        ror     f_mp+2
        ror     f_mp+1
        ror     f_mp
        dex
        bne     rt_fstar_1
        lda     f_mp+2                  ; its top 32 bits, the 16 under them as the sticky bit
        sta     f_ma
        lda     f_mp+3
        sta     f_ma+1
        lda     f_mp+4
        sta     f_ma+2
        lda     f_mp+5
        sta     f_ma+3
        lda     f_mp
        ora     f_mp+1
        beq     rt_fstar_3
        lda     f_ma
        ora     #1
        sta     f_ma
rt_fstar_3:
        jmp     rt_fpack
rt_fstar_nan:
        jmp     rt_fnan
rt_fstar_i:
        cmp     #0
        beq     rt_fstar_nan
        cpy     #0
        beq     rt_fstar_nan
        lda     #1
        jmp     rt_fspec
rt_fstar_z:
        lda     #0
        jmp     rt_fspec
