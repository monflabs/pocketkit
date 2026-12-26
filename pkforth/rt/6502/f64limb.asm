;! provides: rt_nadd rt_nsub rt_nmuls rt_nmuladd rt_nmulsub rt_nshl rt_nshr rt_ncmp rt_ndivs rt_clz rt_lin3 rt_lin4 rt_lmul
;! needs: rt_throw
; --float f64's inner arithmetic (lib/float/f64.fs): the primitives (N+) (N-) (N*S) (N*+) (N*-)
; (NSHL) (NSHR) (NCMP) (N/S) (CLZ) of src/ir/prims.h, whose meaning src/front/eval.c gives. A
; number is n limbs of 16 bits, the lowest first, each a cell: on the 6502, 2n bytes, the
; lowest first. 1 <= n <= 127. The TOS is n, the other arguments under it; the result in zr0.
; zr1 = a (the number changed), zr2 = b (or u), zr3 = u, zr4 = k (the carry from limb to limb,
; with zr5 its bit 16 in (N*-)), zt = 2n, zt+1 the limbs left, zt+2..zt+5 a product. The data
; stack's X is kept in zw+7 meanwhile; X counts. Changes A, Y, zr1-zr5, zt, zw+7.

; (a x n): zr1 = a, zr2 = x, zt = 2n, zt+1 = n, two cells dropped, X in zw+7
rt_lin3:
        lda     zr0
        sta     zt+1
        asl     a
        sta     zt
        lda     rt_dlo,x
        sta     zr2
        lda     rt_dhi,x
        sta     zr2+1
        lda     rt_dlo+1,x
        sta     zr1
        lda     rt_dhi+1,x
        sta     zr1+1
        inx
        inx
        stx     zw+7
        lda     #0
        sta     zr4
        sta     zr4+1
        sta     zr5
        rts

; (a x y n): zr3 = y, then as rt_lin3
rt_lin4:
        lda     rt_dlo,x
        sta     zr3
        lda     rt_dhi,x
        sta     zr3+1
        inx
        jmp     rt_lin3

; zt+2..zt+5 = zt+2,3 * zr3 + zr4, by shift and add: zr4 in the high half is shifted down
; into the low one as the product builds up. Changes X.
rt_lmul:
        lda     zr4
        sta     zt+4
        lda     zr4+1
        sta     zt+5
        ldx     #16
        lsr     zt+3
        ror     zt+2
rt_lmul_1:
        bcc     rt_lmul_2
        clc
        lda     zt+4
        adc     zr3
        sta     zt+4
        lda     zt+5
        adc     zr3+1
        sta     zt+5
rt_lmul_2:
        ror     zt+5
        ror     zt+4
        ror     zt+3
        ror     zt+2
        dex
        bne     rt_lmul_1
        rts

; the result: zr0 = A (low), 0 (high); X back
rt_lret:
        sta     zr0
        lda     #0
        sta     zr0+1
        ldx     zw+7
        rts
; zr0 = zr4
rt_lretk:
        lda     zr4+1
        sta     zr0+1
        lda     zr4
        sta     zr0
        ldx     zw+7
        rts

; (N+) ( a b n -- c ): a := a + b, the carry out
rt_nadd:
        jsr     rt_lin3
        ldx     zt
        ldy     #0
        clc
rt_nadd_1:
        lda     (zr1),y
        adc     (zr2),y
        sta     (zr1),y
        iny
        dex
        bne     rt_nadd_1
        lda     #0
        rol     a
        jmp     rt_lret

; (N-) ( a b n -- c ): a := a - b, 1 if it borrowed
rt_nsub:
        jsr     rt_lin3
        ldx     zt
        ldy     #0
        sec
rt_nsub_1:
        lda     (zr1),y
        sbc     (zr2),y
        sta     (zr1),y
        iny
        dex
        bne     rt_nsub_1
        lda     #0
        rol     a
        eor     #1
        jmp     rt_lret

; (N*S) ( a u k n -- c ): a := a * u + k, the limb out
rt_nmuls:
        jsr     rt_lin4                 ; zr3 = k, zr2 = u
        lda     zr3
        sta     zr4
        lda     zr3+1
        sta     zr4+1
        lda     zr2
        sta     zr3
        lda     zr2+1
        sta     zr3+1
        ldy     #0
rt_nmuls_1:
        lda     (zr1),y
        sta     zt+2
        iny
        lda     (zr1),y
        sta     zt+3
        jsr     rt_lmul
        lda     zt+3
        sta     (zr1),y
        dey
        lda     zt+2
        sta     (zr1),y
        iny
        iny
        lda     zt+4
        sta     zr4
        lda     zt+5
        sta     zr4+1
        dec     zt+1
        bne     rt_nmuls_1
        jmp     rt_lretk

; (N*+) ( a b u n -- c ): a := a + b * u, the limb out
rt_nmuladd:
        jsr     rt_lin4
        ldy     #0
rt_nmuladd_1:
        jsr     rt_lnext
        clc
        lda     zt+2
        adc     (zr1),y
        sta     (zr1),y
        iny
        lda     zt+3
        adc     (zr1),y
        sta     (zr1),y
        iny
        lda     zt+4
        adc     #0
        sta     zr4
        lda     zt+5
        adc     #0
        sta     zr4+1
        dec     zt+1
        bne     rt_nmuladd_1
        jmp     rt_lretk

; zt+2..zt+5 = b's limb at Y * u + k
rt_lnext:
        lda     (zr2),y
        sta     zt+2
        iny
        lda     (zr2),y
        sta     zt+3
        dey
        jmp     rt_lmul

