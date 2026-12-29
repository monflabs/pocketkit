;! provides: rt_fscale
;! needs: rt_div8
; F.SCALE ( r n -- ud flag ), for REPRESENT: |r| * 10^n rounded to the nearest, ties to even,
; and true if it was rounded up; 2^32 or more gives 2^32-1 and false. The steps of
; f32_scale10() in src/fmath.c, on a number of 36 bytes, the highest first at rt_fzb, with the
; point at 2^152: m * 2^(e2+n+152), times or divided by 125 and 5, then rounded. Byte k (its
; weight 2^8k) is at rt_fzb+35-k. Two shortcuts that change no result: a multiplication starts at
; m's lowest byte (the bytes under it stay 0) and stops at byte 26 (the number is under 2^207
; before it, under 2^214 after it); a division starts at m's highest byte and stops at byte 18
; (2^144), as the quotient's bytes from there up do not depend on the bytes under them, which
; only make the sticky bit, with the remainder.
; D = n, r's high cell at ,U and its low cell under it. ud replaces r, and D = the flag.
; z5 (3 bytes): m; z7: s, then the address after m's lowest byte; z8: n (-64 to 64); z9: the
; steps left; z9+1: the sticky bits; z10: the address of m's highest byte; z3+1: the factor.
rt_fscale:
        cmpd    #64                     ; n, kept between -64 and 64
        ble     rt_fscale_1
        ldd     #64
rt_fscale_1:
        cmpd    #-64
        bge     rt_fscale_2
        ldd     #-64
rt_fscale_2:
        std     z8
        ldx     #rt_fzb                 ; the number: 0
        ldd     #0
        std     z9
rt_fscale_3:
        std     ,x++
        cmpx    #rt_fzb+36
        bne     rt_fscale_3
        ldd     ,u
        aslb
        rola                            ; the exponent field, and 7 bits of m
        tsta
        beq     rt_fscale_4
        orcc    #1
        bra     rt_fscale_5
rt_fscale_4:
        inca                            ; 0: a subnormal number, field 1 without the hidden bit
        andcc   #$FE
rt_fscale_5:
        rorb
        stb     z5
        ldx     2,u
        stx     z5+1
        bne     rt_fscale_6
        tstb
        beq     rt_fscale_zero          ; m = 0: 0
rt_fscale_6:
        tfr     a,b
        clra
        addd    z8
        subd    #150                    ; e2 + n
        tst     z8
        bmi     rt_fscale_7
        cmpd    #32
        bge     rt_fscale_max           ; n >= 0: 2^32 or more
rt_fscale_7:
        addd    #152                    ; s
        bmi     rt_fscale_zero          ; |r| * 10^n < 1/2
        std     z7
        lsrb                            ; m's lowest byte is byte s / 8
        lsrb
        lsrb
        ldx     #rt_fzb+36
        negb
        leax    b,x
        ldb     z7+1                    ; m << (s AND 7), by MUL
        andb    #7
        lda     #1
rt_fscale_8:
        decb
        bmi     rt_fscale_9
        asla
        bra     rt_fscale_8
rt_fscale_9:
        stx     z7
        sta     z3
        ldb     z6
        mul
        std     ,--x
        lda     z3
        ldb     z5+1
        mul
        addb    ,x
        adca    #0
        std     ,-x
        lda     z3
        ldb     z5
        mul
        addb    ,x
        adca    #0
        std     ,-x
        stx     z10
        lda     z8+1                    ; the steps: |n|
        bpl     rt_fscale_10
        nega
rt_fscale_10:
        sta     z9
rt_fscale_step:
        lda     z9
        beq     rt_fscale_end
        clr     z3
        cmpa    #3                      ; by 125 (three steps) or 5 (one)
        blo     rt_fscale_11
        suba    #3
        ldb     #125
        bra     rt_fscale_12
rt_fscale_11:
        deca
        ldb     #5
rt_fscale_12:
        sta     z9
        stb     z3+1
        tst     z8
        bmi     rt_fscale_div
        clr     z4                      ; times z3+1, from m's lowest byte: the carry in z4
        ldx     z7
rt_fscale_13:
        lda     ,-x
        ldb     z3+1
        mul
        addb    z4
        adca    #0
        stb     ,x
        sta     z4
        cmpx    #rt_fzb+9
        bne     rt_fscale_13
        bsr     rt_fscale_top
        beq     rt_fscale_step
rt_fscale_max:
        ldd     #-1                     ; 2^32 or more
        std     ,u
        std     2,u
        bra     rt_fscale_down
rt_fscale_zero:
        ldd     #0
        std     ,u
        std     2,u
rt_fscale_down:
        ldd     #0
        rts
rt_fscale_div:
        ldy     z10                     ; divided by z3+1, from m's highest byte
        cmpy    #rt_fzb+18
        bhs     rt_fscale_step          ; (all under byte 18: they stay, for the sticky bit)
        clra
rt_fscale_14:
        ldb     ,y
        bsr     rt_div8
        stb     ,y+
        cmpy    #rt_fzb+18
        bne     rt_fscale_14
        ora     z9+1
        sta     z9+1
        bra     rt_fscale_step
rt_fscale_top:                          ; Z: the bytes above the integer are 0
        ldx     #rt_fzb
        clra
rt_fscale_15:
        ora     ,x+
        cmpx    #rt_fzb+13
        bne     rt_fscale_15
        tsta
        rts
rt_fscale_end:
        bsr     rt_fscale_top
        bne     rt_fscale_max
        ldd     rt_fzb+13               ; the integer: bytes 22 to 19
        std     ,u
        ldd     rt_fzb+15
        std     2,u
        lda     rt_fzb+17               ; byte 18: the half, then the rest
        bpl     rt_fscale_down
        anda    #$7F
        ora     z9+1
        ldx     #rt_fzb+18
rt_fscale_16:
        ora     ,x+
        cmpx    #rt_fzb+36
        bne     rt_fscale_16
        tsta
        bne     rt_fscale_up
        lda     3,u                     ; a half, and the integer even: down
        lsra
        bcc     rt_fscale_down
rt_fscale_up:
        ldd     2,u
        addd    #1
        std     2,u
        bcc     rt_fscale_17
        ldd     ,u
        addd    #1
        std     ,u
        bcs     rt_fscale_max           ; it was 2^32-1
rt_fscale_17:
        ldd     #-1
        rts
rt_fzb: rmb     36
