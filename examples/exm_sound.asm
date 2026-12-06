; SOUND: a long low beep, then three short high ones. Cy = 1 means BREAK stopped it.
; @expect beeps
; @expect out 18
; @expect reg cy 0
; @expect mem 1F00 00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        SOUND   60, 300, 1      ; tone 60, 300 cycles, once
        jr      c, stopped
        SOUND   5, 200, 3       ; tone 5 (high), 200 cycles, three times
        jr      c, stopped
        xor     a
        ld      (1F00h), a      ; 0 = played to the end
        ret
stopped:
        ld      a, 1
        ld      (1F00h), a
        ret
