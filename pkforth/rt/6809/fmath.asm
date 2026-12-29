;! provides: rt_fargs2 rt_fret rt_fpack rt_funpk rt_fnan rt_finf rt_fzero
;! needs:
; IEEE 754 binary32 on the 6809: what the float routines share. A float is two cells on the
; data stack, its high 16 bits on top (D), its low 16 bits under them.
;
; The two operands are unpacked in the direct page, in 8 bytes each: a at z5, b at z9.
;   +0 to +3   the significand, bit 31 the 1 of a normal number (its low byte is 0)
;   +4, +5     the exponent e, signed: the number is significand / 2^31 * 2^(e-127)
;   +6         what it is: 0 a number, 1 zero, 2 infinite, 4 not a number
;   +7         the sign, bit 7
; The routines change every register but U, which follows the stack, and S.
;
; rt_fargs2: r1 r2 on the data stack (its TOS in D) -> r1 at z5, r2 at z9, packed (the first four
;   bytes of each), and U at the cell where the result's low cell goes.
; rt_funpk: the packed float at Y -> unpacked, at Y. A subnormal number is normalised. A is its
;   +6 byte, and the flags are A's.
; rt_fpack: a, unpacked, its bit 31 wherever it is (not 0), and more bits in its low byte -> the
;   float in D and ,U, rounded to the nearest (ties to even): infinite when too large, subnormal
;   or zero when too small.
; rt_finf rt_fzero: infinity and 0 with a's sign, rt_fnan: the NaN (7FC00000h), in D and ,U.
; rt_fret: D and X -> the float in D and ,U.
rt_fargs2:
        std     z9
        pulu    d,x,y
        std     z10
        stx     z5
        sty     z6
        leau    -2,u
        rts

rt_fnan:
        ldd     #$7FC0
        bra     rt_fret_0
rt_finf:
        ldd     #$7F80
        bra     rt_fzero_1
rt_fzero:
        ldd     #0
rt_fzero_1:
        tst     z8+1
        bpl     rt_fret_0
        ora     #$80
rt_fret_0:
        ldx     #0
rt_fret:
        stx     ,u
        rts

rt_funpk:
        ldd     ,y
        sta     7,y
        aslb
        rola                            ; the exponent field, and the high byte of the fraction
        beq     rt_funpk_1
        cmpa    #255
        beq     rt_funpk_4
        sta     5,y
        clr     4,y
        orcc    #1                      ; the hidden bit
        rorb
        ldx     2,y
        stx     1,y
        stb     ,y
        clr     3,y
        clra
        sta     6,y
        rts
rt_funpk_1:                             ; zero or subnormal
        lsrb
        stb     ,y
        ldx     2,y
        stx     1,y
        clr     3,y
        orb     1,y
        orb     2,y
        beq     rt_funpk_5
        ldx     #1
        lda     ,y
rt_funpk_2:
        tsta
        bmi     rt_funpk_3
        asl     2,y
        rol     1,y
        rola
        leax    -1,x
        bra     rt_funpk_2
rt_funpk_3:
        sta     ,y
        stx     4,y
        clra
        sta     6,y
        rts
rt_funpk_4:                             ; infinite, or not a number
        lda     #2
        orb     2,y
        orb     3,y
        beq     rt_funpk_6
        asla
        bra     rt_funpk_6
rt_funpk_5:
        lda     #1
rt_funpk_6:
        sta     6,y
        rts

rt_fpack:
        ldx     z7
        ldd     z5
        bmi     rt_fpack_3
        bra     rt_fpack_2
rt_fpack_1:
        ldd     z5+1                    ; eight places at once
        std     z5
        lda     z6+1
        clrb
        std     z6
        leax    -8,x
        ldd     z5
        bmi     rt_fpack_3
rt_fpack_2:
        tsta
        beq     rt_fpack_1
rt_fpack_2b:
        leax    -1,x                    ; up to bit 31
        asl     z6+1
        rol     z6
        rolb
        rola
        bpl     rt_fpack_2b
        std     z5
rt_fpack_3:
        cmpx    #0
        ble     rt_fpack_sub
rt_fpack_4:
        lda     z6+1                    ; the 8 bits under the significand
        cmpa    #$80
        blo     rt_fpack_6
        bhi     rt_fpack_5
        lda     z6                      ; half: to even
        lsra
        bcc     rt_fpack_6
rt_fpack_5:
        inc     z6
        bne     rt_fpack_6
        inc     z5+1
        bne     rt_fpack_6
        inc     z5
        bne     rt_fpack_6
        lda     #$80                    ; 2^24: 1 and one more in the exponent
        sta     z5
        leax    1,x
rt_fpack_6:
        cmpx    #255
        bge     rt_finf
        tfr     x,d                     ; the exponent in B
        tst     z5                      ; subnormal: 0
        bmi     rt_fpack_7
        clrb
rt_fpack_7:
        tfr     b,a
        ldb     z5
        aslb
        lsra                            ; its low bit takes the place of bit 23
        rorb
        tst     z8+1
        bpl     rt_fpack_8
        ora     #$80
rt_fpack_8:
        ldx     z5+1
        stx     ,u
        rts
rt_fpack_sub:                           ; below the normal range: shifted right 1 - e, by bits
        cmpx    #-25                    ; that are lost but for a 1 in the lowest place
        bge     rt_fpack_9
        ldd     #0                      ; below half of the smallest number
        std     z5
        incb
        std     z6
        ldx     #1
        bra     rt_fpack_4
rt_fpack_9:
        ldd     z5
rt_fpack_10:
        lsra
        rorb
        ror     z6
        ror     z6+1
        bcc     rt_fpack_11
        std     z5
        lda     z6+1
        ora     #1
        sta     z6+1
        lda     z5
rt_fpack_11:
        leax    1,x
        cmpx    #1
        bne     rt_fpack_10
        std     z5
        bra     rt_fpack_4
