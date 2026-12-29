;! provides: rt_divmod rt_udiv rt_udiv32 rt_div8 rt_sdiv32 rt_umslmod rt_udivd rt_smrem rt_fmmod rt_starslmod rt_starslash
;! needs: rt_mstar
; Division, by shift and subtract: the 6809 has no instruction for it. The dividend's low cell is
; in z2, which gets the quotient a bit at a time, and the divisor in z3. A division by 128 or less
; (by 10, by a byte of digits) works on bytes: a remainder below 128 stays in A (rt_div8). When
; the quotient does not fit in a cell, or the divisor is 0, the quotient is -1 (the result is
; undefined in Forth).

; / MOD /MOD : D = the quotient X / D, X = the remainder, signed, rounded toward zero. Keeps Y.
; It divides the magnitudes. z4 = the quotient's sign, z4+1 = the remainder's (bit 7).
rt_divmod:
        std     z3
        stx     z2
        ldb     z2
        stb     z4+1
        eorb    z3
        stb     z4
        tsta                            ; |divisor|
        bpl     rt_divmod_1
        ldd     #0
        subd    z3
        std     z3
rt_divmod_1:
        tst     z2                      ; |dividend|
        bpl     rt_divmod_2
        ldd     #0
        subd    z2
        std     z2
rt_divmod_2:
        ldd     z3
        beq     rt_divmod_0
        bsr     rt_udiv
rt_divmod_3:                            ; the signs: D = the remainder, z2 = the quotient
        tst     z4+1
        bpl     rt_divmod_4
        nega
        negb
        sbca    #0
rt_divmod_4:
        tfr     d,x
        ldd     z2
        tst     z4
        bpl     rt_divmod_5
        nega
        negb
        sbca    #0
rt_divmod_5:
        rts
rt_divmod_0:
        ldx     z2
        ldd     #-1
        rts

; z2 / z3, unsigned, z3 from 1 to 32768: the quotient in z2, D = the remainder. Changes X.
rt_udiv:
        ldd     z3
        tsta
        bne     rt_udiv_2
        cmpb    #128
        bhi     rt_udiv_3
rt_udiv_1:                              ; by 128 or less: A = the remainder of what is above z2 (0)
        ldb     z2
        bne     rt_udiv_4
        tsta
        beq     rt_udiv_5
rt_udiv_4:
        bsr     rt_div8
        stb     z2
rt_udiv_5:
        ldb     z2+1
        bsr     rt_div8
        stb     z2+1
        tfr     a,b
        clra
        rts
rt_udiv_2:                              ; by 256 or more: the quotient is a byte
        ldd     z2                      ; the dividend's high byte is the first remainder
        tfr     a,b
        clra
        clr     z2
        ldx     #8
rt_udiv_6:
        rol     z2+1                    ; a bit of the dividend out, one of the quotient in, inverted
        rolb
        rola
        subd    z3
        bcc     rt_udiv_7
        addd    z3                      ; (this sets the carry)
rt_udiv_7:
        leax    -1,x
        bne     rt_udiv_6
        rol     z2+1
        com     z2+1
        rts
rt_udiv_3:
        ldd     #0                      ; then rt_udiv32

; D:z2 / z3, unsigned, D below z3: the quotient in z2, D = the remainder. Changes X.
rt_udiv32:
        ldx     #16
rt_udiv32_1:
        rol     z2+1
        rol     z2
        rolb
        rola
        bcs     rt_udiv32_3             ; 17 bits: certainly the divisor or more
        subd    z3
        bcc     rt_udiv32_2
        addd    z3
rt_udiv32_2:
        leax    -1,x
        bne     rt_udiv32_1
        rol     z2+1
        rol     z2
        com     z2
        com     z2+1
        rts
rt_udiv32_3:
        subd    z3
        andcc   #$FE
        bra     rt_udiv32_2

; eight steps: A:B / z3+1, A below z3+1, z3+1 at most 128: B = the quotient, A = the remainder
;! speed
rt_div8:
        aslb
        rola
        cmpa    z3+1
        blo     rt_div8_1
        suba    z3+1
        incb
