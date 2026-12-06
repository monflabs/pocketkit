; Battery check. BATTEST (BC70h): A = settle delay (the ROM uses 0Fh);
; switches the test load on (OUT 1Eh,1), waits, reads port 1Dh bit 0,
; switches back (OUT 1Eh,3). Cy = 1 means the battery is low.
; BATTCHK (BC6Dh) does the same once, sets 7903h bit 0 and the battery
; symbol if low; AF preserved. rt850 always reports a good battery.
; @expect out 1E
; @expect reg cy 0
; @expect mem 0200 00
        include "g850.inc"
        org     0100h
        call    BATTCHK
        ld      a, (7903h)
        and     01h
        ld      (0200h), a      ; 0: no low-battery flag
        ld      a, 0Fh
        call    BATTEST         ; Cy = 0: battery OK
        ret
