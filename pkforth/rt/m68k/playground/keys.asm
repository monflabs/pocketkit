;! provides: rt_keyq rt_getkey rt_inkey rt_keyclear
;! needs:
; The keyboard of the plain 68000 machine with --playground: pkforth's m68ksim with --keys, and
; the playground's page. The byte at FFFF01h gives the next byte typed; FFFF03h reads 1 if there
; is one, else 0; FFFF05h is the same, and tells the machine that the program waits if there is
; none. Machine-word convention (src/ir/prims.h): results in D7; change nothing else than D0.

; KEY? ( -- flag ): is there a key for KEY?
rt_keyq:
        moveq   #0,d7
        tst.b   ($FF03).w
        beq.s   rt_keyq_1
        moveq   #-1,d7
rt_keyq_1:
        rts

; GETKEY ( -- char ): wait for a key, without echo
rt_getkey:
        tst.b   ($FF05).w
        beq.s   rt_getkey
        moveq   #0,d7
        move.b  ($FF01).w,d7
        rts

; INKEY ( -- char ): the key typed, 0 if none
rt_inkey:
        moveq   #0,d7
        tst.b   ($FF03).w
        beq.s   rt_inkey_1
        move.b  ($FF01).w,d7
rt_inkey_1:
        rts

; KEY-CLEAR ( -- ): forget the keys typed before
rt_keyclear:
        tst.b   ($FF03).w
        beq.s   rt_keyclear_1
        move.b  ($FF01).w,d0
        bra.s   rt_keyclear
rt_keyclear_1:
        rts
