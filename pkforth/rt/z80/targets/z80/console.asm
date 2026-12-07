;! provides: rt_emit
;! needs:
; EMIT for the plain Z80 machine (--target z80): write the character to I/O port 1, the
; console of pkforth's z80sim. Control codes (0Ah for CR, 0Ch for PAGE) are written as they
; are. In: A = character. Keeps every register.
rt_emit:
        out     (1), a
        ret
