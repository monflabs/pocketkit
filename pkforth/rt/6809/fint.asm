;! provides: rt_ftrunc rt_floor rt_fround
;! needs: rt_fnan rt_fret
; FTRUNC FLOOR FROUND ( r1 -- r2 ): to an integer value toward zero, down, and to the
; nearest (ties to even). Infinities and zeros stay as they are; NaN gives NaN.
; z5, z6 = r1, z13 = which of the three (0, 1, 2).
rt_ftrunc:
        clr     z13
        bra     rt_fint
rt_floor:
        clr     z13
        inc     z13
        bra     rt_fint
rt_fround:
        clr     z13
        inc     z13
        inc     z13
rt_fint:
        std     z5
        ldx     ,u
        stx     z6
        aslb
        rola                            ; the exponent field
        cmpa    #150
        blo     rt_fint_1
        cmpa    #255                    ; an integer already, infinite or NaN
        bne     rt_fint_ret
        lsrb
        bne     rt_fnan
        cmpx    #0
        bne     rt_fnan
rt_fint_ret:                            ; r1 itself
        ldd     z5
        rts
rt_fint_1:
        cmpa    #127
        bhs     rt_fint_frac
        cmpa    #0                      ; |r1| < 1
        bne     rt_fint_2
        tstb
        bne     rt_fint_2
        cmpx    #0
        beq     rt_fint_ret             ; zero
rt_fint_2:
        tst     z13
        beq     rt_fint_zero
        dec     z13
        bne     rt_fint_3
        tst     z5                      ; FLOOR: -1 when negative
        bpl     rt_fint_zero
        bra     rt_fint_one
rt_fint_3:
        cmpa    #126                    ; FROUND: below 0.5
        bne     rt_fint_zero
        tstb
        bne     rt_fint_one
        cmpx    #0                      ; 0.5 exactly: to 0, the even one
        beq     rt_fint_zero
rt_fint_one:
        lda     z5
        anda    #$80
        ora     #$3F
        ldb     #$80
        ldx     #0
        bra     rt_fret
rt_fint_zero:
        lda     z5
        anda    #$80
        clrb
        ldx     #0
        bra     rt_fret
; the fraction's bits, 150 - A of them (1 to 23): their mask in z14+1, z15, and the highest of
; them alone in z7, z8 (z7 the byte of z14+1)
rt_fint_frac:
        nega
        adda    #150
        ldx     #0
        stx     z14
        stx     z15
        stx     z7
        stx     z8
        ldx     #z15+1                  ; X = the mask's highest byte, for the bits left in A
        cmpa    #8
        bls     rt_fint_4
        com     z15+1
        leax    -1,x
        suba    #8
        cmpa    #8
        bls     rt_fint_4
        com     z15
        leax    -1,x
        suba    #8
rt_fint_4:
        ldb     #1
        bra     rt_fint_6
rt_fint_5:
        aslb
rt_fint_6:
        deca
        bne     rt_fint_5
        stb     z7                      ; its highest bit
        aslb
        decb                            ; and all of them
        stb     ,x
        ldd     z6                      ; the fraction: 0?
        anda    z15
        andb    z15+1
        std     z8
        ldb     z5+1
        andb    z14+1
        stb     z7+1
        orb     z8
        orb     z8+1
        beq     rt_fint_ret
        tst     z13
        beq     rt_fint_down
        dec     z13
        bne     rt_fint_7
        tst     z5                      ; FLOOR: up in magnitude when negative
        bmi     rt_fint_up
        bra     rt_fint_down
rt_fint_7:                              ; FROUND: the highest bit of the fraction, and the others
        leay    ,x                      ; the byte of the fraction where it is
        lda     z7
        bita    z7+1-z14-1,x
        beq     rt_fint_down
        eora    z7+1-z14-1,x
        sta     z7+1-z14-1,x
        lda     z7+1
        ora     z8
        ora     z8+1
        bne     rt_fint_up
        lda     z7                      ; a half: up if the unit, the bit above it, is 1
        asla
        bcc     rt_fint_8
        leay    -1,y                    ; (in the byte before)
        lda     #1
rt_fint_8:
        bita    z5+1-z14-1,y
        beq     rt_fint_down
rt_fint_up:
        ldd     z6                      ; the fraction's bits set, plus 1
        ora     z15
        orb     z15+1
        addd    #1
        tfr     d,x
        ldd     z5
        bcs     rt_fint_9
        orb     z14+1
        bra     rt_fret
rt_fint_9:
        orb     z14+1
        addd    #1
        bra     rt_fret
rt_fint_down:
        ldd     z15
        coma
        comb
        anda    z6
        andb    z6+1
        tfr     d,x
        ldd     z5
        com     z14+1
        andb    z14+1
        bra     rt_fret
