;! provides: rt_dtof rt_ftod
;! needs: rt_fget1 rt_fret rt_fexp rt_fpack rt_fspec rt_throw
; D>F ( d -- r ): rounded to the nearest, as fmath.c's f32_from_i64(). F>D ( r -- d ): toward
; zero, as f32_to_i64() with 32 bits; THROW -11 when r is NaN, infinite or out of the
; double's range. The double's low cell is under its high one, as a float's.
rt_dtof:
        jsr     rt_fget1                ; the double's 4 bytes in f_a
        lda     f_a+3
        and     #$80
        sta     f_sg
        bpl     rt_dtof_1
        sec                             ; its magnitude (TXA and EOR keep the borrow in C)
        ldx     #0
rt_dtof_0:
        lda     #0
        sbc     f_a,x
        sta     f_a,x
        inx
        txa
        eor     #4
        bne     rt_dtof_0
rt_dtof_1:
        ldx     #3
rt_dtof_2:
        lda     f_a,x
        sta     f_ma,x
        dex
        bpl     rt_dtof_2
        lda     f_ma
        ora     f_ma+1
        ora     f_ma+2
        ora     f_ma+3
        bne     rt_dtof_3
        sta     f_sg                    ; 0: +0
        jsr     rt_fspec
        jmp     rt_fret
rt_dtof_3:
        lda     #158                    ; bit 31 weighs 2^31
        sta     f_ea
        lda     #0
        sta     f_ea+1
        jsr     rt_fpack
        jmp     rt_fret

rt_ftod:
        jsr     rt_fget1
        ldx     #0
        jsr     rt_fexp
        cmp     #$FF
        beq     rt_ftod_e               ; NaN, infinite
        cmp     #127
        bcs     rt_ftod_1
        lda     #0                      ; |r| < 1: 0
        ldx     #3
rt_ftod_0:
        sta     f_r,x
        dex
        bpl     rt_ftod_0
        jmp     rt_fret
rt_ftod_1:
        cmp     #127+32
        bcs     rt_ftod_e               ; |r| >= 2^32
        sta     f_y
        lda     #0                      ; the significand m, in f_r
        sta     f_r+3
        lda     f_a
        sta     f_r
        lda     f_a+1
        sta     f_r+1
        lda     f_a+2
        ora     #$80
        sta     f_r+2
        lda     f_y
        cmp     #150
        bcc     rt_ftod_3
        sbc     #150                    ; m << (e - 150)
        tay
        beq     rt_ftod_4
rt_ftod_2:
        asl     f_r
        rol     f_r+1
        rol     f_r+2
        rol     f_r+3
        dey
        bne     rt_ftod_2
        beq     rt_ftod_4
rt_ftod_3:
        sec                             ; m >> (150 - e)
        lda     #150
        sbc     f_y
        tay
rt_ftod_3a:
        lsr     f_r+2
        ror     f_r+1
        ror     f_r
        dey
        bne     rt_ftod_3a
rt_ftod_4:
        lda     f_a+3                   ; in range: below 2^31, or 2^31 itself when negative
        bmi     rt_ftod_5
        lda     f_r+3
        bmi     rt_ftod_e
        jmp     rt_fret
rt_ftod_5:
        lda     f_r+3
        bpl     rt_ftod_6
        cmp     #$80
        bne     rt_ftod_e
        lda     f_r+2
        ora     f_r+1
        ora     f_r
        bne     rt_ftod_e
rt_ftod_6:
        sec                             ; negated
        ldx     #0
rt_ftod_7:
        lda     #0
        sbc     f_r,x
        sta     f_r,x
        inx
        txa
        eor     #4
        bne     rt_ftod_7
        jmp     rt_fret
rt_ftod_e:
        ldx     f_x
        inx
        lda     #$F5
        sta     zr0
        lda     #$FF
        sta     zr0+1
        jmp     rt_throw
