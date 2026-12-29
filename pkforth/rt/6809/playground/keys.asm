;! provides: rt_keyq rt_getkey rt_inkey rt_keyclear
;! needs:
; The keyboard of the plain 6809 machine with --playground: pkforth's m6809sim with --keys, and
; the playground's page. A read of FF00h gives the next byte typed; FF01h reads 1 if there is one,
; else 0; FF02h is the same, and tells the machine that the program waits if there is none.
; Machine-word convention (src/ir/prims.h): results in D; U and S kept.

; KEY? ( -- flag ): is there a key for KEY?
rt_keyq:
        ldb     $FF01
        negb
        sex
        rts

; GETKEY ( -- char ): wait for a key, without echo
rt_getkey:
        ldb     $FF02
        beq     rt_getkey
        ldb     $FF00
        clra
        rts

; INKEY ( -- char ): the key typed, 0 if none
rt_inkey:
        ldb     $FF01
        beq     rt_inkey_1
        ldb     $FF00
rt_inkey_1:
        clra
        rts

; KEY-CLEAR ( -- ): forget the keys typed before (TST reads a byte and keeps D, the top of the stack)
rt_keyclear:
        tst     $FF01
        beq     rt_keyclear_1
        tst     $FF00
        bra     rt_keyclear
rt_keyclear_1:
        rts
