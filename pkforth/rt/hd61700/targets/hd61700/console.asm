;! provides: rt_emit
;! needs:
; The console of the plain HD61700 machine, --target hd61700 (pkforth's emulator
; tools/hd61700sim.c): a byte written to FFF0h goes to its output.
; EMIT: $0 = the character. Changes IX.
rt_emit:
        PRE     IX,&HFFF0
        ST      $0,(IX+$31)
        RTN
