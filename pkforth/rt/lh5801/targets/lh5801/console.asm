;! provides: rt_emit
;! needs:
; EMIT for the plain LH5801 machine (--target lh5801): the character in A goes to the console
; byte at F001h in ME1, the console of pkforth's lh5801sim. CR is 0Ah, PAGE 0Ch. Keeps every
; register.
rt_emit:
        STA     #(0F001h)
        RTN
