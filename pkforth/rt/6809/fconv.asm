;! provides: rt_dtof rt_ftod
;! needs: rt_fret rt_fpack rt_funpk rt_throw
; D>F ( d -- r ): rounded to the nearest. F>D ( r -- d ): toward zero; THROW -11 when r is
; NaN, infinite or out of the double's range.
rt_dtof:
        sta     z8+1                    ; the sign
        std     z5
        ldx     ,u
        stx     z6
        tsta
        bpl     rt_dtof_1
        bsr     rt_dtof_neg
rt_dtof_1:
        ldd     z5
        bne     rt_dtof_2
        ldx     z6
        beq     rt_dtof_3               ; 0 is 0.0
rt_dtof_2:
        ldx     #158
        stx     z7
        bra     rt_fpack
rt_dtof_3:
        rts
rt_dtof_neg:                            ; z5, z6 negated
        ldd     #0
        subd    z6
        std     z6
        ldd     #0
        sbcb    z5+1
        sbca    z5
        std     z5
        rts

rt_ftod:
        std     z5
        ldx     ,u
        stx     z6
        ldy     #z5
        bsr     rt_funpk
        beq     rt_ftod_1
        cmpa    #1
        bne     rt_ftod_err             ; infinite or NaN
rt_ftod_0:
        ldd     #0
        std     ,u
        rts
rt_ftod_1:
        ldd     #158                    ; the significand >> 158 - e
        subd    z7
        beq     rt_ftod_max
        bmi     rt_ftod_err
        cmpd    #32
        bhs     rt_ftod_0
rt_ftod_2:
        cmpb    #8
        blo     rt_ftod_3
        lda     z6                      ; by bytes
        sta     z6+1
        ldx     z5
        stx     z5+1
        clr     z5
        subb    #8
        bra     rt_ftod_2
rt_ftod_3:
        tstb
        beq     rt_ftod_5
rt_ftod_4:
        lsr     z5
        ror     z5+1
        ror     z6
        ror     z6+1
        decb
        bne     rt_ftod_4
rt_ftod_5:
        tst     z8+1
        bpl     rt_ftod_6
        bsr     rt_dtof_neg
rt_ftod_6:
        ldd     z5
        ldx     z6
        bra     rt_fret
rt_ftod_max:                            ; 2^31 or more: only -2^31 fits
        tst     z8+1
        bpl     rt_ftod_err
        ldd     z5
        cmpd    #$8000
        bne     rt_ftod_err
        ldx     z6
        beq     rt_fret
rt_ftod_err:
        ldd     #-11
        bra     rt_throw
