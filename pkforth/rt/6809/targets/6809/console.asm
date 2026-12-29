;! provides: rt_emit
;! needs:
; The console of the plain 6809 machine, --target 6809 (pkforth's emulator tools/m6809sim.c):
; a byte written to FF00h goes to its output.
; EMIT: B = character. Keeps every register.
rt_emit:
        stb     $FF00
        rts
