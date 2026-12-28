;! provides: rt_fslash
;! needs: rt_fpack rt_funpk2 rt_fnan
; F/ ( B A -- B/A ), IEEE 754 binary32.
rt_fslash:
        LD      $17,$1
        XR      $17,$5                  ; the sign of the result
        AN      $1,&H7F
        AN      $5,&H7F
        LDW     $12,&H7F80
        SBCW    $0,$12
        JR      NC,rt_fslash_ainf
        SBCW    $4,$12
        JR      NC,rt_fslash_binf
        ORCW    $0,$2
        JR      Z,rt_fslash_by0
        ORCW    $4,$6
        JR      Z,rt_fslash_zero
        CAL     rt_funpk2
        SBW     $10,$8
        LDW     $8,132
        ADW     $8,$10
        XRW     $12,$12                 ; the quotient, 27 bits: B / A * 2^26
        XRW     $14,$14
        LD      $16,27
rt_fslash_1:
        BIUW    $14
        ROUW    $12
        SBCW    $4,$0
        JR      C,rt_fslash_4
        JR      NZ,rt_fslash_2
        SBCW    $6,$2
        JR      C,rt_fslash_4
rt_fslash_2:
        SBW     $6,$2
        JR      NC,rt_fslash_3
        SBW     $4,$30
rt_fslash_3:
        SBW     $4,$0
        OR      $14,$30
rt_fslash_4:
        BIUW    $6
        ROUW    $4
        SB      $16,$30
        JR      NZ,rt_fslash_1
        LDW     $0,$12
        LDW     $2,$14
        ORCW    $4,$6                   ; the remainder
        JR      Z,rt_fslash_5
        OR      $2,$30                  ; sticky
rt_fslash_5:
        LD      $11,$17
        JP      rt_fpack
rt_fslash_ainf:
        JR      NZ,rt_fslash_nan
        ANCW    $2,$2
        JR      NZ,rt_fslash_nan
        SBCW    $4,$12
        JR      NC,rt_fslash_nan        ; inf / inf
rt_fslash_zero:
        XRW     $0,$0
        XRW     $2,$2
rt_fslash_sign:
        AN      $17,&H80
        OR      $1,$17
        RTN
rt_fslash_binf:
        JR      NZ,rt_fslash_nan
        ANCW    $6,$6
        JR      NZ,rt_fslash_nan
rt_fslash_inf:
        LDW     $0,&H7F80
        XRW     $2,$2,JR rt_fslash_sign
rt_fslash_by0:
        ORCW    $4,$6
        JR      NZ,rt_fslash_inf
rt_fslash_nan:
        JP      rt_fnan                 ; 0 / 0
