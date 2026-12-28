;! provides: rt_nadd rt_nsub rt_nmuls rt_nmuladd rt_nmulsub rt_nshl rt_nshr rt_ncmp rt_ndivs rt_clz
;! needs: rt_umstar rt_udivmod
; --float f64's inner arithmetic (lib/float/f64.fs): the primitives (N+) (N-) (N*S) (N*+) (N*-)
; (NSHL) (NSHR) (NCMP) (N/S) (CLZ) of src/ir/prims.h, whose meaning src/front/eval.c gives. A
; number is n limbs of 16 bits, the lowest first, each a cell. The operands are in $6, $4, $2 and
; $0 (the top), the result in $0. LDDW $5,(IX-$30) loads the cell before IX, and moves IX to it.

; (N+) ( a b n -- c ): a := a + b, the carry out
rt_nadd:
        PRE     IX,$4
        PRE     IZ,$2
        XRW     $6,$6                   ; the carry
rt_nadd_1:
        LDW     $8,(IX+$31)
        LDIW    $10,(IZ+$31)
        ADW     $8,$6
        LDW     $6,0
        JR      NC,rt_nadd_2
        LDW     $6,$30
rt_nadd_2:
        ADW     $8,$10
        JR      NC,rt_nadd_3
        LDW     $6,$30
rt_nadd_3:
        STIW    $8,(IX+$31)
        SBW     $0,$30
        JR      NZ,rt_nadd_1
        LDW     $0,$6
        RTN

; (N-) ( a b n -- c ): a := a - b, 1 if it borrowed
rt_nsub:
        PRE     IX,$4
        PRE     IZ,$2
        XRW     $6,$6
rt_nsub_1:
        LDW     $8,(IX+$31)
        LDIW    $10,(IZ+$31)
        SBW     $8,$6
        LDW     $6,0
        JR      NC,rt_nsub_2
        LDW     $6,$30
rt_nsub_2:
        SBW     $8,$10
        JR      NC,rt_nsub_3
        LDW     $6,$30
rt_nsub_3:
        STIW    $8,(IX+$31)
        SBW     $0,$30
        JR      NZ,rt_nsub_1
        LDW     $0,$6
        RTN

