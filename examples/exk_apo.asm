; Auto power-off. GETKEY (BCFDh) reloads a counter from 78F4h-78F5h
; (cold-start value 069Eh = 1694) each time it is called and counts it down
; once per timer tick (port 14h bit 0). At zero it returns the pseudo key
; code 7Eh. WAITK (BFCDh) and GETCHR (BCC4h) react to 7Eh by powering off
; (unless 78F0h bit 1 is set); GETKEY just returns it, so a program can
; decide itself. Here the timeout is shortened to 3 ticks.
; @timer
; @expect reg a 7E
; @expect mem 78F4 9E06
        include "g850.inc"
        org     0100h
        ld      hl, (78F4h)
        push    hl              ; save the normal timeout
        ld      hl, 3
        ld      (78F4h), hl
        call    GETKEY          ; no key: returns 7Eh after 3 ticks
        pop     hl
        ld      (78F4h), hl     ; restore
        ret
