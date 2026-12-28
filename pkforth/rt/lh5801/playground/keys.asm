;! provides: rt_keyq rt_getkey rt_inkey rt_keyclear
;! needs:
; The keyboard of the plain LH5801 machine with --playground: pkforth's lh5801sim with --keys,
; and the playground's page. The byte at F001h in ME1 gives the next byte typed; F002h reads 1 if
; there is one, else 0; F003h is the same, and tells the machine that the program waits if there
; is none. Machine-word convention (src/ir/prims.h): results in Y; keep U, and change nothing
; else than A.

; KEY? ( -- flag ): is there a key for KEY?
rt_keyq:
        LDA     #(0F002h)
        BZS     rt_keyq_1
        LDI     A,$FF
rt_keyq_1:
        STA     YH
        STA     YL
        RTN

; GETKEY ( -- char ): wait for a key, without echo
rt_getkey:
        LDA     #(0F003h)
        BZS     rt_getkey
        LDA     #(0F001h)
        STA     YL
        LDI     YH,0
        RTN

; INKEY ( -- char ): the key typed, 0 if none
rt_inkey:
        LDA     #(0F002h)
        BZS     rt_inkey_1
        LDA     #(0F001h)
rt_inkey_1:
        STA     YL
        LDI     YH,0
        RTN

; KEY-CLEAR ( -- ): forget the keys typed before
rt_keyclear:
        LDA     #(0F002h)
        BZS     rt_keyclear_1
        LDA     #(0F001h)
        BCH     rt_keyclear
rt_keyclear_1:
        RTN
