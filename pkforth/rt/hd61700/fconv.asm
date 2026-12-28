;! provides: rt_dtof rt_ftod
;! needs: rt_fpack rt_throw
; D>F ( d -- r ): rounded to the nearest. F>D ( r -- d ): toward zero; THROW -11 when r is
; NaN, infinite or out of the double's range. d and r are in A: $0 (high) and $2.
rt_dtof:
        ORCW    $0,$2
        RTN     Z                       ; 0 is 0.0
        LD      $11,$1                  ; the sign
        ADC     $1,&H80
        JR      NC,rt_dtof_1
        INVW    $0
        CMPW    $2
        JR      NZ,rt_dtof_1
        ADW     $0,$30
rt_dtof_1:
        LDW     $8,158
        JP      rt_fpack

rt_ftod:
        LD      $11,$1                  ; the sign
        AN      $1,&H7F
        LDW     $8,$0
        BIUW    $8                      ; $9 = the exponent field
        SBC     $9,127
        JR      C,rt_ftod_zero
        SBC     $9,159
        JR      NC,rt_ftod_err          ; 2^32 or more, infinite or NaN
        AN      $0,&H7F
        OR      $0,&H80
        LD      $1,$31
        SB      $9,150
        JR      C,rt_ftod_right
rt_ftod_1:
        SB      $9,$30
        JR      C,rt_ftod_3
        BIUW    $2
        ROUW    $0,JR rt_ftod_1
rt_ftod_right:
        BIDW    $1
        RODW    $3
        AD      $9,$30
        JR      NZ,rt_ftod_right
rt_ftod_3:
        ADC     $1,&H80
        JR      NC,rt_ftod_4
        ANC     $11,&H80                ; 2^31 or more: only -2^31 fits
        JR      Z,rt_ftod_err
        ANCW    $2,$2
        JR      NZ,rt_ftod_err
        LDW     $12,&H8000
        SBCW    $12,$0
        RTN     Z
rt_ftod_err:
        LDW     $0,-11
        JP      rt_throw
rt_ftod_4:
        ANC     $11,&H80
        RTN     Z
        INVW    $0
        CMPW    $2
        RTN     NZ
        ADW     $0,$30
        RTN
rt_ftod_zero:
        XRW     $0,$0
        XRW     $2,$2
        RTN
