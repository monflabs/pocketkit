; CONTRAST (BBCEh): the LCD contrast screen; adjust with up/down, leave with CLS.
; The routine never returns: it resets SP to 7FF8h, shows "*** LCD CONTRAST ***"
; with DARK/LIGHT arrows, and loops on GETCHR. Up (1Eh) adds 1 to the contrast
; byte 779Ch (max 0Ah), down (1Fh) subtracts 1 (min 00h); each change is sent at
; once as OUT (40h), 80h + n. CLS (0Ch / 0Bh) leaves through BASMODE (BD48h).
; Here: 779Ch = 3, then up, up, up, down, CLS -> 779Ch = 5, BASIC prompt.
; @jump
; @keys 20 20 20 1F 50
; @expect halt
; @expect mem 779C 05
; @expect text 0 "RUN MODE"
; @expect out 40
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, 3
        ld      (779Ch), a      ; start value (cold start leaves 00h)
        jp      CONTRAST        ; never returns
