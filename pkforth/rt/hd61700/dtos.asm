;! provides: rt_dtos
;! needs: rt_throw
; D>S ( $2 low, $0 high -- $0 ): the double must fit in a cell, signed or unsigned
; (-32768 .. 65535), else THROW -11, as in Forth850.
rt_dtos:
        ANCW    $0,$0
        JR      Z,rt_dtos_ok            ; 0 .. 65535
        ADW     $0,$30
        JR      NZ,rt_dtos_err          ; the high cell is not -1
        ADC     $3,&H80
        JR      NC,rt_dtos_err
rt_dtos_ok:
        LDW     $0,$2
        RTN
rt_dtos_err:
        LDW     $0,-11
        JP      rt_throw
