; Back to the BASIC prompt: 01:FFCD (C289h), what BASMODE (BD48h) jumps to.
; SP = 7FFEh, IORESET (closes files and devices), 7901h bit 1 set, MODEFLAGS
; (7902h) = 40h: always RUN mode, even when called in PRO mode; 7904h bits
; 5-6 cleared (STAT, PRINT=LPRINT), 7F10h-7F27h filled with spaces, then
; RUNLOOP (BFB8h): "RUN MODE" and the > prompt. Never returns.
; Here it is called in PRO mode (7902h = 20h).
; @jump
; @expect halt
; @expect text 0 "RUN MODE"
; @expect text 1 ">"
; @expect mem 7902 40
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      a, 20h
        ld      (MODEFLAGS), a          ; PRO mode
        FAR     V_TOBASIC               ; never returns (SP is reset)
