; APOFF (BE32h) is the auto power-off path that WAITK (BFCDh) and GETCHR
; take when GETKEY returns 7Eh (the timeout in 78F4h ran out): it fills
; 7F20h-7F27h with A5h, closes the I/O, sets the 11-pin outputs low and
; calls POWEROFF. It never returns; rt850 stops in the HALT loop.
; @expect halt
; @expect mem 7F20 A5A5A5A5A5A5A5A5
; @expect out 1E
        include "g850.inc"
        org     0100h

        jp      APOFF
