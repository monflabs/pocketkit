;! provides: rt_star rt_mstar rt_umstar
;! needs:
; Multiplication, by the processor's MUL, 8 by 8 bits. The operands in X and D; all keep Y.

; * : D = the low cell of X * D
rt_star:
        stx     zw
        std     z1
        lda     zw+1                    ; low * low
        mul
        std     z2
        lda     zw                      ; high * low, into the high byte
        ldb     z1+1
        mul
        addb    z2
        stb     z2
        lda     zw+1                    ; low * high
        ldb     z1
        mul
        addb    z2
        stb     z2
        ldd     z2
        rts

; M* : D, X = the signed double X * D (D its high cell): the unsigned one, less the other
; operand << 16 for each that is negative
rt_mstar:
        bsr     rt_umstar
        tst     z1
        bpl     rt_mstar_1
        subd    z2
rt_mstar_1:
        tst     z2
        bpl     rt_mstar_2
        subd    z1
rt_mstar_2:
        rts

; UM* : D, X = the unsigned double X * D (D its high cell). Leaves X in z1 and D in z2.
rt_umstar:
        stx     z1
        std     z2
        lda     z1+1                    ; low * low
        mul
        std     z4
        lda     z1                      ; high * high
        ldb     z2
        mul
        std     z3
        lda     z1                      ; high * low, in the middle
        ldb     z2+1
        mul
        addd    z3+1
        std     z3+1
        bcc     rt_umstar_1
        inc     z3
rt_umstar_1:
        lda     z1+1                    ; low * high
        ldb     z2
        mul
        addd    z3+1
        std     z3+1
        bcc     rt_umstar_2
        inc     z3
rt_umstar_2:
        ldx     z4
        ldd     z3
        rts
