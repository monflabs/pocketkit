;! provides: rt_umslmod rt_smrem rt_fmmod rt_slmod rt_slash rt_mod rt_starslmod rt_starslash rt_sdivmod rt_udivmod
;! needs: rt_mstar
; Division, 32 by 16 bits, a bit at a time. A quotient that does not fit in 16 bits, and that of
; a division by 0, is -1 (the result is undefined in Forth).
; rt_udivmod: ($4 low, $2 high) / $0, $2 below $0 -> $0 = quotient, $2 = remainder, unsigned.
;   Changes $6.
; rt_sdivmod: the same signed, rounded toward zero, for any $2. Changes $6 to $9.
; The others are the Forth words, their operands in $4, $2 and $0 (the top):
;   UM/MOD SM/REM FM/MOD ( d n -- rem quot ), /MOD ( n m -- rem quot ), / MOD,
;   */MOD ( n1 n2 n3 -- rem quot ), */.
rt_umslmod:
        SBCW    $2,$0
        JR      NC,rt_divover           ; the quotient does not fit
rt_udivmod:
        LD      $6,16
        ANCW    $2,$2
        JR      NZ,rt_udivmod_1
        ANC     $5,$5
        JR      NZ,rt_udivmod_1
        LD      $5,$4                   ; below 256: 8 steps are enough
        LD      $4,$31
        LD      $6,8
rt_udivmod_1:
        BIUW    $4
        ROUW    $2
        JR      C,rt_udivmod_2
        SBCW    $2,$0
        JR      C,rt_udivmod_3
rt_udivmod_2:
        SBW     $2,$0
        OR      $4,$30
rt_udivmod_3:
        SB      $6,$30
        JR      NZ,rt_udivmod_1
        LDW     $0,$4
        RTN
rt_divover:
        LDW     $0,-1
        RTN

; / and */ leave the remainder in $2, where nobody looks
rt_slash:
rt_slmod:
        LDW     $4,$2                   ; n as a double
        XRW     $2,$2
        ADC     $5,&H80
        JR      NC,rt_sdivmod
        INVW    $2
rt_smrem:
rt_sdivmod:
        LD      $8,$3                   ; the sign of the remainder
        LD      $9,$3
        XR      $9,$1                   ; the sign of the quotient
        ADC     $8,&H80
        JR      NC,rt_sdivmod_1
        INVW    $2
        CMPW    $4
        JR      NZ,rt_sdivmod_1
        ADW     $2,$30
rt_sdivmod_1:
        ADC     $1,&H80
        JR      NC,rt_sdivmod_2
        CMPW    $0
rt_sdivmod_2:
        SBCW    $2,$0
        JR      NC,rt_divover
        CAL     rt_udivmod
        ADC     $8,&H80
        JR      NC,rt_sdivmod_3
        CMPW    $2
rt_sdivmod_3:
        ADC     $9,&H80
        RTN     NC
        CMPW    $0
        RTN
rt_mod:
        CAL     rt_slmod
        LDW     $0,$2
        RTN

; FM/MOD: floored. After SM/REM, when the remainder is not zero and its sign differs from
; the divisor's: remainder + divisor, quotient - 1.
rt_fmmod:
        LDW     $10,$0
        CAL     rt_sdivmod
        ANCW    $2,$2
        RTN     Z
        LD      $8,$3
        XR      $8,$11
        ADC     $8,&H80
        RTN     NC
        ADW     $2,$10
        SBW     $0,$30
        RTN
rt_starslash:
rt_starslmod:
        LDW     $12,$0
        LDW     $0,$4
        CAL     rt_mstar
        LDW     $4,$2
        LDW     $2,$0
        LDW     $0,$12
        JP      rt_sdivmod
