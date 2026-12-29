;! provides: rt_fcmp rt_fcmpd rt_fscmp
;! needs: rt_fargs2
; f32's comparison, IEEE 754: (FCMP) ( r1 r2 -- n ) and (FSCMP) ( a -- n ), n = -1, 0 or 1 as r1
; is below, equal to or above r2, 2 if one is a NaN (-0 equals 0).
; rt_fcmp: r1 at z5, r2 at z9, packed -> D = n.
; rt_fcmpd: (FCMP) on the data stack.
; rt_fscmp: (FSCMP), D = a, the cell that points at the float stack's top: r2 there, r1
; under it, both left in place.
rt_fscmp:
        tfr     d,x
        ldx     ,x
        ldd     ,x
        std     z9
        ldd     2,x
        std     z10
        ldd     4,x
        std     z5
        ldd     6,x
        std     z6
        bra     rt_fcmp
rt_fcmpd:
        bsr     rt_fargs2
        leau    2,u
rt_fcmp:
        ldd     z5
        anda    #$7F
        cmpd    #$7F80
        blo     rt_fcmp_1
        bhi     rt_fcmp_un
        ldx     z6
        bne     rt_fcmp_un
rt_fcmp_1:
        ldd     z9
        anda    #$7F
        cmpd    #$7F80
        blo     rt_fcmp_2
        bhi     rt_fcmp_un
        ldx     z10
        bne     rt_fcmp_un
rt_fcmp_2:
        lda     z5
        eora    z9
        bmi     rt_fcmp_sign            ; of different signs
        ldd     z5
        cmpd    z9
        bne     rt_fcmp_3
        ldd     z6
        cmpd    z10
        beq     rt_fcmp_eq
rt_fcmp_3:
        ldb     #0                      ; B = 1 if |r1| < |r2|, else 0
        rolb
        lda     z5
        bpl     rt_fcmp_4
        eorb    #1                      ; both negative: the contrary
rt_fcmp_4:
        tstb
        beq     rt_fcmp_gt
rt_fcmp_lt:
        ldd     #-1
        rts
rt_fcmp_gt:
        ldd     #1
        rts
rt_fcmp_sign:
        ldd     z5                      ; 0 = -0
        ora     z9
        orb     z9+1
        anda    #$7F
        bne     rt_fcmp_5
        tstb
        bne     rt_fcmp_5
        ldx     z6
        bne     rt_fcmp_5
        ldx     z10
        beq     rt_fcmp_eq
rt_fcmp_5:
        lda     z5
        bmi     rt_fcmp_lt
        bra     rt_fcmp_gt
rt_fcmp_eq:
        ldd     #0
        rts
rt_fcmp_un:
        ldd     #2
        rts
