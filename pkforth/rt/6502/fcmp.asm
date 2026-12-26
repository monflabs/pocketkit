;! provides: rt_fcmp rt_fcmpd rt_fscmp
;! needs: rt_fget2 rt_fcls rt_fsget2
; f32's comparison, IEEE 754: (FCMP) ( r1 r2 -- n ) and (FSCMP) ( a -- n ), n = -1, 0 or 1 as r1
; is below, equal to or above r2, 2 if one is a NaN (-0 equals 0).
; rt_fcmp: f_a = r1, f_b = r2 -> zr0 = n. Each float becomes a key that orders as an unsigned
; number: a positive float with its top bit set, a negative one inverted (-0 as 0).
; rt_fcmpd: (FCMP) on the data stack. rt_fscmp: (FSCMP), zr0 = a, the cell that points at the
; float stack's top: r2 there, r1 under it, both left in place (fstack.asm's rt_fsget2 copies
; them).
rt_fcmpd:
        jsr     rt_fget2
        jsr     rt_fcmp
        ldx     f_x
        inx
        rts
rt_fscmp:
        stx     f_x
        jsr     rt_fsget2
        jsr     rt_fcmp
        ldx     f_x
        rts

rt_fcmp:
        ldx     #0
        jsr     rt_fcls
        cmp     #3
        beq     rt_fcmp_nan
        ldx     #4
        jsr     rt_fcls
        cmp     #3
        beq     rt_fcmp_nan
        ldx     #0
        jsr     rt_fcmp_k
        ldx     #4
        jsr     rt_fcmp_k
        ldx     #3                      ; the keys compared, from the top byte
rt_fcmp_1:
        lda     f_ma,x
        cmp     f_mb,x
        bne     rt_fcmp_2
        dex
        bpl     rt_fcmp_1
        lda     #0                      ; equal
        beq     rt_fcmp_3
rt_fcmp_2:
        lda     #1
        bcs     rt_fcmp_3               ; above
        lda     #$FF                    ; below
rt_fcmp_3:
        sta     zr0
        and     #$80
        beq     rt_fcmp_4
        lda     #$FF
rt_fcmp_4:
        sta     zr0+1
        rts
rt_fcmp_nan:
        lda     #2
        bne     rt_fcmp_3

; f_ma,X = the key of the float at f_a,X
rt_fcmp_k:
        jsr     rt_fcls
        tay
        bne     rt_fcmp_k1
        sta     f_ma,x                  ; a zero, of either sign: 80000000h
        sta     f_ma+1,x
        sta     f_ma+2,x
        lda     #$80
        sta     f_ma+3,x
        rts
rt_fcmp_k1:
        lda     f_a+3,x
        bmi     rt_fcmp_k2
        ora     #$80                    ; positive: the top bit set
        sta     f_ma+3,x
        lda     f_a+2,x
        sta     f_ma+2,x
        lda     f_a+1,x
        sta     f_ma+1,x
        lda     f_a,x
        sta     f_ma,x
        rts
rt_fcmp_k2:
        eor     #$FF                    ; negative: inverted
        sta     f_ma+3,x
        lda     f_a+2,x
        eor     #$FF
        sta     f_ma+2,x
        lda     f_a+1,x
        eor     #$FF
        sta     f_ma+1,x
        lda     f_a,x
        eor     #$FF
        sta     f_ma,x
        rts
