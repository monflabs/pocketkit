; Sleep until a key is pressed: 01:FFBB (C3EBh), no caller in the ROM.
; DI, port 11h = FFh and port 12h = 03h (all keyboard strobe lines on, so any
; key raises the key interrupt), EI, HALT. After the interrupt: DI, port
; 12h = C0h, port 11h = 0. AF is preserved; it returns with interrupts
; DISABLED, so put an EI after it. Any other enabled interrupt (the 1 s timer)
; also ends the HALT. The key is not read: call GETCHR / INKEY afterwards.
; Here: sleep, then read the key (09 = A) with GETCHR.
; @keys 09
; @expect out 11
; @expect out 12
; @expect mem 1F00 55 41
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      a, 55h
        FAR     V_KEYHALT
        ei
        ld      (1F00h), a              ; A preserved
        call    GETCHR
        ld      (1F01h), a              ; 41h 'A'
        ret
