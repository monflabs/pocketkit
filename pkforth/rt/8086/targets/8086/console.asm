;! provides: rt_emit
;! needs:
; The console of the plain 8086 machine, --target 8086 (pkforth's emulator tools/i86sim.c):
; a byte written to I/O port 1 goes to its output.
; EMIT: AL = character. Keeps every register.
rt_emit:
        out     1,al
        ret
