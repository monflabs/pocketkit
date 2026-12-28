;! provides: rt_keyq rt_getkey rt_inkey rt_keyclear
;! needs:
; The keyboard of the plain eZ80 machine with --playground: pkforth's ez80sim with --keys, and
; the playground's page. Port 1 gives the next byte typed; port 2 reads 1 if there is one, else
; 0; port 3 is the same, and tells the machine that the program waits if there is none.
; Machine-word convention (src/ir/prims.h): results in HL; keep IX.

; KEY? ( -- flag ): is there a key for KEY?
rt_keyq:
        ld      hl, 0
        in      a, (2)
        or      a
        ret     z
        dec     hl
        ret

; GETKEY ( -- char ): wait for a key, without echo
rt_getkey:
        in      a, (3)
        or      a
        jr      z, rt_getkey
        in      a, (1)
        ld      hl, 0
        ld      l, a
        ret

; INKEY ( -- char ): the key typed, 0 if none
rt_inkey:
        ld      hl, 0
        in      a, (2)
        or      a
        ret     z
        in      a, (1)
        ld      l, a
        ret

; KEY-CLEAR ( -- ): forget the keys typed before
rt_keyclear:
        in      a, (2)
        or      a
        ret     z
        in      a, (1)
        jr      rt_keyclear
