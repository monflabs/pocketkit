;! provides: rt_emit
;! needs:
; EMIT for the plain 68000 machine (--target m68k): write the character to the console byte
; at FFFF01h, the console of pkforth's m68ksim (($FF01).w: addresses have 24 bits). Control
; codes (0Ah for CR, 0Ch for PAGE) are written as they are. In: D0 = character. Keeps every
; register.
rt_emit:
        move.b  d0,($FF01).w
        rts