rt_div8_1:
        aslb
        rola
        cmpa    z3+1
        blo     rt_div8_2
        suba    z3+1
        incb
rt_div8_2:
        aslb
        rola
        cmpa    z3+1
        blo     rt_div8_3
        suba    z3+1
        incb
rt_div8_3:
        aslb
        rola
        cmpa    z3+1
        blo     rt_div8_4
        suba    z3+1
        incb
rt_div8_4:
        aslb
        rola
        cmpa    z3+1
        blo     rt_div8_5
        suba    z3+1
        incb
rt_div8_5:
        aslb
        rola
        cmpa    z3+1
        blo     rt_div8_6
        suba    z3+1
        incb
rt_div8_6:
        aslb
        rola
        cmpa    z3+1
        blo     rt_div8_7
        suba    z3+1
        incb
rt_div8_7:
        aslb
        rola
        cmpa    z3+1
        blo     rt_div8_8
        suba    z3+1
        incb
rt_div8_8:
        rts
;! end
;! size
rt_div8:
        ldx     #8
rt_div8_1:
        aslb
        rola
        cmpa    z3+1
        blo     rt_div8_2
        suba    z3+1
        incb
rt_div8_2:
        leax    -1,x
        bne     rt_div8_1
        rts
;! end

; D:z2 / z3, signed, rounded toward zero: D = the quotient, X = the remainder
rt_sdiv32:
        sta     z4+1
        std     z1
        eora    z3
        sta     z4
        tst     z4+1                    ; |dividend|
        bpl     rt_sdiv32_1
        ldd     #0
        subd    z2
        std     z2
        ldd     #0
        sbcb    z1+1
        sbca    z1
        std     z1
rt_sdiv32_1:
        ldd     z3                      ; |divisor|
        bpl     rt_sdiv32_2
        ldd     #0
        subd    z3
        std     z3
rt_sdiv32_2:
        ldd     z1
        cmpd    z3
        bhs     rt_sdiv32_3             ; the quotient does not fit
        bsr     rt_udivd
        bra     rt_divmod_3
rt_sdiv32_3:
        ldx     z2
        ldd     #-1
        rts

; rt_udiv32, by bytes when the divisor allows it
rt_udivd:
        tst     z3
        bne     rt_udiv32
        tst     z3+1
        bmi     rt_udiv32
        tfr     b,a                     ; the remainder so far, below z3
        bra     rt_udiv_1

; UM/MOD ( ud u -- rem quot )
rt_umslmod:
        std     z3
        ldx     2,u
        stx     z2
        ldd     ,u++                    ; the high cell
        cmpd    z3
        bhs     rt_umslmod_1            ; the quotient does not fit
        bsr     rt_udivd
        std     ,u
        ldd     z2
        rts
rt_umslmod_1:
        ldd     #-1
        rts

; SM/REM ( d n -- rem quot )
rt_smrem:
        std     z3
        ldx     2,u
        stx     z2
        ldd     ,u++
        bsr     rt_sdiv32
        stx     ,u
        rts

; FM/MOD: floored. After SM/REM, when the remainder is not zero and its sign differs from
; the divisor's: remainder + divisor, quotient - 1.
rt_fmmod:
        pshs    d
        bsr     rt_smrem
        ldx     ,u
        beq     rt_fmmod_1
        std     z2
        lda     ,u
        eora    ,s
        bpl     rt_fmmod_2
        ldd     ,u
        addd    ,s
        std     ,u
        ldd     z2
        subd    #1
rt_fmmod_1:
        puls    x,pc
rt_fmmod_2:
        ldd     z2
        puls    x,pc

; */MOD ( n1 n2 n3 -- rem quot ), */
rt_starslmod:
        pshs    d
        pulu    d,x
        bsr     rt_mstar
        stx     z2
        puls    x
        stx     z3
        bsr     rt_sdiv32
        pshu    x
        rts
rt_starslash:
        bsr     rt_starslmod
        leau    2,u
        rts
