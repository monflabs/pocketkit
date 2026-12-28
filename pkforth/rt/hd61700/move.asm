;! provides: rt_move rt_cmove rt_cmoveup rt_fill
;! needs:
; MOVE CMOVE CMOVE> ( $4 src, $2 dst, $0 u -- ) and FILL ( $4 addr, $2 u, $0 char -- ), by BUP
; and BDN: they copy from IX to IZ until IX is IY, that byte too.
rt_move:
        LDW     $6,$2
        SBW     $6,$4                   ; dst - src, below u: the copy must start from the end
        SBCW    $6,$0
        JR      C,rt_cmoveup
rt_cmove:
        ANCW    $0,$0
        RTN     Z
        PRE     IX,$4
        PRE     IZ,$2
        SBW     $4,$30
        ADW     $4,$0
        PRE     IY,$4
        BUP
        RTN
rt_cmoveup:
        ANCW    $0,$0
        RTN     Z
        PRE     IY,$4
        SBW     $0,$30
        ADW     $4,$0
        PRE     IX,$4
        ADW     $2,$0
        PRE     IZ,$2
        BDN
        RTN
; FILL: the first byte, then a copy of each to the next
rt_fill:
        ANCW    $2,$2
        RTN     Z
        ST      $0,($4)
        PRE     IX,$4
        ADW     $2,$4                   ; the end
        ADW     $4,$30
        PRE     IZ,$4
        SBW     $2,$4                   ; the bytes to copy
        RTN     Z
        ADW     $2,$4
        SBW     $2,$30
        SBW     $2,$30
        PRE     IY,$2
        BUP
        RTN
