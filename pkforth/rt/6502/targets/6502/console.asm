;! provides: rt_emit
;! needs:
; EMIT for the plain 6502 machine (--target 6502): the character in A goes to the console byte
; at FFF0h, the console of pkforth's m6502sim. CR is 0Ah, PAGE 0Ch. Keeps every register and
; every byte of the zero page.
rt_emit:
        sta     $FFF0
        rts
