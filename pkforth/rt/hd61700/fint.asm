;! provides: rt_ftrunc rt_floor rt_fround
;! needs: rt_fnan
; FTRUNC FLOOR FROUND ( A -- A ): to an integer value toward zero, down, and to the
; nearest (ties to even). Infinities and zeros stay as they are; NaN gives NaN.
rt_ftrunc:
        LD      $16,0
        JR      rt_fint
rt_floor:
        LD      $16,1
        JR      rt_fint
rt_fround:
        LD      $16,2
rt_fint:
        LDW     $8,$0
        AN      $9,&H7F
        LDW     $12,&H7F80
        SBCW    $8,$12
        JR      C,rt_fint_1
        JR      NZ,rt_fint_nan
        ANCW    $2,$2
        RTN     Z                       ; infinite
rt_fint_nan:
        JP      rt_fnan
rt_fint_1:
        LDW     $10,$8
        BIUW    $10                     ; $11 = the exponent field
        SBC     $11,150
        RTN     NC                      ; an integer already
        SBC     $11,127
        JR      NC,rt_fint_frac
        ORCW    $8,$2                   ; |a| < 1
        RTN     Z                       ; zero
        SBC     $16,1
        JR      C,rt_fint_zero
        JR      NZ,rt_fint_2
        ANC     $1,&H80                 ; FLOOR: -1 when negative
        JR      Z,rt_fint_zero
        JR      rt_fint_one
rt_fint_2:
        SBC     $11,126
        JR      NZ,rt_fint_zero         ; FROUND: below 0.5
        AN      $8,&H7F
        OR      $8,$2
        OR      $8,$3
        JR      Z,rt_fint_zero          ; 0.5 exactly: to 0, the even one
rt_fint_one:
        AN      $1,&H80
        OR      $1,&H3F
        LD      $0,&H80
        XRW     $2,$2
        RTN
rt_fint_zero:
        AN      $1,&H80
        LD      $0,$31
        XRW     $2,$2
        RTN
rt_fint_frac:
        LD      $10,150
        SB      $10,$11                 ; the bits of the fraction: 1-23
        XRW     $4,$4
        XRW     $6,$6
rt_fint_3:
        BIUW    $6                      ; $4 (high) and $6: their mask
        ROUW    $4
        OR      $6,$30
        SB      $10,$30
        JR      NZ,rt_fint_3
        LDW     $12,$0
        ANW     $12,$4
        LDW     $14,$2
        ANW     $14,$6
        ORCW    $12,$14                 ; $12 (high) and $14: the fraction
        RTN     Z
        SBC     $16,1
        JR      C,rt_fint_down
        JR      NZ,rt_fint_4
        ANC     $1,&H80                 ; FLOOR: up in magnitude when negative
        JR      NZ,rt_fint_up
        JR      rt_fint_down
rt_fint_4:
        LDW     $8,$4
        LDW     $10,$6
        BIDW    $9
        RODW    $11                     ; the mask / 2, 1 less than a half
        SBW     $14,$10
        JR      NC,rt_fint_5
        SBW     $12,$30
rt_fint_5:
        SBW     $12,$8
        JR      NZ,rt_fint_6
        SBCW    $14,$30
        JR      C,rt_fint_down
        JR      NZ,rt_fint_up
        LDW     $8,$4                   ; half: to even
        LDW     $10,$6
        ADW     $10,$30
        JR      NC,rt_fint_7
        ADW     $8,$30
rt_fint_7:
        ANW     $10,$2                  ; the unit
        ANW     $8,$0
        ORCW    $8,$10
        JR      Z,rt_fint_down
rt_fint_up:
        ORW     $2,$6                   ; the fraction's bits set, plus 1
        ORW     $0,$4
        ADW     $2,$30
        RTN     NC
        ADW     $0,$30
        RTN
rt_fint_6:
        ADC     $13,&H80
        JR      NC,rt_fint_up
rt_fint_down:
        INVW    $4
        INVW    $6
        ANW     $0,$4
        ANW     $2,$6
        RTN
