; GETCHR (BCC4h) = WAITK + KEY2ASC + handling of the special keys:
;  - CAPS, 2ndF, kana and DRG are applied (LOCKKEY) and GETCHR waits again;
;  - mode keys (BASIC, TEXT, C, STAT, ASMBL, BASE-N, contrast) LEAVE your
;    program (they jump to the mode) unless 7903h bit 1 is set: then they
;    are ignored. OFF powers off (PWROFF2, chapter 4.8; power-on: 4.10).
; Keys typed: BASIC (ignored because of the lock), CAPS (toggles CAPS off),
; A -> 'a'.
; @keys 19 1B 09
; @expect reg a 61
; @expect mem 7901 00
        include "g850.inc"
        org     0100h
        ld      hl, 7903h
        set     1, (hl)         ; lock the mode keys
        call    GETCHR          ; A = 'a'
        ld      hl, 7903h
        res     1, (hl)         ; unlock (restore the normal state)
        ret
