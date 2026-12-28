;! provides: rt_keyq rt_getkey rt_inkey rt_keyclear
;! needs:
; The keyboard of the plain 6502 machine with --playground: pkforth's m6502sim with --keys, and
; the playground's page. The byte at FFF0h gives the next byte typed; FFF1h reads 1 if there is
; one, else 0; FFF2h is the same, and tells the machine that the program waits if there is none.
; Machine-word convention (src/ir/prims.h): results in zr0; keep X, and change nothing else than
; A.

; KEY? ( -- flag ): is there a key for KEY?
rt_keyq:
        lda     #0
        sta     zr0
        sta     zr0+1
        lda     $FFF1
        beq     rt_keyq_1
        dec     zr0
        dec     zr0+1
rt_keyq_1:
        rts

; GETKEY ( -- char ): wait for a key, without echo
rt_getkey:
        lda     $FFF2
        beq     rt_getkey
        lda     $FFF0
        sta     zr0
        lda     #0
        sta     zr0+1
        rts

; INKEY ( -- char ): the key typed, 0 if none
rt_inkey:
        lda     $FFF1
        beq     rt_inkey_1
        lda     $FFF0
rt_inkey_1:
        sta     zr0
        lda     #0
        sta     zr0+1
        rts

; KEY-CLEAR ( -- ): forget the keys typed before
rt_keyclear:
        lda     $FFF1
        beq     rt_keyclear_1
        lda     $FFF0
        jmp     rt_keyclear
rt_keyclear_1:
        rts
