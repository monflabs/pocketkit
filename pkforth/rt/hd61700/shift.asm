;! provides: rt_lshift rt_rshift
;! needs:
; LSHIFT RSHIFT ( $2 x, $0 n -- $0 ): 16 places and more give 0
rt_lshift:
        LDW     $4,16
        SBCW    $0,$4
        JR      NC,rt_shift0
rt_lshift_1:
        SB      $0,$30
        JR      C,rt_shift1
        BIUW    $2,JR rt_lshift_1
rt_rshift:
        LDW     $4,16
        SBCW    $0,$4
        JR      NC,rt_shift0
rt_rshift_1:
        SB      $0,$30
        JR      C,rt_shift1
        BIDW    $3,JR rt_rshift_1
rt_shift1:
        LDW     $0,$2
        RTN
rt_shift0:
        XRW     $0,$0
        RTN
