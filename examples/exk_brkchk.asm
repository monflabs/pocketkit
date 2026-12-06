; BRKCHK (BFB5h) tests the ON/BREAK key (port 1Fh bit 7, read twice with a
; short debounce delay): NZ = pressed. It does not wait.
; INKEY and GETKEY report the BREAK key as code 51h.
; The harness holds BREAK down from the start (@setup brk 1); a loop that
; counts until BREAK therefore stops at once with DE = 1.
; @setup brk 1
; @expect reg de 1
; @expect reg z 0
; @expect mem 0200 51
        include "g850.inc"
        org     0100h
        ld      de, 0
loop:   inc     de              ; ... do some work ...
        call    BRKCHK
        jr      z, loop         ; Z: not pressed
        call    INKEY           ; A = 51h for BREAK
        ld      (0200h), a
        call    BRKCHK          ; still NZ
        ret
