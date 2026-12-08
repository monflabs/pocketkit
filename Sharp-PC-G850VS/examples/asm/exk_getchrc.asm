; GETCHRC (BCCAh) is GETCHR with the key read through the line editor's key
; input (BE2Fh -> 01:B490h). Lock keys are applied and it waits again;
; arrows come back as editor codes (<- = 1Dh). DE, IX and IY are kept.
; Keys typed: CAPS (CAPS is on after boot: now off), A -> 'a';
; 2ndF, Q -> '!'; <- -> 1Dh.
; @keys 1B 09 49 02 21
; @expect mem 0200 61 21 1D
; @expect reg de 1234
        include "g850.inc"
        org     0100h

        ld      de, 1234h
        call    GETCHRC         ; 'a'
        ld      (0200h), a
        call    GETCHRC         ; '!'
        ld      (0201h), a
        call    GETCHRC         ; 1Dh
        ld      (0202h), a
        ld      hl, LOCKFLAGS
        set     1, (hl)         ; CAPS back on
        ret
