;! provides: rt_nadd rt_nsub rt_nmuls rt_nmuladd rt_nmulsub rt_nshl rt_nshr rt_ncmp rt_ndivs rt_clz
;! needs: rt_udivd
; --float f64's inner arithmetic (lib/float/f64.fs): the primitives (N+) (N-) (N*S) (N*+) (N*-)
; (NSHL) (NSHR) (NCMP) (N/S) (CLZ) of src/ir/prims.h, whose meaning src/front/eval.c gives. A
; number is n limbs of 16 bits, the lowest first, each a cell. D = the TOS, ,U the cell
; under it, 2,U the next...; the result in D. LEA, DEC, LD and ST keep the carry that ADC and
; SBC pass from limb to limb. A product of limbs is four MULs: in z4, z5, with the limb
; that is carried in z3, and z4+1 the cell in the middle.

; (N+) ( a b n -- c ): a := a + b, the carry out
rt_nadd:
        stb     z1
        pulu    x,y                     ; b, a
        clrb                            ; (and the carry)
rt_nadd_1:
        ldd     ,y
        adcb    1,x
        adca    ,x++
        std     ,y++
        dec     z1
        bne     rt_nadd_1
        ldd     #0
        rolb
        rts

; (N-) ( a b n -- c ): a := a - b, 1 if it borrowed
rt_nsub:
        stb     z1
        pulu    x,y
        clrb
rt_nsub_1:
        ldd     ,y
        sbcb    1,x
        sbca    ,x++
        std     ,y++
        dec     z1
        bne     rt_nsub_1
        ldd     #0
        rolb
        rts

