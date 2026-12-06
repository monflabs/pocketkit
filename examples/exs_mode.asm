; Leaving a program into another mode: JP CMODE (BC9Dh) shows the C-language menu.
; The mode entries never return. CMODE first calls IORESET (closes files and the
; 11-pin device), then jumps to bank 08h C000h. The other entries work the same way:
; CASLMODE BC7Fh, STAT BCBEh, CONTRAST BBCEh, MODEKEY BE2Ch (A = mode character),
; TEXTLOOP BE1Dh (TEXT editor), BASEN BCA3h (replaces the BASIC program!), BASMODE BD48h.
; @jump
; @expect halt
; @expect text 0 "       *** C ***"
; @expect text 2 " Compile Trace Go Stdout"
        include "g850.inc"
        org     0100h

        jp      CMODE
