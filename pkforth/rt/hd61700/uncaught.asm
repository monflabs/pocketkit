;! provides: rt_uncaught
;! needs: rt_emit rt_exit rt_type rt_udivmod
; An exception reached the top: show "ERROR n" (silent for -1 ABORT, -2 ABORT" and
; -56 QUIT, as in Forth850) and leave the program. $0 = n.
rt_uncaught:
        LDW     $20,$0
        ADW     $0,$30
        JP      Z,rt_exit               ; -1
        ADW     $0,$30
        JP      Z,rt_exit               ; -2
        LDW     $2,54
        ADW     $2,$0
        JP      Z,rt_exit               ; -56
        LDW     $2,rt_uncaught_msg
        LDW     $0,6
        CAL     rt_type
        ADC     $21,&H80
        JR      NC,rt_uncaught_1
        CMPW    $20
        LD      $0,'-'
        CAL     rt_emit
rt_uncaught_1:
        LD      $22,$31                 ; the digits
rt_uncaught_2:
        LDW     $4,$20
        XRW     $2,$2
        LDW     $0,10
        CAL     rt_udivmod
        PHS     $2                      ; a digit
        AD      $22,$30
        LDW     $20,$0
        ANCW    $20,$20
        JR      NZ,rt_uncaught_2
rt_uncaught_3:
        PPS     $0
        AD      $0,'0'
        CAL     rt_emit
        SB      $22,$30
        JR      NZ,rt_uncaught_3
        LD      $0,10
        CAL     rt_emit
        JP      rt_exit
rt_uncaught_msg: DB "ERROR "
