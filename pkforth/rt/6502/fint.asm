;! provides: rt_ftrunc rt_floor rt_fround rt_fint_0
;! needs: rt_fget1 rt_fret rt_fexp rt_fcls rt_fnan
; FTRUNC FLOOR FROUND ( r1 -- r2 ): to an integer value toward zero, down, and to the nearest
; (ties to even), as fmath.c's to_integral(), on the float's bits: the bits of the fraction
; (a mask of 150 - e bits) cleared, and one more in magnitude added when rounding away from
; zero. Infinities and zeros stay as they are; NaN gives NaN.
rt_ftrunc:
        lda     #0
        beq     rt_fint_1
rt_floor:
        lda     #1
        bne     rt_fint_1
rt_fround:
        lda     #2
rt_fint_1:
        sta     f_k
        jsr     rt_fget1
        jsr     rt_fint_0
        jmp     rt_fret

; f_r = f_a to an integer value, f_k the mode: 0 toward zero, 1 down, 2 to the nearest
rt_fint_0:
        ldy     #3                      ; f_r = f_a
rt_fint_3:
        lda     f_a,y
        sta     f_r,y
        dey
        bpl     rt_fint_3
        ldx     #0
        jsr     rt_fcls
        cmp     #3
        bne     rt_fint_2
        jmp     rt_fnan
rt_fint_2:
        cmp     #1
        bne     rt_fint_r               ; zero, infinite: as it is
        jsr     rt_fexp
        cmp     #150
        bcs     rt_fint_r               ; already an integer
        cmp     #127
        bcs     rt_fint_5
        tay                             ; |a| < 1: 0, or 1 in magnitude
        lda     f_a+3
        and     #$80
        sta     f_r+3
        lda     #0
        sta     f_r
        sta     f_r+1
        sta     f_r+2
        lda     f_k
        cmp     #1
        bne     rt_fint_4
        lda     f_r+3                   ; down: -1 for a negative number
        beq     rt_fint_r
        bne     rt_fint_one
rt_fint_4:
        cmp     #2                      ; to the nearest: 1 above one half (e = 126, not 0.5)
        bne     rt_fint_r
        cpy     #126
        bne     rt_fint_r
        lda     f_a+2
        and     #$7F
        ora     f_a+1
        ora     f_a
        beq     rt_fint_r
rt_fint_one:
        lda     #$80                    ; 1.0: 3F800000h
        sta     f_r+2
        lda     f_r+3
        ora     #$3F
        sta     f_r+3
rt_fint_r:
        rts
rt_fint_5:
        sta     f_y                     ; the mask, 150 - e ones (1 to 23), in f_mp..f_mp+2
        sec
        lda     #150
        sbc     f_y
        tay
        lda     #0
        sta     f_mp
        sta     f_mp+1
        sta     f_mp+2
rt_fint_6:
        sec
        rol     f_mp
        rol     f_mp+1
        rol     f_mp+2
        dey
        bne     rt_fint_6
        lda     f_a                     ; the fraction: a AND the mask, in f_mp+3..5
        and     f_mp
        sta     f_mp+3
        lda     f_a+1
        and     f_mp+1
        sta     f_mp+4
        lda     f_a+2
        and     f_mp+2
        sta     f_mp+5
        ora     f_mp+4
        ora     f_mp+3
        beq     rt_fint_r               ; no fraction: as it is
        ldy     #2                      ; f_r = a AND NOT the mask
rt_fint_7:
        lda     f_mp,y
        eor     #$FF
        and     f_a,y
        sta     f_r,y
        dey
        bpl     rt_fint_7
        lda     f_k
        beq     rt_fint_r               ; toward zero
        cmp     #1
        bne     rt_fint_8
        lda     f_a+3                   ; down: one more in magnitude for a negative number
        bmi     rt_fint_up
        rts
rt_fint_8:
        lda     f_mp                    ; to the nearest: half = (mask >> 1) + 1, in f_ma..f_ma+2
        sta     f_ma
        lda     f_mp+1
        sta     f_ma+1
        lda     f_mp+2
        lsr     a
        sta     f_ma+2
        ror     f_ma+1
        ror     f_ma
        inc     f_ma
        bne     rt_fint_9
        inc     f_ma+1
        bne     rt_fint_9
        inc     f_ma+2
rt_fint_9:
        lda     f_ma                    ; the fraction against half
        cmp     f_mp+3
        lda     f_ma+1
        sbc     f_mp+4
        lda     f_ma+2
        sbc     f_mp+5
        bcc     rt_fint_up              ; fraction > half
        lda     f_ma
        cmp     f_mp+3
        bne     rt_fint_r
        lda     f_ma+1
        cmp     f_mp+4
        bne     rt_fint_r
        lda     f_ma+2
        cmp     f_mp+5
        bne     rt_fint_r
        jsr     rt_fint_bit             ; a tie: up when the integer is odd (a AND (mask + 1))
        lda     f_ma
        and     f_a
        sta     f_y
        lda     f_ma+1
        and     f_a+1
        ora     f_y
        sta     f_y
        lda     f_ma+2
        and     f_a+2
        ora     f_y
        sta     f_y
        lda     f_ma+3
        and     f_a+3
        ora     f_y
        bne     rt_fint_up2
        rts
rt_fint_up:
        jsr     rt_fint_bit
rt_fint_up2:
        clc                             ; f_r += mask + 1
        lda     f_r
        adc     f_ma
        sta     f_r
        lda     f_r+1
        adc     f_ma+1
        sta     f_r+1
        lda     f_r+2
        adc     f_ma+2
        sta     f_r+2
        lda     f_r+3
        adc     f_ma+3
        sta     f_r+3
        rts
; f_ma..f_ma+3 = mask + 1
rt_fint_bit:
        clc
        lda     f_mp
        adc     #1
        sta     f_ma
        lda     f_mp+1
        adc     #0
        sta     f_ma+1
        lda     f_mp+2
        adc     #0
        sta     f_ma+2
        lda     #0
        adc     #0
        sta     f_ma+3
        rts
