; TOBASIC: wait for a key, then leave the program for the BASIC prompt.
; @jump
; @keys 09
; @expect halt
; @expect text 0 "RUN MODE"
; @expect text 1 ">"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        CLRSCR
        PRINTAT 0, 0, "PRESS A KEY"
        call    GETCHR          ; waits (needs interrupts on)
        TOBASIC                 ; never returns; SP is reset by BASMODE
