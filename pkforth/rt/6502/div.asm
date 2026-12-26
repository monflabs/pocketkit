;! provides: rt_udiv32 rt_umslmod rt_smrem rt_fmmod rt_slmod rt_slash rt_mod rt_starslmod rt_starslash
;! needs: rt_mstar
; Division, 32 by 16 bits, by shift and subtract.
; rt_udiv32: zt..zt+3 (the dividend, low byte first) / zt+4,zt+5 unsigned: the quotient in
;   zt, zt+1, the remainder in zt+2, zt+3; undefined when the divisor is 0 or the quotient
;   does not fit. Changes A and Y.
rt_udiv32:
        ldy     #16
rt_udiv32_1:
        asl     zt                      ; the dividend one bit left, a quotient bit in at the bottom
        rol     zt+1
        rol     zt+2
        rol     zt+3
        bcs     rt_udiv32_2             ; 17 bits: certainly the divisor or more
        lda     zt+2
        cmp     zt+4
        lda     zt+3
        sbc     zt+5
        bcc     rt_udiv32_3
rt_udiv32_2:
        lda     zt+2
        sec
        sbc     zt+4
        sta     zt+2
        lda     zt+3
        sbc     zt+5
        sta     zt+3
        inc     zt
rt_udiv32_3:
        dey
        bne     rt_udiv32_1
        rts

; UM/MOD ( ud u -- rem quot )
rt_umslmod:
        lda     rt_dlo+1,x
        sta     zt
        lda     rt_dhi+1,x
        sta     zt+1
        lda     rt_dlo,x
        sta     zt+2
        lda     rt_dhi,x
        sta     zt+3
        lda     zr0
        sta     zt+4
        lda     zr0+1
        sta     zt+5
        jsr     rt_udiv32
        inx
        jmp     rt_smrem_r

; SM/REM ( d n -- rem quot ): symmetric. zr1: the dividend's sign (the remainder's), zr1+1:
; the quotient's
rt_smrem:
        lda     rt_dhi,x
        sta     zr1
        eor     zr0+1
        sta     zr1+1
        lda     zr0+1                   ; |n|
        bpl     rt_smrem_1
        sec
        lda     #0
        sbc     zr0
        sta     zr0
        lda     #0
        sbc     zr0+1
        sta     zr0+1
rt_smrem_1:
        lda     zr0
        sta     zt+4
        lda     zr0+1
        sta     zt+5
        lda     rt_dlo+1,x              ; |d|
        sta     zt
        lda     rt_dhi+1,x
        sta     zt+1
        lda     rt_dlo,x
        sta     zt+2
        lda     rt_dhi,x
        sta     zt+3
        bpl     rt_smrem_2
        sec
        ldy     #0
        tya
        sbc     zt
        sta     zt
        tya
        sbc     zt+1
        sta     zt+1
        tya
        sbc     zt+2
        sta     zt+2
        tya
        sbc     zt+3
        sta     zt+3
rt_smrem_2:
        jsr     rt_udiv32
        inx
        bit     zr1                     ; the remainder's sign
        bpl     rt_smrem_3
        sec
        lda     #0
        sbc     zt+2
        sta     zt+2
        lda     #0
        sbc     zt+3
        sta     zt+3
rt_smrem_3:
        bit     zr1+1                   ; the quotient's
        bpl     rt_smrem_r
        sec
        lda     #0
        sbc     zt
        sta     zt
        lda     #0
        sbc     zt+1
        sta     zt+1
; the remainder (zt+2) under the quotient (zt)
rt_smrem_r:
        lda     zt+2
        sta     rt_dlo,x
        lda     zt+3
        sta     rt_dhi,x
        lda     zt
        sta     zr0
        lda     zt+1
        sta     zr0+1
        rts

; FM/MOD ( d n -- rem quot ): floored. After SM/REM, when the remainder is not 0 and its
; sign differs from the divisor's (zr2): remainder + divisor, quotient - 1.
rt_fmmod:
        lda     zr0
        sta     zr2
        lda     zr0+1
        sta     zr2+1
        jsr     rt_smrem
        lda     rt_dlo,x
        ora     rt_dhi,x
        beq     rt_fmmod_1
        lda     rt_dhi,x
        eor     zr2+1
        bpl     rt_fmmod_1
        clc
        lda     rt_dlo,x
        adc     zr2
        sta     rt_dlo,x
        lda     rt_dhi,x
        adc     zr2+1
        sta     rt_dhi,x
        lda     zr0
        bne     rt_fmmod_2
        dec     zr0+1
rt_fmmod_2:
        dec     zr0
rt_fmmod_1:
        rts

; /MOD ( n1 n2 -- rem quot ), / MOD: n1 made a double (its sign pushed as the high cell),
; then SM/REM
rt_slmod:
        dex
        lda     rt_dhi+1,x              ; n1's sign into C
        asl     a
        lda     #0                      ; FFh for a negative n1, else 0
        adc     #$FF
        eor     #$FF
        sta     rt_dlo,x
        sta     rt_dhi,x
        jmp     rt_smrem
rt_slash:
        jsr     rt_slmod
        inx
        rts
rt_mod:
        jsr     rt_slmod
        lda     rt_dlo,x
        sta     zr0
        lda     rt_dhi,x
        sta     zr0+1
        inx
        rts

; */MOD ( n1 n2 n3 -- rem quot ), */: n1 * n2 as a double (M*), then SM/REM by n3 (zr3)
rt_starslmod:
        lda     zr0
        sta     zr3
        lda     zr0+1
        sta     zr3+1
        lda     rt_dlo,x
        sta     zr0
        lda     rt_dhi,x
        sta     zr0+1
        inx
        jsr     rt_mstar
        dex
        lda     zr0
        sta     rt_dlo,x
        lda     zr0+1
        sta     rt_dhi,x
        lda     zr3
        sta     zr0
        lda     zr3+1
        sta     zr0+1
        jmp     rt_smrem
rt_starslash:
        jsr     rt_starslmod
        inx
        rts