; (N*S) ( a u c n -- c' ): a := a * u + c, the limb out
rt_nmuls:
        PRE     IX,$6
        LDW     $14,$4                  ; u
        LDW     $16,$2                  ; c
        LDW     $18,$0
rt_nmuls_1:
        LDW     $2,(IX+$31)
        LDW     $0,$14
        CAL     rt_umstar
        ADW     $2,$16
        JR      NC,rt_nmuls_2
        ADW     $0,$30
rt_nmuls_2:
        LDW     $16,$0
        STIW    $2,(IX+$31)
        SBW     $18,$30
        JR      NZ,rt_nmuls_1
        RTN

; (N*+) ( a b u n -- c ): a := a + b * u, the limb out
rt_nmuladd:
        PRE     IX,$6
        PRE     IZ,$4
        LDW     $14,$2
        XRW     $16,$16
        LDW     $18,$0
rt_nmuladd_1:
        LDIW    $2,(IZ+$31)
        LDW     $0,$14
        CAL     rt_umstar
        ADW     $2,$16
        JR      NC,rt_nmuladd_2
        ADW     $0,$30
rt_nmuladd_2:
        LDW     $4,(IX+$31)
        ADW     $2,$4
        JR      NC,rt_nmuladd_3
        ADW     $0,$30
rt_nmuladd_3:
        LDW     $16,$0
        STIW    $2,(IX+$31)
        SBW     $18,$30
        JR      NZ,rt_nmuladd_1
        RTN

; (N*-) ( a b u n -- c ): a[0..n] := a[0..n] - b * u (n + 1 limbs of a), 1 if it went below 0
rt_nmulsub:
        PRE     IX,$6
        PRE     IZ,$4
        LDW     $14,$2
        XRW     $16,$16                 ; the limb carried by the product, with the borrow
        LDW     $18,$0
rt_nmulsub_1:
        LDIW    $2,(IZ+$31)
        LDW     $0,$14
        CAL     rt_umstar
        ADW     $2,$16
        JR      NC,rt_nmulsub_2
        ADW     $0,$30
rt_nmulsub_2:
        LDW     $4,(IX+$31)
        SBW     $4,$2
        JR      NC,rt_nmulsub_3
        ADW     $0,$30
rt_nmulsub_3:
        LDW     $16,$0
        STIW    $4,(IX+$31)
        SBW     $18,$30
        JR      NZ,rt_nmulsub_1
        LDW     $4,(IX+$31)
        SBW     $4,$16
        STW     $4,(IX+$31)
        LDW     $0,0
        RTN     NC
        LDW     $0,$30
        RTN

; (NSHL) ( a k n -- out ): a := a shifted left by k bits, 0 <= k < 16; out: the k bits out
rt_nshl:
        PRE     IX,$4
        XRW     $6,$6                   ; the bits from the limb below
rt_nshl_1:
        LDW     $8,(IX+$31)             ; the limb, in $8 to $11, shifted left
        XRW     $10,$10
        LD      $12,$2
        ANC     $12,8
        JR      Z,rt_nshl_2
        BYUM    $8,4
rt_nshl_2:
        ANC     $12,4
        JR      Z,rt_nshl_3
        DIUM    $8,4
rt_nshl_3:
        AN      $12,3
        JR      Z,rt_nshl_5
rt_nshl_4:
        BIUW    $8
        ROUW    $10
        SB      $12,$30
        JR      NZ,rt_nshl_4
rt_nshl_5:
        ORW     $8,$6
        LDW     $6,$10
        STIW    $8,(IX+$31)
        SBW     $0,$30
        JR      NZ,rt_nshl_1
        LDW     $0,$6
        RTN

; (NSHR) ( a k n -- out ): a := a shifted right by k bits, 0 <= k < 16; out: the k bits out,
; at the top of a limb
rt_nshr:
        ADW     $4,$0
        ADW     $4,$0                   ; past the top limb
        PRE     IX,$4
        XRW     $6,$6
rt_nshr_1:
        LDDW    $11,(IX-$30)            ; the limb, in $8 to $11, shifted right
        XRW     $8,$8
        LD      $12,$2
        ANC     $12,8
        JR      Z,rt_nshr_2
        BYDM    $11,4
rt_nshr_2:
        ANC     $12,4
        JR      Z,rt_nshr_3
        DIDM    $11,4
rt_nshr_3:
        AN      $12,3
        JR      Z,rt_nshr_5
rt_nshr_4:
        BIDW    $11
        RODW    $9
        SB      $12,$30
        JR      NZ,rt_nshr_4
rt_nshr_5:
        ORW     $10,$6
        LDW     $6,$8
        STW     $10,(IX+$31)
        SBW     $0,$30
        JR      NZ,rt_nshr_1
        LDW     $0,$6
        RTN

; (NCMP) ( a b n -- -1|0|1 ): a against b, unsigned
rt_ncmp:
        ADW     $4,$0
        ADW     $4,$0
        PRE     IX,$4
        ADW     $2,$0
        ADW     $2,$0
        PRE     IZ,$2
rt_ncmp_1:
        LDDW    $9,(IX-$30)
        LDDW    $11,(IZ-$30)
        SBCW    $8,$10
        JR      NZ,rt_ncmp_2
        SBW     $0,$30
        JR      NZ,rt_ncmp_1
        RTN
rt_ncmp_2:
        LDW     $0,$30
        RTN     NC
        CMPW    $0
        RTN

; (N/S) ( a u n -- r ): a := a / u (u not 0), the remainder
rt_ndivs:
        LDW     $18,$0
        ADW     $4,$0
        ADW     $4,$0                   ; past the top limb
        PRE     IX,$4
        LDW     $14,$2                  ; u
        XRW     $2,$2                   ; the remainder
rt_ndivs_1:
        LDDW    $5,(IX-$30)
        LDW     $0,$14
        CAL     rt_udivmod              ; the remainder is below u: the quotient fits
        STW     $0,(IX+$31)
        SBW     $18,$30
        JR      NZ,rt_ndivs_1
        LDW     $0,$2
        RTN

; (CLZ) ( x -- n ): the zeros above the top bit of the limb x, 16 for 0
rt_clz:
        LDW     $2,$0
        XRW     $0,$0
        ANC     $3,$3
        JR      NZ,rt_clz_1
        LD      $3,$2
        LD      $0,8
        ANC     $3,$3
        JR      NZ,rt_clz_1
        LD      $0,16
        RTN
rt_clz_1:
        ADC     $3,&H80
        RTN     C
        AD      $0,$30
        BIU     $3,JR rt_clz_1
