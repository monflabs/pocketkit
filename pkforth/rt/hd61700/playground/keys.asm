;! provides: rt_keyq rt_getkey rt_inkey rt_keyclear
;! needs:
; The keyboard of the plain HD61700 machine with --playground: pkforth's hd61700sim with --keys,
; and the playground's page. The byte at FFF0h gives the next byte typed; FFF1h reads 1 if there
; is one, else 0; FFF2h is the same, and tells the machine that the program waits if there is
; none. Machine-word convention (src/ir/prims.h): results in $0.

; KEY? ( -- flag ): is there a key for KEY?
rt_keyq:
        XRW     $0,$0
        PRE     IX,&HFFF1
        LD      $2,(IX+$31)
        SBC     $2,$31
        RTN     Z
        SBW     $0,$30
        RTN

; GETKEY ( -- char ): wait for a key, without echo
rt_getkey:
        PRE     IX,&HFFF2
        LD      $0,(IX+$31)
        SBC     $0,$31
        JR      Z,rt_getkey
        PRE     IX,&HFFF0
        LD      $0,(IX+$31)
        LD      $1,$31
        RTN

; INKEY ( -- char ): the key typed, 0 if none
rt_inkey:
        XRW     $0,$0
        PRE     IX,&HFFF1
        LD      $2,(IX+$31)
        SBC     $2,$31
        RTN     Z
        PRE     IX,&HFFF0
        LD      $0,(IX+$31)
        RTN

; KEY-CLEAR ( -- ): forget the keys typed before
rt_keyclear:
        PRE     IX,&HFFF1
        LD      $2,(IX+$31)
        SBC     $2,$31
        RTN     Z
        PRE     IX,&HFFF0
        LD      $2,(IX+$31)
        JR      rt_keyclear
