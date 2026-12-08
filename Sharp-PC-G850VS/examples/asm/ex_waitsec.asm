; Wait 2 seconds with WAITSEC (BC8Bh): B = seconds.
; @timer
; @expect reg b 0
        include "g850.inc"
        org     0100h
        ld      b, 2
        call    WAITSEC
        ret
