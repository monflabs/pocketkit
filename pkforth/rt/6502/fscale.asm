;! provides: rt_fscale
;! needs:
; F.SCALE ( r n -- ud flag ), for REPRESENT: |r| * 10^n rounded to the nearest, ties to even,
; and true if it was rounded up; 2^32 or more gives 2^32-1 and false. The steps of
; f32_scale10() in src/fmath.c, on the same 36-byte number in the same order (rt_fzb, the
; lowest byte first): m * 2^(e2+n+152), times or divided by 125 and 5, then rounded at byte 19
; (2^152). Two shortcuts that change no result: a multiplication starts at m's lowest byte
; (the bytes under it stay 0) and stops at byte 26 (the number is under 2^207 before it, under
; 2^214 after it); a division stops at byte 18 (2^144), as the quotient's bytes from there up
; do not depend on the bytes under them, which only make the sticky bit, with the remainder.
; zr0 = n, r under it (its high cell at X, its low cell at X+1). ud replaces r, and zr0 = the
; flag. Changes A, Y and the f_ bytes; keeps X.
; f_ma: m; f_ea: e2, then s; f_eb: n (-64 to 64); f_k: the factor (125 or 5); f_sg: rounded
; up; f_mp: the steps left, f_mp+1 the lowest byte, f_mp+2 the highest, f_mp+3 the sticky
; bit, f_mp+4 a remainder.
rt_fscale:
        stx     f_x
        lda     #0
        sta     f_sg
        sta     f_ma+3
        sta     f_mp+3
        lda     rt_dlo+1,x              ; m, the significand's 23 bits
        sta     f_ma
        lda     rt_dhi+1,x
        sta     f_ma+1
        lda     rt_dlo,x
        and     #$7F
        sta     f_ma+2
        lda     rt_dlo,x                ; the exponent field
        asl     a
        lda     rt_dhi,x
        rol     a
        bne     rt_fscale_1
        lda     #1                      ; 0: a subnormal number, field 1 without the hidden bit
        bne     rt_fscale_2
rt_fscale_1:
        tay
        lda     f_ma+2
        ora     #$80
        sta     f_ma+2
        tya
rt_fscale_2:
        sec                             ; e2 = field - 150
        sbc     #150
        sta     f_ea
        lda     #0
        sbc     #0
        sta     f_ea+1
        lda     f_ma
        ora     f_ma+1
        ora     f_ma+2
        bne     rt_fscale_3
        jmp     rt_fscale_zero          ; m = 0: 0
rt_fscale_3:
        lda     zr0+1                   ; n, kept between -64 and 64
        bmi     rt_fscale_4
        bne     rt_fscale_4b
        lda     zr0
        cmp     #65
        bcc     rt_fscale_5
rt_fscale_4b:
        lda     #64
        bne     rt_fscale_5
rt_fscale_4:
        cmp     #$FF
        bne     rt_fscale_4c
        lda     zr0
        cmp     #$C0
        bcs     rt_fscale_5
rt_fscale_4c:
        lda     #$C0                    ; -64
rt_fscale_5:
        sta     f_eb
        ldy     #0                      ; its sign extension in Y
        tax
        bpl     rt_fscale_6
        dey
        clc                             ; s = e2 + n + 152, 16 bits
        lda     f_ea
        adc     f_eb
        sta     f_ea
        tya
        adc     f_ea+1
        sta     f_ea+1
        jmp     rt_fscale_7
rt_fscale_6:
        clc                             ; n >= 0: e2 + n >= 32 is 2^32 or more
        lda     f_ea
        adc     f_eb
        sta     f_ea
        lda     f_ea+1
        adc     #0
        sta     f_ea+1
        bmi     rt_fscale_7
        bne     rt_fscale_maxj
        lda     f_ea
        cmp     #32
        bcc     rt_fscale_7
rt_fscale_maxj:
        jmp     rt_fscale_max
rt_fscale_7:
        clc
        lda     f_ea
        adc     #152
        sta     f_ea
        lda     f_ea+1
        adc     #0
        bpl     rt_fscale_8
        jmp     rt_fscale_zero          ; s < 0: |r| * 10^n < 1/2
rt_fscale_8:
        ldy     #35                     ; B = 0
        lda     #0
rt_fscale_9:
        sta     rt_fzb,y
        dey
        bpl     rt_fscale_9
        lda     f_ea                    ; m << (s AND 7)
        and     #7
        tay
        beq     rt_fscale_11
rt_fscale_10:
        asl     f_ma
        rol     f_ma+1
        rol     f_ma+2
        rol     f_ma+3
        dey
        bne     rt_fscale_10
rt_fscale_11:
        lda     f_ea                    ; at byte s >> 3
        lsr     a
        lsr     a
        lsr     a
        sta     f_mp+1
        tay
        clc
        adc     #3
        sta     f_mp+2
        ldx     #0
rt_fscale_12:
        lda     f_ma,x
        sta     rt_fzb,y
        iny
        inx
        cpx     #4
        bne     rt_fscale_12
        lda     f_eb                    ; the steps: |n|
        bpl     rt_fscale_13
        eor     #$FF
        clc
        adc     #1
