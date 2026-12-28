;! provides: rt_fplus rt_fminus
;! needs: rt_fpack rt_funpk2 rt_fnan
; F+ and F- ( B A -- A ), IEEE 754 binary32 (fmath.asm says where A and B are).
rt_fminus:
        XR      $1,&H80
rt_fplus:
        LDW     $8,$0
        AN      $9,&H7F                 ; |A|, its high cell
        LDW     $10,$4
        AN      $11,&H7F                ; |B|
        LDW     $12,&H7F80
        SBCW    $8,$12
        JR      NC,rt_fplus_ainf
        SBCW    $10,$12
        JR      NC,rt_fplus_binf
        ORCW    $8,$2
        JR      Z,rt_fplus_azero
        ORCW    $10,$6
        RTN     Z                       ; B zero: A
        SBCW    $8,$10
        JR      C,rt_fplus_1
        JR      NZ,rt_fplus_2
        SBCW    $2,$6
        JR      NC,rt_fplus_2
rt_fplus_1:
        LDM     $12,$0,4                ; A: the larger magnitude
        LDM     $0,$4,4
        LDM     $4,$12,4
rt_fplus_2:
        LD      $17,$1                  ; the sign of the result
        LD      $16,$1
        XR      $16,$5                  ; bit 7: subtract
        AN      $1,&H7F
        AN      $5,&H7F
        CAL     rt_funpk2
        LD      $1,$0                   ; A << 7, B << 7: the leading bit from 23 to 30
        LD      $0,$3
        LD      $3,$2
        LD      $2,$31
        BIDW    $1
        RODW    $3
        LD      $5,$4
        LD      $4,$7
        LD      $7,$6
        LD      $6,$31
        BIDW    $5
        RODW    $7
        LDW     $12,$8
        SBW     $12,$10                 ; the places to shift B right
        LDW     $14,31
        SBCW    $12,$14
        JR      C,rt_fplus_3
        XRW     $4,$4                   ; only a sticky bit left of B
        LDW     $6,$30,JR rt_fplus_7
rt_fplus_3:
        LD      $14,$31                 ; the bits lost
rt_fplus_4:
        SBC     $12,8
        JR      C,rt_fplus_5
        OR      $14,$6
        LD      $6,$7
        LD      $7,$4
        LD      $4,$5
        LD      $5,$31
        SB      $12,8,JR rt_fplus_4
rt_fplus_5:
        SB      $12,$30
        JR      C,rt_fplus_6
        BIDW    $5
        RODW    $7
        JR      NC,rt_fplus_5
        OR      $14,$30,JR rt_fplus_5
rt_fplus_6:
        ANC     $14,$14
        JR      Z,rt_fplus_7
        OR      $6,$30                  ; sticky
rt_fplus_7:
        ADW     $8,$30
        ANC     $16,&H80
        JR      NZ,rt_fplus_9
        ADW     $2,$6
        JR      NC,rt_fplus_8
        ADW     $0,$30
rt_fplus_8:
        ADW     $0,$4
        LD      $11,$17
        JP      rt_fpack
rt_fplus_9:
        SBW     $2,$6
        JR      NC,rt_fplus_10
        SBW     $0,$30
rt_fplus_10:
        SBW     $0,$4
        ORCW    $0,$2
        RTN     Z                       ; x - x = +0
        LD      $11,$17
        JP      rt_fpack
rt_fplus_azero:
        ORCW    $10,$6
        JR      NZ,rt_fplus_b
        AN      $1,$5                   ; -0 + -0 = -0, else +0
        RTN
rt_fplus_binf:                          ; A is finite
        JR      NZ,rt_fplus_nan
        ANCW    $6,$6
        JR      NZ,rt_fplus_nan
rt_fplus_b:
        LDM     $0,$4,4
        RTN
rt_fplus_ainf:
        JR      NZ,rt_fplus_nan
        ANCW    $2,$2
        JR      NZ,rt_fplus_nan
        SBCW    $10,$12
        RTN     C                       ; A infinite, B finite
        JR      NZ,rt_fplus_nan
        ANCW    $6,$6
        JR      NZ,rt_fplus_nan
        XRC     $1,$5
        RTN     Z                       ; the same infinity
rt_fplus_nan:
        JP      rt_fnan
