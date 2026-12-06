; C menu loop 08:FFFA (CMENU): back to the "*** C ***" menu without the C-mode setup
; Far call 08:FFFAh (-> 08:C01Bh), the re-entry of the C-mode menu loop.
; SP = 7FFEh, the menu is drawn (08:C439h, C457h) and keys are read:
; C = Compile, T = Trace, G = Go, S = Stdout toggle (7C01h); RETURN,
; 05h, 0Bh, 0Ch redraw. Never returns. Used on BREAK by the C program
; runner (09:C04Ah), the compiler front-ends (0A/0B/0C/11:D459h) and
; 11:E52Ch. Unlike 08:FFFDh (C000h, = CMODE without IORESET) it does not
; reset 7C00h/7C01h (compiled/stdout flags), 779Ah or the lock flags:
; the menu shows "Stdprn" instead of "Stdout" when 7C01h <> 0.
; Here 7C01h = 1 (printer output selected) is kept.
; @setup w 7C00 0001
; @jump
; @expect halt
; @expect text 0 "       *** C ***"
; @expect text 2 " Compile Trace Go Stdprn"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        FAR     V_CMENU