; (N*-) ( a b u n -- c ): a := a - b * u over n + 1 limbs of a, 1 if it went below 0. k, the
; borrow from limb to limb, is up to 10000h: its bit 16 in zr5.
rt_nmulsub:
        jsr     rt_lin4
        ldy     #0
rt_nmulsub_1:
        jsr     rt_lnext                ; P = b * u + k
        lda     zr5
        beq     rt_nmulsub_2
        inc     zt+4
        bne     rt_nmulsub_2
        inc     zt+5
rt_nmulsub_2:
        sec                             ; a's limb - P's low half
        lda     (zr1),y
        sbc     zt+2
        sta     (zr1),y
        iny
        lda     (zr1),y
        sbc     zt+3
        sta     (zr1),y
        iny
        lda     #0                      ; k = P's high half + the borrow
        sta     zr5
        bcs     rt_nmulsub_3
        inc     zt+4
        bne     rt_nmulsub_3
        inc     zt+5
        bne     rt_nmulsub_3
        inc     zr5
rt_nmulsub_3:
        lda     zt+4
        sta     zr4
        lda     zt+5
        sta     zr4+1
        dec     zt+1
        bne     rt_nmulsub_1
        sec                             ; a's limb n - k: 1 if it borrowed
        lda     (zr1),y
        sbc     zr4
        sta     (zr1),y
        iny
        lda     (zr1),y
        sbc     zr4+1
        sta     (zr1),y
        lda     #0
        sbc     zr5
        lda     #0
        rol     a
        eor     #1
        jmp     rt_lret

; (NSHL) ( a u n -- c ): a := a << u (0 to 15), the bits out (in the low u bits of c): u passes
; of one bit, each bit out rotated into k
rt_nshl:
        jsr     rt_lin3
        lda     zr2
        beq     rt_nshl_3
        sta     zt+1
rt_nshl_1:
        ldx     zt
        ldy     #0
        clc
rt_nshl_2:
        lda     (zr1),y
        rol     a
        sta     (zr1),y
        iny
        dex
        bne     rt_nshl_2
        rol     zr4
        rol     zr4+1
        dec     zt+1
        bne     rt_nshl_1
rt_nshl_3:
        jmp     rt_lretk

; (NSHR) ( a u n -- c ): a := a >> u (0 to 15), the bits out (in the high u bits of c)
rt_nshr:
        jsr     rt_lin3
        lda     zr2
        beq     rt_nshr_3
        sta     zt+1
rt_nshr_1:
        ldx     zt
        ldy     zt
        clc
rt_nshr_2:
        dey
        lda     (zr1),y
        ror     a
        sta     (zr1),y
        dex
        bne     rt_nshr_2
        ror     zr4+1
        ror     zr4
        dec     zt+1
        bne     rt_nshr_1
rt_nshr_3:
        jmp     rt_lretk

; (NCMP) ( a b n -- -1|0|1 ): a and b compared, from the top byte down
rt_ncmp:
        jsr     rt_lin3
        ldy     zt
rt_ncmp_1:
        dey
        lda     (zr1),y
        cmp     (zr2),y
        bne     rt_ncmp_2
        tya
        bne     rt_ncmp_1
        jmp     rt_lret                 ; equal: 0
rt_ncmp_2:
        lda     #1
        bcs     rt_ncmp_3
        lda     #$FF
        sta     zr0
        sta     zr0+1
        ldx     zw+7
        rts
rt_ncmp_3:
        jmp     rt_lret

; (N/S) ( a u n -- r ): a := a / u, r the remainder; u = 0 throws -10. From the top limb down,
; the remainder (zr4) and the limb (zt+2) divided by u, 16 quotient bits each
rt_ndivs:
        jsr     rt_lin3
        lda     zr2
        ora     zr2+1
        bne     rt_ndivs_0
        lda     #$F6
        sta     zr0
        lda     #$FF
        sta     zr0+1
        ldx     zw+7
        jmp     rt_throw
rt_ndivs_0:
        ldy     zt
rt_ndivs_1:
        dey
        lda     (zr1),y
        sta     zt+3
        dey
        lda     (zr1),y
        sta     zt+2
        ldx     #16
rt_ndivs_2:
        asl     zt+2                    ; the remainder and the limb one bit left
        rol     zt+3
        rol     zr4
        rol     zr4+1
        bcs     rt_ndivs_3              ; a 17-bit remainder is above u
        lda     zr4
        cmp     zr2
        lda     zr4+1
        sbc     zr2+1
        bcc     rt_ndivs_4
rt_ndivs_3:
        sec
        lda     zr4
        sbc     zr2
        sta     zr4
        lda     zr4+1
        sbc     zr2+1
        sta     zr4+1
        inc     zt+2                    ; a quotient bit
rt_ndivs_4:
        dex
        bne     rt_ndivs_2
        lda     zt+2
        sta     (zr1),y
        iny
        lda     zt+3
        sta     (zr1),y
        dey
        tya
        bne     rt_ndivs_1
        jmp     rt_lretk

; (CLZ) ( x -- n ): the zeros above x's top bit, of 16; 16 for 0
rt_clz:
        ldy     #0
rt_clz_1:
        lda     zr0+1
        bmi     rt_clz_2
        asl     zr0
        rol     zr0+1
        iny
        cpy     #16
        bne     rt_clz_1
rt_clz_2:
        sty     zr0
        lda     #0
        sta     zr0+1
        rts
