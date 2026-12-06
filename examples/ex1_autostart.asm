; RUN-mode autostart hook: 01:FF23 (C39Fh), called by RUNLOOP (00:9635h).
; Every time BASIC enters the RUN-mode prompt (BASMODE, mode key, power on)
; it looks for the 17-byte signature "MACHINE LANGUAGE" + C3h:
; 1. at 8000h with port 19h bit 6 set (external memory there): found ->
;    jumps to 8010h;
; 2. in RAM at 0040h: found -> drops its return address and jumps to 0050h,
;    i.e. the C3h byte is a JP to your code. Not found -> returns.
; So 0040h: "MACHINE LANGUAGE", 0050h: JP start makes a program start by
; itself whenever BASIC shows its prompt. Clear 0040h in the program (or it
; runs again at every prompt). SP is 7FFEh-ish there; end with JP BASMODE.
; Here: write the signature, JP BASMODE; the hook clears it and prints AUTO.
; @jump
; @expect halt
; @expect text 0 "AUTO"
; @expect mem 0040 00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      hl, sig
        ld      de, 0040h
        ld      bc, 19
        ldir
        jp      BASMODE                 ; RUNLOOP -> 01:FF23 -> 0050h -> hook

hook:   xor     a
        ld      (0040h), a              ; remove the signature
        CLRSCR
        PRINTAT 0, 0, "AUTO"
        halt                            ; stop here for the test (no keys)
        jp      BASMODE

sig:    defm    "MACHINE LANGUAGE"
        defb    0C3h
        defw    hook
