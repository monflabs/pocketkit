; HWINIT (BFC1h, same code as BFC7h): reset the keyboard/system defaults of the cold start.
; It is the second half of SIOINIT (BFC4h) without the serial settings:
;   78F7h/78FAh/78FDh = RET (removes RAM hooks), 78F1h = 50h (repeat delay),
;   78F2h = 08h (repeat interval), 78F3h = 0Ah, 78F4h = 069Eh (auto power-off ticks),
;   78E3h = 000Ah (FLOADTXT line step), 0038h = JP BC37h, 7965h = 0, 78F0h = 0,
;   7798h = 0, OUT (17h),07h (interrupt mask), OUT (70h),02h.
; Only the opcode bytes of the hooks are rewritten (the old JP address stays behind).
; Registers: A, HL destroyed. A quick way to undo hooks and timeouts before leaving.
; Here: a KEY2ASC hook and a 3-tick power-off timeout are set, then HWINIT.
; @expect mem 78F0 00 50 08 0A 9E06
; @expect mem 78F7 C9
; @expect mem 78FA C9
; @expect mem 78FD C9
; @expect mem 0038 C337BC
; @expect out 17
        include "g850.inc"
        org     0100h

        ld      a, 0C3h                 ; JP 0100h in the KEY2ASC hook
        ld      (78FAh), a
        ld      hl, 0100h
        ld      (78FBh), hl
        ld      hl, 3
        ld      (78F4h), hl             ; power off after 3 ticks
        call    HWINIT
        ret
