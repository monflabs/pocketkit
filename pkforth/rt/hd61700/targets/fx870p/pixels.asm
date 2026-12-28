;! provides: rt_g_point
;! needs:
; POINT ( x y -- flag ): is the dot on? $2 = x, $0 = y. From the ROM's copy of the display at 123Ch:
; 4 rows of 192 bytes, a byte for each column of 8 dots, bit 7 at the top.
rt_g_point:
        LDW     $4,191
        SBCW    $2,$4
        JR      NC,rt_g_point_0
        LDW     $4,32
        SBCW    $0,$4
        JR      NC,rt_g_point_0
        LD      $6,$0
        LDW     $4,&H123C
        ADW     $4,$2
        LDW     $2,192
        BID     $0
        BID     $0
        BID     $0                      ; the row
rt_g_point_1:
        SB      $0,$30
        JR      C,rt_g_point_2
        ADW     $4,$2
        JR      rt_g_point_1
rt_g_point_2:
        LD      $4,($4)
        AN      $6,7
rt_g_point_3:
        SB      $6,$30
        JR      C,rt_g_point_4
        BIU     $4
        JR      rt_g_point_3
rt_g_point_4:
        ANC     $4,&H80
        JR      Z,rt_g_point_0
        LDW     $0,-1
        RTN
rt_g_point_0:
        XRW     $0,$0
        RTN
