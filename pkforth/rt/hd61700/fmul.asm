;! provides: rt_fstar
;! needs: rt_fpack rt_funpk2 rt_fnan
; F* ( B A -- A ), IEEE 754 binary32.
rt_fstar:
        LD      $17,$1
        XR      $17,$5                  ; the sign of the result
        AN      $1,&H7F
        AN      $5,&H7F
        LDW     $12,&H7F80
        SBCW    $0,$12
        JR      NC,rt_fstar_ainf
        SBCW    $4,$12
        JR      NC,rt_fstar_binf
        ORCW    $0,$2
        JR      Z,rt_fstar_zero
        ORCW    $4,$6
        JR      Z,rt_fstar_zero
        CAL     rt_funpk2
        ADW     $8,$10
        LDW     $10,126
        SBW     $8,$10
        XRW     $12,$12                 ; the product's top, bits 24 and up, in $12 (high) and $14
        XRW     $14,$14
        LD      $16,$2                  ; A's bytes; the product's low ones take their place
        CAL     rt_fstar_byte
        LD      $2,$16
        LD      $16,$3
        CAL     rt_fstar_byte
        OR      $2,$16
        LD      $16,$0
        CAL     rt_fstar_byte
        LD      $1,$12                  ; A = the product >> 16
        LD      $0,$15
        LD      $3,$14
        ANC     $2,$2                   ; the 16 bits below
        LD      $2,$16
        JR      Z,rt_fstar_1
        OR      $2,$30                  ; sticky
rt_fstar_1:
        LD      $11,$17
        JP      rt_fpack
; the product + B * $16, shifted right by 8 into $16
rt_fstar_byte:
        LD      $10,8
rt_fstar_b1:
        ANC     $16,$30                 ; (clears C)
        JR      Z,rt_fstar_b3
        ADW     $14,$6
        JR      NC,rt_fstar_b2
        ADW     $12,$30
rt_fstar_b2:
        ADW     $12,$4
rt_fstar_b3:
        RODW    $13
        RODW    $15
        ROD     $16
        SB      $10,$30
        JR      NZ,rt_fstar_b1
        RTN
rt_fstar_ainf:
        JR      NZ,rt_fstar_nan
        ANCW    $2,$2
        JR      NZ,rt_fstar_nan
        SBCW    $4,$12
        JR      NC,rt_fstar_binf
        ORCW    $4,$6
        JR      Z,rt_fstar_nan          ; inf * 0
rt_fstar_inf:
        LDW     $0,&H7F80
        XRW     $2,$2
rt_fstar_sign:
        AN      $17,&H80
        OR      $1,$17
        RTN
rt_fstar_binf:
        JR      NZ,rt_fstar_nan
        ANCW    $6,$6
        JR      NZ,rt_fstar_nan
        ORCW    $0,$2
        JR      NZ,rt_fstar_inf
rt_fstar_nan:
        JP      rt_fnan
rt_fstar_zero:
        XRW     $0,$0
        XRW     $2,$2,JR rt_fstar_sign
