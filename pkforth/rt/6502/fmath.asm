;! provides: rt_fget2 rt_fget1 rt_fret rt_fexp rt_fcls rt_funpk rt_fpack rt_fnan rt_fspec rt_fsign2 rt_fzero2
;! needs:
; IEEE 754 binary32 on the 6502: what the float routines share. A float is two cells on the
; data stack, its high 16 bits on top (zr0), its low 16 bits under it. The routines work on
; floats in the zero page (src/m6502/m6502_gen.c names it), low byte first: f_a and f_b the
; operands, f_r the result; f_ma, f_ea and f_mb, f_eb their significands and exponents (an
; operand's are 4 bytes after the other's, so that X = 0 or 4 picks one); f_sg the sign.
; X is the data stack's index: rt_fget2 and rt_fget1 keep it in f_x, which rt_fret gives back,
; and the routines in between use X as they like. They change A, X, Y and the f_ bytes.
; rt_fget2: r1 r2 on the stack -> f_a = r1, f_b = r2; two cells dropped (one is left, for the
;   result's low cell).
; rt_fget1: r -> f_a, the stack unchanged. rt_fret: f_r -> the two cells on top.
; rt_fcls: X = 0 (f_a) or 4 (f_b) -> A = 0 zero, 1 finite and not zero, 2 infinite, 3 NaN.
; rt_funpk: X = 0 or 4, a finite float, not zero -> f_ma,X = its significand with bit 31 set,
;   f_ea,X = its biased exponent (signed, below 1 for a subnormal number): the float =
;   f_ma / 2^31 * 2^(f_ea-127).
; rt_fpack: f_ma (not 0), f_ea (signed), f_sg (bit 7: the sign) -> f_r = the float
;   sign * f_ma / 2^31 * 2^(f_ea-127), rounded to the nearest (ties to even), bit 0 of f_ma
;   standing for any bits below it (sticky): infinite when too large, subnormal or zero when
;   too small. As fmath.c's roundpack(), whose 64 bits it keeps the top 32 of.
; rt_fspec: A = 0: f_r = a zero, 1: an infinity, with the sign f_sg. rt_fnan: f_r = NaN.
; rt_fsign2: f_sg = the sign of f_a * f_b. rt_fzero2: Z set when f_a or f_b is a zero.

rt_fget2:
        lda     rt_dlo+2,x
        sta     f_a
        lda     rt_dhi+2,x
        sta     f_a+1
        lda     rt_dlo+1,x
        sta     f_a+2
        lda     rt_dhi+1,x
        sta     f_a+3
        lda     rt_dlo,x
        sta     f_b
        lda     rt_dhi,x
        sta     f_b+1
        lda     zr0
        sta     f_b+2
        lda     zr0+1
        sta     f_b+3
        inx
        inx
        stx     f_x
        rts

rt_fget1:
        lda     rt_dlo,x
        sta     f_a
        lda     rt_dhi,x
        sta     f_a+1
        lda     zr0
        sta     f_a+2
        lda     zr0+1
        sta     f_a+3
        stx     f_x
        rts

rt_fret:
        ldx     f_x
        lda     f_r
        sta     rt_dlo,x
        lda     f_r+1
        sta     rt_dhi,x
        lda     f_r+2
        sta     zr0
        lda     f_r+3
        sta     zr0+1
        rts

; rt_fexp: A = the exponent field of the float at f_a,X
rt_fexp:
        lda     f_a+2,x
        asl     a
        lda     f_a+3,x
        rol     a
        rts

rt_fcls:
        jsr     rt_fexp
        cmp     #$FF
        beq     rt_fcls_2
        tay
        bne     rt_fcls_1
        lda     f_a+2,x                 ; exponent 0: zero or subnormal
        and     #$7F
        ora     f_a+1,x
        ora     f_a,x
        beq     rt_fcls_0
rt_fcls_1:
        lda     #1
rt_fcls_0:
        rts
rt_fcls_2:
        lda     f_a+2,x                 ; exponent FFh: infinite or NaN
        and     #$7F
        ora     f_a+1,x
        ora     f_a,x
        beq     rt_fcls_3
        lda     #3
        rts
rt_fcls_3:
        lda     #2
        rts

rt_funpk:
        lda     #0
        sta     f_ma,x
        sta     f_ea+1,x
        lda     f_a,x
        sta     f_ma+1,x
        lda     f_a+1,x
        sta     f_ma+2,x
        lda     f_a+2,x
        ora     #$80
        sta     f_ma+3,x
        jsr     rt_fexp
        sta     f_ea,x
        tay
        bne     rt_funpk_2
        lda     f_ma+3,x                ; subnormal: no hidden 1, exponent 1, normalized
        and     #$7F
        sta     f_ma+3,x
        inc     f_ea,x
rt_funpk_1:
        lda     f_ma+3,x
        bmi     rt_funpk_2
        asl     f_ma+1,x
        rol     f_ma+2,x
        rol     f_ma+3,x
        lda     f_ea,x
        bne     rt_funpk_3
        dec     f_ea+1,x
rt_funpk_3:
        dec     f_ea,x
        jmp     rt_funpk_1
rt_funpk_2:
        rts

rt_fpack:
        lda     f_ma+3                  ; normalized: whole bytes first
        bne     rt_fpack_2
        lda     f_ma+2
        sta     f_ma+3
        lda     f_ma+1
        sta     f_ma+2
        lda     f_ma
        sta     f_ma+1
        lda     #0
        sta     f_ma
        sec
        lda     f_ea
        sbc     #8
        sta     f_ea
        lda     f_ea+1
        sbc     #0
        sta     f_ea+1
        jmp     rt_fpack
rt_fpack_1:
        asl     f_ma
        rol     f_ma+1
        rol     f_ma+2
        rol     f_ma+3
        lda     f_ea
        bne     rt_fpack_1a
        dec     f_ea+1
rt_fpack_1a:
        dec     f_ea
        lda     f_ma+3
rt_fpack_2:
        bpl     rt_fpack_1
        lda     f_ea+1                  ; the exponent: 255 or more infinite, below 1 subnormal
        bmi     rt_fpack_s
        bne     rt_fpack_inf
        lda     f_ea
        cmp     #$FF
        beq     rt_fpack_inf
        tay
        bne     rt_fpack_r
rt_fpack_s:
        sec                             ; f_k = 1 - f_ea bits shifted out to the right
        lda     #1
        sbc     f_ea
        sta     f_k
        lda     #0
        sbc     f_ea+1
        bne     rt_fpack_t
        lda     f_k
        cmp     #32
        bcs     rt_fpack_t
        lda     #0
        sta     f_y
rt_fpack_s1:
        lsr     f_ma+3
        ror     f_ma+2
        ror     f_ma+1
        ror     f_ma
        bcc     rt_fpack_s2
        lda     #1                      ; a bit out: sticky
        sta     f_y
rt_fpack_s2:
        dec     f_k
        bne     rt_fpack_s1
        lda     f_ma
        ora     f_y
        sta     f_ma
        jmp     rt_fpack_e1
rt_fpack_t:
        lda     #1                      ; 32 bits or more: only the sticky bit is left
        sta     f_ma
        lda     #0
        sta     f_ma+1
        sta     f_ma+2
        sta     f_ma+3
rt_fpack_e1:
        lda     #1
        sta     f_ea
        lda     #0
        sta     f_ea+1
rt_fpack_r:
        ldy     #0                      ; f_ma+1..3 rounded at f_ma: Y = the carry out of them
        lda     f_ma
        cmp     #$80
        bcc     rt_fpack_r2
        bne     rt_fpack_r1
        lda     f_ma+1                  ; a tie: to even
        lsr     a
        bcc     rt_fpack_r2
rt_fpack_r1:
        inc     f_ma+1
        bne     rt_fpack_r2
        inc     f_ma+2
        bne     rt_fpack_r2
        inc     f_ma+3
        bne     rt_fpack_r2
        iny
rt_fpack_r2:
        sty     f_y
        lda     f_ma+1                  ; f_r = ((f_ea - 1) << 23) + the 24 bits (and the carry)
        sta     f_r
        lda     f_ma+2
        sta     f_r+1
        ldy     f_ea
        dey
        tya
        lsr     a                       ; C: bit 0 of the field
        sta     f_r+3
        lda     #0
        ror     a
        clc
        adc     f_ma+3
        sta     f_r+2
        lda     f_r+3
        adc     f_y
        ora     f_sg
        sta     f_r+3
        rts
rt_fpack_inf:
        lda     #1

rt_fspec:
        tay
        lda     #0
        sta     f_r
        sta     f_r+1
        cpy     #0
        beq     rt_fspec_1
        lda     #$80                    ; an infinity: 7F800000h
        sta     f_r+2
        lda     #$7F
        ora     f_sg
        sta     f_r+3
        rts
rt_fspec_1:
        sta     f_r+2
        lda     f_sg
        sta     f_r+3
        rts

rt_fnan:
        lda     #0
        sta     f_r
        sta     f_r+1
        lda     #$C0
        sta     f_r+2
        lda     #$7F
        sta     f_r+3
        rts

rt_fsign2:
        lda     f_a+3
        eor     f_b+3
        and     #$80
        sta     f_sg
        rts

rt_fzero2:
        ldx     #0
        jsr     rt_fcls
        beq     rt_fzero2_1
        ldx     #4
        jsr     rt_fcls
rt_fzero2_1:
        rts
