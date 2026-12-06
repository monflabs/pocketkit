; AUTOSTART / AUTOSTOP: make BASIC start a program by itself at its prompt.
; AUTOSTART hook writes "MACHINE LANGUAGE" + JP hook at 0040h-0052h. When
; BASIC reaches the RUN-mode prompt (here: TOBASIC), RUNLOOP finds the
; signature and jumps to hook, which removes it with AUTOSTOP and prints.
; @jump
; @expect halt
; @expect text 0 "STARTED BY ITSELF"
; @expect mem 0040 00 41 43 48 49 4E 45
; @expect mem 0050 C3
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        AUTOSTART hook
        TOBASIC                 ; BASIC prompt -> signature found -> hook

hook:   AUTOSTOP                ; else it would run again at every prompt
        CLRSCR
        PRINTAT 0, 0, "STARTED BY ITSELF"
        halt                    ; stop here for the test; a real program ends
        TOBASIC                 ; with TOBASIC (never RET: entered by a jump)
