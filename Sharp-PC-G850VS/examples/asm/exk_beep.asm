; Sound: the core of the BASIC BEEP statement is bank 0Eh, vector FF9Ah
; (-> D0EAh). It is not in the IOCS table; reach it with a far call.
;   A  = tone (0-255; 0 is highest; BASIC default 7)
;   BC = length of one beep in cycles of the tone (BASIC default 1400)
;   DE = number of beeps (0 = none); pause of about 0.1 s between beeps
; Out: Cy = 0 (also when BREAK stopped it: read port 1Fh bit 7). BC, DE, HL kept;
; A destroyed.
; The buzzer is driven by toggling port 18h bits 6-7 (C0h on, 00h off).
; Measured on rt850: one cycle lasts 1017 + 136*A T-states.
; @expect beeps
; @expect out 18
; @expect reg cy 0
; @expect reg de 2
        include "g850.inc"
        org     0100h
        ld      a, 20           ; tone
        ld      bc, 100         ; 100 cycles per beep
        ld      de, 2           ; two beeps
        call    beep
        ret
beep:   call    FARCALL         ; far call 0E:FF9A (BEEP core)
        defb    0Eh
        defw    0FF9Ah
