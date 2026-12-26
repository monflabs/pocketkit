;! provides: rt_tuck rt_rot rt_mrot rt_2dup rt_2swap rt_2over rt_pick rt_depth
;! needs:
; The stack words that are not inline. The TOS is in zr0; the other items are at rt_dlo,X and
; rt_dhi,X: the second at X, the third at X+1...

; TUCK ( a b -- b a b )
rt_tuck:
        dex
        lda     rt_dlo+1,x
        sta     rt_dlo,x
        lda     rt_dhi+1,x
        sta     rt_dhi,x
        lda     zr0
        sta     rt_dlo+1,x
        lda     zr0+1
        sta     rt_dhi+1,x
        rts

; ROT ( a b c -- b c a )
rt_rot:
        lda     rt_dlo+1,x              ; a
        pha
        lda     rt_dlo,x                ; b
        sta     rt_dlo+1,x
        lda     zr0                     ; c
        sta     rt_dlo,x
        pla
        sta     zr0
        lda     rt_dhi+1,x
        pha
        lda     rt_dhi,x
        sta     rt_dhi+1,x
        lda     zr0+1
        sta     rt_dhi,x
        pla
        sta     zr0+1
        rts

; -ROT ( a b c -- c a b )
rt_mrot:
        lda     rt_dlo,x                ; b
        pha
        lda     rt_dlo+1,x              ; a
        sta     rt_dlo,x
        lda     zr0                     ; c
        sta     rt_dlo+1,x
        pla
        sta     zr0
        lda     rt_dhi,x
        pha
        lda     rt_dhi+1,x
        sta     rt_dhi,x
        lda     zr0+1
        sta     rt_dhi+1,x
        pla
        sta     zr0+1
        rts

; 2DUP ( a b -- a b a b )
rt_2dup:
        dex
        dex
        lda     rt_dlo+2,x
        sta     rt_dlo,x
        lda     rt_dhi+2,x
        sta     rt_dhi,x
        lda     zr0
        sta     rt_dlo+1,x
        lda     zr0+1
        sta     rt_dhi+1,x
        rts

; 2SWAP ( a b c d -- c d a b )
rt_2swap:
        lda     rt_dlo+2,x              ; a <-> c
        ldy     rt_dlo,x
        sta     rt_dlo,x
        tya
        sta     rt_dlo+2,x
        lda     rt_dhi+2,x
        ldy     rt_dhi,x
        sta     rt_dhi,x
        tya
        sta     rt_dhi+2,x
        lda     rt_dlo+1,x              ; b <-> d
        ldy     zr0
        sta     zr0
        tya
        sta     rt_dlo+1,x
        lda     rt_dhi+1,x
        ldy     zr0+1
        sta     zr0+1
        tya
        sta     rt_dhi+1,x
        rts

; 2OVER ( a b c d -- a b c d a b )
rt_2over:
        dex
        dex
        lda     zr0                     ; d
        sta     rt_dlo+1,x
        lda     zr0+1
        sta     rt_dhi+1,x
        lda     rt_dlo+4,x              ; a
        sta     rt_dlo,x
        lda     rt_dhi+4,x
        sta     rt_dhi,x
        lda     rt_dlo+3,x              ; b
        sta     zr0
        lda     rt_dhi+3,x
        sta     zr0+1
        rts

; PICK ( xu .. x0 u -- xu .. x0 xu ): xu is at X+u
rt_pick:
        txa
        clc
        adc     zr0
        tay
        lda     rt_dlo,y
        sta     zr0
        lda     rt_dhi,y
        sta     zr0+1
        rts

; DEPTH ( -- n ): rt_sp0 - X, before the push
rt_depth:
        txa
        eor     #$FF
        sec
        adc     rt_sp0
        pha
        dex
        lda     zr0
        sta     rt_dlo,x
        lda     zr0+1
        sta     rt_dhi,x
        pla
        sta     zr0
        lda     #0
        sta     zr0+1
        rts
