;! provides: rt_fslash
;! needs: rt_fargs2 rt_fret rt_fpack rt_funpk rt_fnan rt_finf rt_fzero
; F/ ( r1 r2 -- r3 ), IEEE 754 binary32. The quotient of the significands, from 1 to 2, has a 1,
; then 24 bits, by shift and subtract, in three bytes; the remainder tells whether more follow.
rt_fslash:
        bsr     rt_fargs2
        ldy     #z5
        bsr     rt_funpk
        ldy     #z9
        bsr     rt_funpk
        ldb     z8+1                    ; the sign
        eorb    z12+1
        stb     z8+1
        ora     z8
        bne     rt_fslash_spec
        ldd     z7                      ; the exponent
        subd    z11
        addd    #127
        std     z7
        ldd     z5+1                    ; a - b, below b
        subd    z9+1
        std     z5+1
        lda     z5
        sbca    z9
        sta     z5
        bcc     rt_fslash_1
        ldd     z5+1                    ; a is below b: 2a - b
        aslb
        rola
        rol     z5
        addd    z9+1
        std     z5+1
        lda     z5
        adca    z9
        sta     z5
        ldx     z7
        leax    -1,x
        stx     z7
rt_fslash_1:
        ldy     #z13                    ; the quotient's bytes
rt_fslash_2:
        ldx     #8
        ldd     z5+1
rt_fslash_3:
        aslb
        rola
        rol     z5
        bcs     rt_fslash_6             ; 25 bits: certainly b or more
        subd    z9+1
        std     z5+1
        lda     z5
        sbca    z9
        bcs     rt_fslash_5
        sta     z5
rt_fslash_4:
        ldd     z5+1
        rol     ,y                      ; the bit, inverted
        leax    -1,x
        bne     rt_fslash_3
        com     ,y+
        cmpy    #z13+3
        bne     rt_fslash_2
        ldx     z5+1                    ; 1, the three bytes, and a 1 if there is a remainder
        bne     rt_fslash_7
        lda     z5
        beq     rt_fslash_8
rt_fslash_7:
        lda     #1
rt_fslash_8:
        orcc    #1
        ror     z13
        ror     z13+1
        ror     z14
        rorb
        andb    #$80
        pshs    a
        orb     ,s+
        stb     z6+1
        ldd     z13
        std     z5
        lda     z14
        sta     z6
        bra     rt_fpack
rt_fslash_5:                            ; it does not go: the remainder back
        ldd     z5+1
        addd    z9+1
        orcc    #1
        rol     ,y
        leax    -1,x
        bne     rt_fslash_3
        std     z5+1
        com     ,y+
        cmpy    #z13+3
        bne     rt_fslash_2
        ldx     z5+1
        bne     rt_fslash_7
        lda     z5
        bne     rt_fslash_7
        bra     rt_fslash_8
rt_fslash_6:
        subd    z9+1
        std     z5+1
        lda     z5
        sbca    z9
        sta     z5
        andcc   #$FE
        bra     rt_fslash_4
rt_fslash_spec:                         ; one is not a number, infinite or zero
        cmpa    #4
        bhs     rt_fnan
        lda     z8
        beq     rt_fslash_9             ; a number / 0 or infinite
        cmpa    z12
        beq     rt_fnan                 ; 0 / 0, infinite / infinite
        cmpa    #1
        beq     rt_fzero
        bra     rt_finf
rt_fslash_9:
        lda     z12
        cmpa    #1
        beq     rt_finf
        bra     rt_fzero
