;! provides: rt_fstar
;! needs: rt_fargs2 rt_fret rt_fpack rt_funpk rt_fnan rt_finf rt_fzero
; F* ( r1 r2 -- r3 ), IEEE 754 binary32. The product of the two significands of 24 bits, 48 bits
; at z13, is the sum of nine products of bytes, by MUL.
rt_fstar:
        bsr     rt_fargs2
        ldy     #z5
        bsr     rt_funpk
        ldy     #z9
        bsr     rt_funpk
        ldb     z8+1                    ; the sign
        eorb    z12+1
        stb     z8+1
        ora     z8
        bne     rt_fstar_spec
        lda     z6
        ldb     z10
        mul
        std     z15
        lda     z5+1
        ldb     z9+1
        mul
        std     z14
        lda     z5
        ldb     z9
        mul
        std     z13
        lda     z6                      ; into the second and third bytes
        ldb     z9+1
        mul
        addd    z14+1
        std     z14+1
        bcc     rt_fstar_1
        inc     z14
        bne     rt_fstar_1
        ldx     z13
        leax    1,x
        stx     z13
rt_fstar_1:
        lda     z5+1
        ldb     z10
        mul
        addd    z14+1
        std     z14+1
        bcc     rt_fstar_2
        inc     z14
        bne     rt_fstar_2
        ldx     z13
        leax    1,x
        stx     z13
rt_fstar_2:
        lda     z6                      ; the third and fourth
        ldb     z9
        mul
        addd    z14
        std     z14
        bcc     rt_fstar_3
        ldx     z13
        leax    1,x
        stx     z13
rt_fstar_3:
        lda     z5
        ldb     z10
        mul
        addd    z14
        std     z14
        bcc     rt_fstar_4
        ldx     z13
        leax    1,x
        stx     z13
rt_fstar_4:
        lda     z5+1                    ; the fourth and fifth
        ldb     z9
        mul
        addd    z13+1
        std     z13+1
        bcc     rt_fstar_5
        inc     z13
rt_fstar_5:
        lda     z5
        ldb     z9+1
        mul
        addd    z13+1
        std     z13+1
        bcc     rt_fstar_6
        inc     z13
rt_fstar_6:
        ldd     z7                      ; the exponent
        addd    z11
        subd    #126
        std     z7
        ldd     z13                     ; the 32 bits above, and a 1 for those under them
        std     z5
        ldd     z14
        ldx     z15
        beq     rt_fstar_7
        orb     #1
rt_fstar_7:
        std     z6
        bra     rt_fpack
rt_fstar_spec:
        cmpa    #3                      ; not a number, or infinite * 0
        bhs     rt_fnan
        cmpa    #2
        beq     rt_finf
        bra     rt_fzero
