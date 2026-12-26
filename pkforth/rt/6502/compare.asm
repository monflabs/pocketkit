;! provides: rt_true rt_false rt_eq rt_ne rt_lt rt_gt rt_ult rt_ugt rt_zeq rt_zne rt_zlt rt_zgt rt_within rt_max rt_min rt_umax rt_umin rt_abs
;! needs:
; Comparisons, MAX MIN ABS. A subtraction of 16 bits through A leaves C (1: no borrow) and V
; (signed overflow); the sign is bit 7 of the high byte. Signed a < b: the sign of a - b,
; inverted when V is set. LDA keeps C and V.

; zr0 = -1, zr0 = 0
rt_true:
        lda     #$FF
        sta     zr0
        sta     zr0+1
        rts
rt_false:
        lda     #0
        sta     zr0
        sta     zr0+1
        rts

; = <> ( a b -- f )
rt_eq:
        inx
        lda     rt_dlo-1,x
        cmp     zr0
        bne     rt_false
        lda     rt_dhi-1,x
        cmp     zr0+1
        bne     rt_false
        beq     rt_true
rt_ne:
        inx
        lda     rt_dlo-1,x
        cmp     zr0
        bne     rt_true
        lda     rt_dhi-1,x
        cmp     zr0+1
        bne     rt_true
        beq     rt_false

; < ( a b -- f ): a - b
rt_lt:
        inx
        lda     rt_dlo-1,x
        cmp     zr0
        lda     rt_dhi-1,x
        sbc     zr0+1
rt_lt_1:
        bvc     rt_lt_2
        eor     #$80
rt_lt_2:
        bmi     rt_true
        bpl     rt_false

; > ( a b -- f ): b - a
rt_gt:
        inx
        lda     zr0
        cmp     rt_dlo-1,x
        lda     zr0+1
        sbc     rt_dhi-1,x
        jmp     rt_lt_1

; U< ( a b -- f )
rt_ult:
        inx
        lda     rt_dlo-1,x
        cmp     zr0
        lda     rt_dhi-1,x
        sbc     zr0+1
        bcc     rt_true
        bcs     rt_false

; U> ( a b -- f )
rt_ugt:
        inx
        lda     zr0
        cmp     rt_dlo-1,x
        lda     zr0+1
        sbc     rt_dhi-1,x
        bcc     rt_true
        bcs     rt_false

; 0= 0<> 0< 0>
rt_zeq:
        lda     zr0
        ora     zr0+1
        beq     rt_true
        bne     rt_false
rt_zne:
        lda     zr0
        ora     zr0+1
        bne     rt_true
        beq     rt_false
rt_zlt:
        lda     zr0+1
        bmi     rt_true
        bpl     rt_false
rt_zgt:
        lda     zr0+1
        bmi     rt_false
        ora     zr0
        bne     rt_true
        beq     rt_false

; WITHIN ( n lo hi -- f ): (n - lo) U< (hi - lo)
rt_within:
        sec
        lda     zr0                     ; hi - lo
        sbc     rt_dlo,x
        sta     zw
        lda     zr0+1
        sbc     rt_dhi,x
        sta     zw+1
        sec
        lda     rt_dlo+1,x              ; n - lo
        sbc     rt_dlo,x
        sta     zw+2
        lda     rt_dhi+1,x
        sbc     rt_dhi,x
        inx
        inx
        sta     zw+3
        lda     zw+2
        cmp     zw
        lda     zw+3
        sbc     zw+1
        bcc     rt_true
        bcs     rt_false

; MAX MIN UMAX UMIN ( a b -- x ): b - a, then keep b (zr0) or take a
rt_max:
        jsr     rt_max_c
        bvc     rt_max_1
        eor     #$80
rt_max_1:
        bmi     rt_max_a                ; b < a
        rts
rt_min:
        jsr     rt_max_c
        bvc     rt_min_1
        eor     #$80
rt_min_1:
        bpl     rt_max_a                ; b >= a
        rts
rt_umax:
        jsr     rt_max_c
        bcc     rt_max_a
        rts
rt_umin:
        jsr     rt_max_c
        bcs     rt_max_a
        rts
; b - a, with a popped: its bytes stay at X-1
rt_max_c:
        inx
        lda     zr0
        cmp     rt_dlo-1,x
        lda     zr0+1
        sbc     rt_dhi-1,x
        rts
; zr0 = a
rt_max_a:
        lda     rt_dlo-1,x
        sta     zr0
        lda     rt_dhi-1,x
        sta     zr0+1
        rts

; ABS
rt_abs:
        lda     zr0+1
        bpl     rt_abs_1
        sec
        lda     #0
        sbc     zr0
        sta     zr0
        lda     #0
        sbc     zr0+1
        sta     zr0+1
rt_abs_1:
        rts