rt_fscale_13:
        sta     f_mp
rt_fscale_step:
        lda     f_mp
        bne     rt_fscale_14
        jmp     rt_fscale_end
rt_fscale_14:
        cmp     #3                      ; by 125 (three steps) or 5 (one)
        bcc     rt_fscale_15
        sbc     #3
        sta     f_mp
        lda     #125
        bne     rt_fscale_16
rt_fscale_15:
        dec     f_mp
        lda     #5
rt_fscale_16:
        sta     f_k
        lda     f_eb
        bmi     rt_fscale_div
        ldy     f_mp+1                  ; times f_k: bytes f_mp+1 to 26, the carry in f_mp+4
        lda     #0
        sta     f_mp+4
rt_fscale_17:
        lda     rt_fzb,y                ; f_y (low), A (high) = the byte * f_k: ROR f_y takes
        sta     f_y                     ; the product's low bits in and the next bit out
        lda     #0
        ldx     #8
        lsr     f_y
rt_fscale_18:
        bcc     rt_fscale_19
        clc
        adc     f_k
rt_fscale_19:
        ror     a
        ror     f_y
        dex
        bne     rt_fscale_18
        tax                             ; + the carry
        clc
        lda     f_y
        adc     f_mp+4
        sta     rt_fzb,y
        txa
        adc     #0
        sta     f_mp+4
        iny
        cpy     #27
        bne     rt_fscale_17
        jsr     rt_fscale_top
        bne     rt_fscale_max
        jmp     rt_fscale_step
rt_fscale_div:
        lda     #0
        sta     f_mp+4
        ldy     f_mp+2                  ; divided by f_k: from the highest byte down to 18
        cpy     #18
        bcc     rt_fscale_23a           ; all under 2^144: only a sticky bit
rt_fscale_20:
        lda     rt_fzb,y
        sta     f_y
        lda     f_mp+4                  ; A:f_y / f_k, A below f_k (125 at most): no overflow
        ldx     #8
rt_fscale_21:
        asl     f_y
        rol     a
        cmp     f_k
        bcc     rt_fscale_22
        sbc     f_k
        inc     f_y
rt_fscale_22:
        dex
        bne     rt_fscale_21
        sta     f_mp+4
        lda     f_y
        sta     rt_fzb,y
        dey
        cpy     #17
        bne     rt_fscale_20
        lda     f_mp+4                  ; the remainder and the bytes under 18: sticky
        ora     f_mp+3
        sta     f_mp+3
rt_fscale_23a:
        ldy     #17
        lda     #0
rt_fscale_23:
        ora     rt_fzb,y
        dey
        bpl     rt_fscale_23
        ora     f_mp+3
        sta     f_mp+3
        ldy     #17
        lda     #0
rt_fscale_24:
        sta     rt_fzb,y
        dey
        bpl     rt_fscale_24
        jmp     rt_fscale_step
rt_fscale_end:
        jsr     rt_fscale_top
        bne     rt_fscale_max
        lda     rt_fzb+18               ; the rest under one half: sticky, byte 18's low 7 bits,
        and     #$7F                    ; the bytes under it
        ora     f_mp+3
        ldy     #17
rt_fscale_25:
        ora     rt_fzb,y
        dey
        bpl     rt_fscale_25
        sta     f_y
        lda     rt_fzb+18               ; one half or more: rounded up when above, or odd
        bpl     rt_fscale_out
        lda     f_y
        bne     rt_fscale_26
        lda     rt_fzb+19
        lsr     a
        bcc     rt_fscale_out
rt_fscale_26:
        lda     rt_fzb+19               ; 2^32 - 1 stays
        and     rt_fzb+20
        and     rt_fzb+21
        and     rt_fzb+22
        cmp     #$FF
        beq     rt_fscale_out
        lda     #$FF
        sta     f_sg
        inc     rt_fzb+19
        bne     rt_fscale_out
        inc     rt_fzb+20
        bne     rt_fscale_out
        inc     rt_fzb+21
        bne     rt_fscale_out
        inc     rt_fzb+22
rt_fscale_out:
        ldx     f_x                     ; ud = bytes 19 to 22
        lda     rt_fzb+19
        sta     rt_dlo+1,x
        lda     rt_fzb+20
        sta     rt_dhi+1,x
        lda     rt_fzb+21
        sta     rt_dlo,x
        lda     rt_fzb+22
        sta     rt_dhi,x
        lda     f_sg
        sta     zr0
        sta     zr0+1
        rts
rt_fscale_max:
        lda     #$FF
        bne     rt_fscale_all
rt_fscale_zero:
        lda     #0
rt_fscale_all:
        ldx     f_x
        sta     rt_dlo+1,x
        sta     rt_dhi+1,x
        sta     rt_dlo,x
        sta     rt_dhi,x
        lda     #0
        sta     zr0
        sta     zr0+1
        rts
; Z clear when a byte from 23 (2^184) up is not 0
rt_fscale_top:
        ldy     #23
        lda     #0
rt_fscale_top1:
        ora     rt_fzb,y
        iny
        cpy     #36
        bne     rt_fscale_top1
        tay
        rts

rt_fzb:
        .block  36
