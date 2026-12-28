;! provides: rt_fscale
;! needs: rt_umstar rt_udivmod
; F.SCALE ( r n -- ud flag ), for REPRESENT: |r| * 10^n rounded to the nearest, ties to even,
; and true if it was rounded up; 2^32 or more gives 2^32-1 and false. The steps of
; f32_scale10() in src/fmath.c, on 18 words (rt_fsb, the lowest first) and with the point at
; 2^160 (word 10 the integer's low word): m * 2^(e2+n+160), times or divided by 5^6 then by the
; 5s left, which give the same integer.
; $0 = n, $2 = r's high cell, $4 its low cell -> $4 = the low cell of ud, $2 the high one, $0 =
; the flag. Changes $0 to $19.
rt_fscale:
        PRE     IX,rt_fsb               ; B := 0, the sticky word too
        PRE     IZ,rt_fsb+1
        PRE     IY,rt_fsb+36
        ST      $31,(IX+$31)
        BUP
        LDW     $12,64                  ; n, kept between -64 and 64
        ADC     $1,&H80
        JR      C,rt_fscale_1
        SBCW    $12,$0
        JR      NC,rt_fscale_2
        LDW     $0,$12,JR rt_fscale_2
rt_fscale_1:
        CMPW    $12
        SBCW    $0,$12
        JR      NC,rt_fscale_2
        LDW     $0,$12
rt_fscale_2:
        LDW     $10,$0                  ; $10 = n
        LDW     $8,$2
        BIUW    $8
        LD      $8,$9
        LD      $9,$31                  ; $8 = the exponent field
        AN      $2,&H7F
        LD      $3,$31
        ANC     $8,$8
        JR      Z,rt_fscale_sub
        OR      $2,&H80,JR rt_fscale_3
rt_fscale_sub:
        ORCW    $2,$4
        JR      Z,rt_fscale_zero
        ADW     $8,$30
rt_fscale_3:
        ADW     $8,$10
        LDW     $12,150
        SBW     $8,$12                  ; t = e2 + n
        ADC     $11,&H80
        JR      C,rt_fscale_4
        ADC     $9,&H80
        JR      C,rt_fscale_4
        LDW     $12,32                  ; n >= 0 and t >= 32: 2^32 or more
        SBCW    $8,$12
        JR      NC,rt_fscale_sat
rt_fscale_4:
        LDW     $12,160
        ADW     $8,$12                  ; s = t + 160
        ADC     $9,&H80
        JR      NC,rt_fscale_5
rt_fscale_zero:                         ; less than 1/2
        XRW     $4,$4
        XRW     $2,$2,JR rt_fscale_down
rt_fscale_sat:
        LDW     $4,-1
        LDW     $2,$4
rt_fscale_down:
        XRW     $0,$0
        RTN
rt_fscale_5:
        LD      $12,$8
        AN      $12,15
        XRW     $14,$14                 ; m << (s mod 16), in three words: $4, $2, $14
rt_fscale_6:
        SB      $12,$30
        JR      C,rt_fscale_7
        BIUW    $4
        ROUW    $2
        ROUW    $14,JR rt_fscale_6
rt_fscale_7:
        DIDW    $9
        BIUW    $8                      ; the offset of word s / 16, that of m's low bits
        LDW     $12,rt_fsb
        ADW     $8,$12
        PRE     IX,$8
        STIW    $4,(IX+$31)
        STIW    $2,(IX+$31)
        ANCW    $14,$14
        JR      Z,rt_fscale_8
        STW     $14,(IX+$31)            ; (only below word 16)
rt_fscale_8:
        LDW     $12,$10                 ; $12 = |n|, the factors of 5 still to do
        ADC     $11,&H80
        JR      NC,rt_fscale_pass
        CMPW    $12
rt_fscale_pass:
        ANCW    $12,$12
        JP      Z,rt_fscale_done
        LDW     $14,15625               ; $14 = 5^6, or 5^$12
        LDW     $0,6
        SBW     $12,$0
        JR      NC,rt_fscale_9
        ADW     $12,$0
        BIUW    $12
        LDW     $14,rt_fsp5
        ADW     $14,$12
        LDW     $14,($14)
        XRW     $12,$12
rt_fscale_9:
        XRW     $16,$16                 ; the carry, or the remainder
        LD      $18,18
        ADC     $11,&H80
        JR      C,rt_fscale_div
        PRE     IX,rt_fsb               ; B := B * $14, from the lowest word
rt_fscale_m:
        LDW     $0,(IX+$31)
        ANCW    $0,$0
        JR      NZ,rt_fscale_m1
        LDW     $2,$16
        XRW     $16,$16,JR rt_fscale_m3
rt_fscale_m1:
        LDW     $2,$14
        CAL     rt_umstar
        ADW     $2,$16
        JR      NC,rt_fscale_m2
        ADW     $0,$30
rt_fscale_m2:
        LDW     $16,$0
rt_fscale_m3:
        STIW    $2,(IX+$31)
        SB      $18,$30
        JR      NZ,rt_fscale_m
        CAL     rt_fscale_over
        JR      Z,rt_fscale_pass
        JR      rt_fscale_sat           ; 2^192 or more: 2^32 or more
rt_fscale_div:
        PRE     IX,rt_fsb+36            ; B := B / $14, from the highest word
rt_fscale_d:
        LDDW    $5,(IX-$30)
        ORCW    $4,$16
        JR      Z,rt_fscale_d1
        LDW     $2,$16
        LDW     $0,$14
        CAL     rt_udivmod
        LDW     $16,$2
        STW     $0,(IX+$31)
rt_fscale_d1:
        SB      $18,$30
        JR      NZ,rt_fscale_d
        PRE     IX,rt_fsb+36
        LDW     $0,(IX+$31)
        ORW     $0,$16
        STW     $0,(IX+$31)
        JR      rt_fscale_pass
rt_fscale_over:                         ; Z: the words above the integer are 0
        PRE     IX,rt_fsb+24
        LDIM    $0,(IX+$31),8
        ORW     $0,$2
        ORW     $0,$4
        ORW     $0,$6
        LDM     $2,(IX+$31),4
        ORW     $0,$2
        ORW     $0,$4
        RTN
rt_fscale_done:
        CAL     rt_fscale_over
        JP      NZ,rt_fscale_sat
        PRE     IX,rt_fsb+36
        LDW     $6,(IX+$31)             ; $6: the bits below the half
        PRE     IX,rt_fsb
        LD      $18,9
rt_fscale_r:
        LDIW    $0,(IX+$31)
        ORW     $6,$0
        SB      $18,$30
        JR      NZ,rt_fscale_r
        LDIW    $8,(IX+$31)             ; word 9: the half, then the rest
        LDIW    $4,(IX+$31)             ; the integer
        LDW     $2,(IX+$31)
        ADC     $9,&H80
        JP      NC,rt_fscale_down
        AN      $9,&H7F
        ORW     $6,$8
        JR      NZ,rt_fscale_up
        ANC     $4,$30
        JP      Z,rt_fscale_down        ; a half, and the integer even
rt_fscale_up:
        ADW     $4,$30
        JR      NC,rt_fscale_up1
        ADW     $2,$30
        JP      C,rt_fscale_sat         ; it was 2^32-1
rt_fscale_up1:
        LDW     $0,-1
        RTN
rt_fsp5: DW     1,5,25,125,625,3125
rt_fsb: DS      38                      ; the 18 words, and the sticky one
