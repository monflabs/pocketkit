;! provides: rt_type
;! needs: rt_emit
; TYPE ( $2 addr, $0 u -- ) through EMIT, which keeps $2 to $11.
rt_type:
        LDW     $4,$0
rt_type_1:
        ANCW    $4,$4
        RTN     Z
        LD      $0,($2)
        ADW     $2,$30
        CAL     rt_emit
        SBW     $4,$30,JR rt_type_1
