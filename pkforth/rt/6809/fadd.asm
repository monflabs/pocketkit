;! provides: rt_fplus rt_fminus
;! needs: rt_fargs2 rt_fret rt_fpack rt_funpk rt_fnan rt_finf rt_fzero
; F+ and F- ( r1 r2 -- r3 ), IEEE 754 binary32.
rt_fminus:
        eora    #$80
rt_fplus:
        bsr     rt_fargs2
        ldy     #z5
        bsr     rt_funpk
        ldy     #z9
        bsr     rt_funpk
        ora     z8
        bne     rt_fadd_spec
        ldd     z7                      ; the exponents: a gets the larger
        subd    z11
        bpl     rt_fadd_2
        ldd     z5
        ldx     z9
        std     z9
        stx     z5
        ldd     z6
        ldx     z10
        std     z10
        stx     z6
        ldd     z7
        ldx     z11
        std     z11
        stx     z7
        ldd     z8
        ldx     z12
        std     z12
        stx     z8
        ldd     z7
        subd    z11
rt_fadd_2:                              ; b >> D, with a 1 in bit 0 for the bits that are lost
        beq     rt_fadd_8
        cmpd    #32
        bhs     rt_fadd_tiny
        cmpb    #8
        blo     rt_fadd_5
        lda     z9                      ; (b has 24 bits: the first byte out is 0)
        ldx     z9+1
        stx     z10
        sta     z9+1
        clr     z9
        subb    #8
        beq     rt_fadd_8
        cmpb    #8
        blo     rt_fadd_5
        clr     z13                     ; the bits lost, by bytes
rt_fadd_3:
        lda     z10+1
        ora     z13
        sta     z13
        lda     z10
        sta     z10+1
        lda     z9+1
        sta     z10
        clr     z9+1
        subb    #8
        cmpb    #8
        bhs     rt_fadd_3
        tst     z13
        beq     rt_fadd_4
        lda     z10+1                   ; (a bit under those that the shift below moves)
        ora     #1
        sta     z10+1
rt_fadd_4:
        tstb
        beq     rt_fadd_8
rt_fadd_5:                              ; and by 1 to 7 bits
        clra
        tfr     d,x
        clr     z13
        ldd     z9
rt_fadd_6:
        lsra
        rorb
        ror     z10
        ror     z10+1
        ror     z13
        leax    -1,x
        bne     rt_fadd_6
        std     z9
        tst     z13
        beq     rt_fadd_8
        lda     z10+1
        ora     #1
        sta     z10+1
        bra     rt_fadd_8
rt_fadd_tiny:
        ldd     #0                      ; only a sticky bit left of b
        std     z9
        incb
        std     z10
rt_fadd_8:
        lda     z8+1
        eora    z12+1
        bmi     rt_fadd_sub
        ldd     z6
        addd    z10
        std     z6
        ldd     z5
        adcb    z9+1
        adca    z9
        std     z5
        bcc     rt_fadd_9
        ror     z5                      ; 33 bits
        ror     z5+1
        ror     z6
        ror     z6+1
        bcc     rt_fadd_10
        lda     z6+1
        ora     #1
        sta     z6+1
rt_fadd_10:
        ldx     z7
        leax    1,x
        stx     z7
rt_fadd_9:
        bra     rt_fpack
rt_fadd_sub:
        ldd     z6
        subd    z10
        std     z6
        ldd     z5
        sbcb    z9+1
        sbca    z9
        std     z5
        bcc     rt_fadd_11
        com     z8+1                    ; b was the larger: the opposite
        ldd     #0
        subd    z6
        std     z6
        ldd     #0
        sbcb    z5+1
        sbca    z5
        std     z5
rt_fadd_11:
        ldd     z5
        bne     rt_fadd_9
        ldd     z6
        bne     rt_fadd_9
        clr     z8+1                    ; x - x = +0
        bra     rt_fzero

; one of them is not a number, infinite or zero: A = the two +6 bytes, ORed
rt_fadd_spec:
        cmpa    #4
        bhs     rt_fnan
        bita    #2
        beq     rt_fadd_13
        lda     z8                      ; infinite
        cmpa    #2
        bne     rt_fadd_12
        cmpa    z12
        bne     rt_finf
        lda     z8+1                    ; both: of the same sign, or NaN
        eora    z12+1
        bmi     rt_fnan
        bra     rt_finf
rt_fadd_12:
        lda     z12+1
        sta     z8+1
        bra     rt_finf
rt_fadd_13:
        lda     z8                      ; zero
        beq     rt_fadd_9               ; b: a stays
        lda     z12
        beq     rt_fadd_14
        lda     z12+1                   ; both: -0 + -0 = -0, else +0
        anda    z8+1
        sta     z8+1
        bra     rt_fzero
rt_fadd_14:
        ldd     z9                      ; a: b
        std     z5
        ldd     z10
        std     z6
        ldd     z11
        std     z7
        ldd     z12
        std     z8
        bra     rt_fadd_9
