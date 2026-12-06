; LCDOFF (BC4Ch), LCDINIT (BFD6h), LCDON (BFD3h) and setting the contrast from a program.
; LCDOFF: LCD commands AEh (display off), A5h (all dots on = SED1560 power save), 24h,
;         then OUT (1Ch),0. The screen memory is kept but the controller is powered down.
; LCDON:  OUT (40h), 40h + 8*(790Dh) (start line), AFh (display on). It does NOT undo
;         A5h / 24h / port 1Ch, so after LCDOFF use LCDINIT, as the power-on code does.
; LCDINIT: A8h, CFh, contrast 80h + (779Ch), 25h, EDh, OUT (1Ch),1, AEh, clears the screen
;         and LCDTOP, redraws the symbols, then falls into LCDON. A contrast byte outside
;         00h-0Ah is replaced by 05h (only while 0038h holds the JP of the interrupt vector).
; Contrast without the CONTRAST screen: store 0-0Ah in 779Ch and either call LCDINIT
; (clears the screen) or wait for LCD ready and OUT (40h), 80h + n.
; The emulator does not show on/off or contrast: only the port writes are checked.
; @expect mem 1F00 05 07
; @expect out 1C
; @expect text 0 "DISPLAY BACK ON"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, 0Ch
        ld      (CONTRASTV), a          ; out of range
        call    LCDINIT                 ; -> 05h
        ld      a, (CONTRASTV)
        ld      (1F00h), a
        call    LCDOFF                  ; display and LCD supply off
        ld      a, 7
        ld      (CONTRASTV), a          ; darker
        call    LCDINIT                 ; back on, contrast 7, screen cleared
        ld      a, (CONTRASTV)
        ld      (1F01h), a
        PRINTAT 0, 0, "DISPLAY BACK ON"
        ld      a, 6                    ; change the contrast directly
        ld      (CONTRASTV), a
        call    lcdset
        ret
lcdset: in      a, (P_LCDCMD)           ; wait until not busy
        and     80h
        jr      nz, lcdset
        ld      a, (CONTRASTV)
        and     1Fh
        or      80h
        out     (P_LCDCMD), a           ; electronic volume = contrast
        ret
