;! provides: rt_catch rt_throw rt_handler
;! needs: rt_uncaught rt_execute
; CATCH and THROW. A CATCH frame lives on the return stack (SS), under the return address
; of CATCH's caller: +0 the data stack pointer US (with the whole data stack in memory),
; +2 the previous handler, +4 the registers $20 to $29 of the words that run. rt_handler points
; to the newest frame, 0 when there is none. THROW takes the TOS back from memory, so the cells the
; xt changed keep their new values.
rt_handler: DW  0

; CATCH: $12 = xt, $0 = TOS, the rest at US.
rt_catch:
        PHUW    $1                      ; the whole data stack is in memory
        PHSM    $29,8
        PHSW    $21
        PRE     IX,rt_handler
        LDW     $14,(IX+$31)
        PHSW    $15
        GRE     US,$14
        PHSW    $15
        GRE     SS,$14
        STW     $14,(IX+$31)
        PPUW    $0                      ; TOS back
        CAL     rt_execute              ; run xt
        PPSM    $12,4                   ; returned normally: drop the frame
        PRE     IX,rt_handler
        STW     $14,(IX+$31)
        PPSW    $20
        PPSM    $22,8
        PHUW    $1
        XRW     $0,$0                   ; result 0
        RTN

; THROW: $0 = n, not zero (callers test for 0). Does not return.
rt_throw:
        PRE     IX,rt_handler
        LDW     $14,(IX+$31)
        ANCW    $14,$14
        JP      Z,rt_uncaught
        PRE     SS,$14
        PPSM    $12,4                   ; $12 = US, $14 = the previous handler
        PRE     US,$12                  ; the data stack as it was at CATCH, TOS in memory
        STW     $14,(IX+$31)
        PPSW    $20
        PPSM    $22,8
        RTN                             ; to the caller of CATCH, with n in $0
