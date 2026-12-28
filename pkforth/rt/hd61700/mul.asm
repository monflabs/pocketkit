;! provides: rt_star rt_umstar rt_mstar
;! needs:
; Multiplication: the processor has none.
; rt_star: * ( $2 n1, $0 n2 -- $0 ), as many steps as the smaller number has bits.
rt_star:
        SBCW    $2,$0
        JR      C,rt_star_1
        LDW     $4,$0                   ; $2: the smaller, unsigned
        LDW     $0,$2
        LDW     $2,$4
rt_star_1:
        XRW     $4,$4                   ; the product
rt_star_2:
        BIDW    $3                      ; a bit of $2; Z: no more after it
        JR      C,rt_star_3
        JR      Z,rt_star_4
        BIUW    $0,JR rt_star_2
rt_star_3:
        ADW     $4,$0
        ANCW    $2,$2
        JR      Z,rt_star_4
        BIUW    $0,JR rt_star_2
rt_star_4:
        LDW     $0,$4
        RTN

; rt_umstar: UM* ( $2 u1, $0 u2 -- $2 low, $0 high ). Changes $4 to $6.
rt_umstar:
        XRW     $4,$4                   ; the high cell; the product's low bits push u1 out of $2
        LD      $6,16
rt_umstar_1:
        ANC     $2,$30                  ; (clears C)
        JR      Z,rt_umstar_2
        ADW     $4,$0
rt_umstar_2:
        RODW    $5
        RODW    $3
        SB      $6,$30
        JR      NZ,rt_umstar_1
        LDW     $0,$4
        RTN

; rt_mstar: M* ( $2 n1, $0 n2 -- $2 low, $0 high ): UM*, less n2 << 16 when n1 is negative,
; and n1 << 16 when n2 is. Changes $4 to $11.
rt_mstar:
        LDW     $8,$0
        LDW     $10,$2
        CAL     rt_umstar
        ADC     $11,&H80
        JR      NC,rt_mstar_1
        SBW     $0,$8
rt_mstar_1:
        ADC     $9,&H80
        RTN     NC
        SBW     $0,$10
        RTN
