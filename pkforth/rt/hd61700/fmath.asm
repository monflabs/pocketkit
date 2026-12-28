;! provides: rt_fpack rt_funpk rt_fnan rt_funpk2
;! needs:
; IEEE 754 binary32 on the HD61700: what the float routines share. A float is two cells, its high
; 16 bits on top: the routines have the top float, A, in $0 (high) and $2 (low), and the one
; under it, B, in $4 and $6; the result is A. They may change $0 to $17.
; rt_fpack: A = m (not 0), $8 = e, $11 = the sign (bit 7) -> A = the float
;   sign * m / 2^31 * 2^(e-127), rounded to the nearest (ties to even): infinite when too
;   large, subnormal or zero when too small. Changes $8 to $14.
; rt_funpk: A = a finite float, not zero, its sign clear -> A = its significand (bit 23
;   set) and $8 = its exponent, a = A * 2^($8-150) ($8 below 1 for a subnormal number).
; rt_funpk2: the same for A and for B, whose exponent is in $10. Changes $12 to $15.
; rt_fnan: A = the NaN (7FC00000h).
rt_fnan:
        LDW     $0,&H7FC0
        XRW     $2,$2
        RTN

rt_fpack:
        ANC     $1,$1
        JR      NZ,rt_fpack_1
        LD      $1,$0                   ; 8 places at once
        LD      $0,$3
        LD      $3,$2
        LD      $2,$31
        LDW     $12,8
        SBW     $8,$12,JR rt_fpack
rt_fpack_1:
        ANC     $1,&H80                 ; up to bit 31
        JR      NZ,rt_fpack_2
        SBW     $8,$30
        BIUW    $2
        ROUW    $0,JR rt_fpack_1
rt_fpack_2:
        ADC     $9,&H80
        JR      C,rt_fpack_low          ; e < 0
        ANC     $9,$9
        JR      NZ,rt_fpack_inf
        SBC     $8,255
        JR      NC,rt_fpack_inf
        ANC     $8,$8
        JR      NZ,rt_fpack_7
rt_fpack_low:                           ; below the normal range: shift right 1 - e
        LDW     $12,1
        SBW     $12,$8
        LDW     $8,1
        LDW     $14,32
        SBCW    $12,$14
        JR      C,rt_fpack_3
        XRW     $0,$0                   ; only a sticky bit
        LDW     $2,1
        JR      rt_fpack_7
rt_fpack_3:
        LD      $14,$31                 ; the bits lost
rt_fpack_4:
        SBC     $12,8
        JR      C,rt_fpack_5
        OR      $14,$2
        LD      $2,$3
        LD      $3,$0
        LD      $0,$1
        LD      $1,$31
        SB      $12,8,JR rt_fpack_4
rt_fpack_5:
        SB      $12,$30
        JR      C,rt_fpack_6
        BIDW    $1
        RODW    $3
        JR      NC,rt_fpack_5
        OR      $14,$30,JR rt_fpack_5
rt_fpack_6:
        ANC     $14,$14
        JR      Z,rt_fpack_7
        OR      $2,$30                  ; sticky
rt_fpack_7:
        LD      $12,$2                  ; the 8 bits under the significand
        LD      $2,$3
        LD      $3,$0
        LD      $0,$1
        LD      $1,$31
        SBC     $12,&H80
        JR      C,rt_fpack_9
        JR      NZ,rt_fpack_8
        ANC     $2,$30                  ; half: to even
        JR      Z,rt_fpack_9
rt_fpack_8:
        ADW     $2,$30
        JR      NC,rt_fpack_9
        ADW     $0,$30
rt_fpack_9:
        SBW     $8,$30                  ; bit 23 of the significand adds 1 to the exponent
        LD      $9,$8                   ; the exponent << 7
        LD      $8,$31
        BIDW    $9
        ADW     $0,$8
rt_fpack_sign:
        AN      $11,&H80
        OR      $1,$11
        RTN
rt_fpack_inf:
        LDW     $0,&H7F80
        XRW     $2,$2,JR rt_fpack_sign

rt_funpk:
        LDW     $8,$0
        BIUW    $8
        LD      $8,$9                   ; the exponent field
        LD      $9,$31
        AN      $0,&H7F
        LD      $1,$31
        ANC     $8,$8
        JR      Z,rt_funpk_1
        OR      $0,&H80
        RTN
rt_funpk_1:
        ADW     $8,$30                  ; subnormal: normalise
rt_funpk_2:
        SBW     $8,$30
        BIUW    $2
        ROUW    $0
        ANC     $0,&H80
        JR      Z,rt_funpk_2
        RTN

rt_funpk2:
        LDM     $12,$0,4
        LDM     $0,$4,4
        CAL     rt_funpk
        LDM     $4,$0,4
        LDW     $10,$8
        LDM     $0,$12,4
        JP      rt_funpk
