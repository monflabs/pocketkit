; The OUT statement from machine code: 02:FF5B (OUTST, 02:FA10). IX = text - 1.
; OUT n (n = 0-7, the 11-pin interface in pin mode, port 60h bits 0-1 = 0):
;   port 18h = (18h AND 7Ch) + n bit 2 -> bit 0, n bit 1 -> bit 1, n bit 0 ->
;   bit 7 (bit 7 also drives the buzzer), the same mapping as PINSET (BC91h).
;   Other values -> 10h; not in pin mode -> 72h.
; OUT p,v: OUT (C),A with C = p (B = high byte of p), A = v (0-255).
; Here: OUT 6 -> port 18h bits 0-1 set (read back 03h), OUT 24,0 clears it.
; @expect out 18
; @expect mem 1F00 03 00 10
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, t1 - 1
        FAR     V_OUTST
        ret     c
        in      a, (18h)
        and     83h
        ld      (1F00h), a
        ld      ix, t2 - 1
        FAR     V_OUTST
        ret     c
        in      a, (18h)
        and     83h
        ld      (1F01h), a
        ld      ix, t3 - 1
        FAR     V_OUTST         ; OUT 8 -> error
        ld      a, (ERRCODE)
        ld      (1F02h), a
        ret

t1:     defm    "6"
        defb    0Dh
t2:     defm    "24,0"
        defb    0Dh
t3:     defm    "8"
        defb    0Dh
