; Enter the TEXT-mode main menu (0F:FFD6h) from machine code.
; 0F:FFD6h (D4FDh) is the TEXT key's entry: SP = 7FF8h, clear the screen,
; reset the lock/mode bits (7901h-7904h), set 7902h bit 3 (TEXT mode), IORESET,
; clear 77ABh bit 0, then show "*** TEXT EDITOR ***" with
; Edit Del Print / Sio File Basic Rfile and wait for a key: E edit (TEXTLOOP
; BE1Dh), F the program-file menu, R the RAM-data-file menu (0F:FFD3h), and
; D, P, S, B, L far calls into bank 03h. It never returns: jump to it.
; @jump
; @expect halt
; @expect text 0 "  *** TEXT EDITOR ***"
; @expect text 2 " Edit Del  Print"
; @expect text 3 " Sio  File Basic Rfile"
; @expect mem 7902 08
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        FAR     V_TEXTMENU
