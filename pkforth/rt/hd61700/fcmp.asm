;! provides: rt_fcmpd rt_fscmp
;! needs:
; f32's comparison, IEEE 754: (FCMP) ( r1 r2 -- n ) and (FSCMP) ( a -- n ), n = -1, 0 or 1 as r1
; is below, equal to or above r2, 2 if one is a NaN (-0 equals 0).
; rt_fcmpd: (FCMP), r2 = A, r1 = B -> $0 = n.
; rt_fscmp: (FSCMP), $0 = a, the cell that points at the float stack's top: r2 there, r1
; under it, both left in place.
rt_fscmp:
        LDW     $0,($0)
        PRE     IX,$0
        LDM     $0,(IX+$31),8
rt_fcmpd:
        LDW     $8,$0
        AN      $9,&H7F
        LDW     $10,$4
        AN      $11,&H7F
        LDW     $12,&H7F80
        SBCW    $12,$8
        JR      C,rt_fcmp_un
        JR      NZ,rt_fcmp_1
        ANCW    $2,$2
        JR      NZ,rt_fcmp_un
rt_fcmp_1:
        SBCW    $12,$10
        JR      C,rt_fcmp_un
        JR      NZ,rt_fcmp_2
        ANCW    $6,$6
        JR      NZ,rt_fcmp_un
rt_fcmp_2:
        ORW     $8,$10                  ; 0 = -0
        ORW     $8,$2
        ORW     $8,$6
        JR      Z,rt_fcmp_eq
        LD      $8,$5                   ; r1's sign
        LD      $9,$5
        XR      $9,$1
        ADC     $9,&H80                 ; C: of different signs
        JR      C,rt_fcmp_gt
        SBCW    $4,$0
        JR      NZ,rt_fcmp_3
        SBCW    $6,$2
        JR      Z,rt_fcmp_eq
rt_fcmp_3:
        LDW     $0,-1
        JR      C,rt_fcmp_4             ; |r1| < |r2|
rt_fcmp_gt:
        LDW     $0,$30
rt_fcmp_4:
        ANC     $8,&H80
        RTN     Z
        CMPW    $0                      ; r1 negative
        RTN
rt_fcmp_eq:
        XRW     $0,$0
        RTN
rt_fcmp_un:
        LDW     $0,2
        RTN