; (N*S) ( a u c n -- c' ): a := a * u + c, the limb out
rt_nmuls:
        stb     z1
        pulu    d,x,y                   ; c, u, a
        std     z3
        stx     z2
rt_nmuls_1:
        lda     1,y                     ; low * low + c
        ldb     z2+1
        mul
        addd    z3
        std     z5
        lda     #0
        rola
        sta     z4+1
        lda     ,y                      ; high * low
        ldb     z2+1
        mul
        addd    z4+1
        std     z4+1
        lda     #0
        rola
        sta     z4
        lda     1,y                     ; low * high
        ldb     z2
        mul
        addd    z4+1
        std     z4+1
        bcc     rt_nmuls_2
        inc     z4
rt_nmuls_2:
        lda     ,y                      ; high * high
        ldb     z2
        mul
        addd    z4
        std     z3
        ldd     z5
        std     ,y++
        dec     z1
        bne     rt_nmuls_1
        ldd     z3
        rts

; (N*+) ( a b u n -- c ): a := a + b * u, the limb out
rt_nmuladd:
        stb     z1
        pulu    d,x,y                   ; u, b, a
        std     z2
        ldd     #0
        std     z3
rt_nmuladd_1:
        lda     1,x
        ldb     z2+1
        mul
        addd    z3
        std     z5
        lda     #0
        rola
        sta     z4+1
        lda     ,x
        ldb     z2+1
        mul
        addd    z4+1
        std     z4+1
        lda     #0
        rola
        sta     z4
        lda     1,x
        ldb     z2
        mul
        addd    z4+1
        std     z4+1
        bcc     rt_nmuladd_2
        inc     z4
rt_nmuladd_2:
        lda     ,x++
        ldb     z2
        mul
        addd    z4
        std     z3
        ldd     z5
        addd    ,y
        std     ,y++
        bcc     rt_nmuladd_3
        ldd     z3
        addd    #1
        std     z3
rt_nmuladd_3:
        dec     z1
        bne     rt_nmuladd_1
        ldd     z3
        rts

; (N*-) ( a b u n -- c ): a[0..n] := a[0..n] - b * u (n + 1 limbs of a), 1 if it went below 0
rt_nmulsub:
        stb     z1
        pulu    d,x,y                   ; u, b, a
        std     z2
        ldd     #0                      ; the limb carried by the product, with the borrow
        std     z3
rt_nmulsub_1:
        lda     1,x
        ldb     z2+1
        mul
        addd    z3
        std     z5
        lda     #0
        rola
        sta     z4+1
        lda     ,x
        ldb     z2+1
        mul
        addd    z4+1
        std     z4+1
        lda     #0
        rola
        sta     z4
        lda     1,x
        ldb     z2
        mul
        addd    z4+1
        std     z4+1
        bcc     rt_nmulsub_2
        inc     z4
rt_nmulsub_2:
        lda     ,x++
        ldb     z2
        mul
        addd    z4
        std     z3
        ldd     ,y
        subd    z5
        std     ,y++
        bcc     rt_nmulsub_3
        ldd     z3
        addd    #1
        std     z3
rt_nmulsub_3:
        dec     z1
        bne     rt_nmulsub_1
        ldd     ,y
        subd    z3
        std     ,y
        ldd     #0
        rolb
        rts

; (NSHL) ( a k n -- out ): a := a shifted left by k bits, 0 <= k < 16; out: the k bits out. A
; shift by up to 7 bits is a MUL by a power of 2; from 8 up the bytes move one place too.
rt_nshl:
        stb     z1
        pulu    d,x                     ; k, a
        lda     #1
        cmpb    #8
        blo     rt_nshl_1
        subb    #8
        bsr     rt_nshl_p
        ldd     #0
        std     z3
rt_nshl_4:
        lda     1,x                     ; z3 = the 16 bits that the limb before sent up
        ldb     z2
        mul
        orb     z3
        sta     z4
        lda     ,x
        stb     ,x
        ldb     z3+1
        stb     1,x
        ldb     z2
        mul
        orb     z4
        std     z3
        leax    2,x
        dec     z1
        bne     rt_nshl_4
        rts                             ; (D = z3)
rt_nshl_1:
        bsr     rt_nshl_p
        clr     z3
rt_nshl_3:
        lda     1,x
        ldb     z2
        mul
        orb     z3
        stb     1,x
        sta     z3
        lda     ,x
        ldb     z2
        mul
        orb     z3
        stb     ,x++
        sta     z3
        dec     z1
        bne     rt_nshl_3
        tfr     a,b
        clra
        rts
rt_nshl_p:                              ; z2 = A << B
        tstb
        beq     rt_nshl_p2
rt_nshl_p1:
        asla
        decb
        bne     rt_nshl_p1
rt_nshl_p2:
        sta     z2
        rts

; (NSHR) ( a k n -- out ): a := a shifted right by k bits, 0 <= k < 16; out: the k bits out,
; at the top of a limb. The same, from the top: by k is a MUL by 2^(8-k), its high byte.
rt_nshr:
        stb     z1
        ldx     2,u                     ; past the top limb
        aslb
        leax    b,x
        pulu    d
        leau    2,u
        tstb
        beq     rt_nshr_0
        lda     #1
        cmpb    #8
        bls     rt_nshr_1
        negb
        addb    #16
        bsr     rt_nshl_p
        ldd     #0
        std     z3
rt_nshr_4:
        lda     ,-x                     ; the low byte: all of it goes out
        ldb     z2
        mul
        std     z4
        lda     ,-x
        ldb     z2
        mul
        ora     z3+1                    ; the limb: z3, and the high byte's high bits
        sta     1,x
        lda     z3
        sta     ,x
        orb     z4
        stb     z3
        lda     z4+1
        sta     z3+1
        dec     z1
        bne     rt_nshr_4
        ldd     z3
        rts
rt_nshr_1:
        negb
        addb    #8
        bsr     rt_nshl_p
        clr     z3
rt_nshr_3:
        lda     ,--x
        ldb     z2
        mul
        ora     z3
        sta     ,x
        stb     z3
        lda     1,x
        ldb     z2
        mul
        ora     z3
        sta     1,x
        stb     z3
        dec     z1
        bne     rt_nshr_3
        tfr     b,a
        clrb
        rts
rt_nshr_0:
        clra
        rts

; (NCMP) ( a b n -- -1|0|1 ): a against b, unsigned
rt_ncmp:
        stb     z1
        aslb
        pulu    x,y                     ; b, a
        leax    b,x
        leay    b,y
rt_ncmp_1:
        ldd     ,--y
        cmpd    ,--x
        bne     rt_ncmp_2
        dec     z1
        bne     rt_ncmp_1
        ldd     #0
        rts
rt_ncmp_2:
        bhi     rt_ncmp_3
        ldd     #-1
        rts
rt_ncmp_3:
        ldd     #1
        rts

; (N/S) ( a u n -- r ): a := a / u (u not 0), the remainder
rt_ndivs:
        stb     z1
        ldy     2,u                     ; past the top limb
        aslb
        leay    b,y
        pulu    d
        leau    2,u
        std     z3
        ldd     #0
rt_ndivs_1:
        ldx     ,--y
        stx     z2
        bsr     rt_udivd                ; the remainder is below u: the quotient fits
        ldx     z2
        stx     ,y
        dec     z1
        bne     rt_ndivs_1
        rts

; (CLZ) ( x -- n ): the zeros above the top bit of the limb x, 16 for 0
rt_clz:
        ldx     #0
        tsta
        bne     rt_clz_1
        ldx     #8
        tfr     b,a
        tsta
        beq     rt_clz_3
rt_clz_1:
        asla
        bcs     rt_clz_2
        leax    1,x
        bra     rt_clz_1
rt_clz_3:
        ldx     #16
rt_clz_2:
        tfr     x,d
        rts
