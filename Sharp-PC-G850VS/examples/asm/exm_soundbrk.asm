; SOUND stopped by BREAK: the BEEP core returns Cy = 0 even then, but BREAK
; is still down when it returns, so read port 1Fh bit 7 to know.
; The beep would last 5 x 30000 cycles; ON/BREAK is pressed while it plays.
; @keys 100
; @setup keybusy 100000
; @expect beeps
; @expect mem 1F00 00 01
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        SOUND   60, 30000, 5    ; tone 60, 30000 cycles, five times
        ld      a, 0
        adc     a, 0
        ld      (1F00h), a      ; Cy: 0 even after BREAK
        in      a, (1Fh)
        rlca                    ; bit 7 -> bit 0
        and     1
        ld      (1F01h), a      ; 1 = BREAK stopped it
        ret
