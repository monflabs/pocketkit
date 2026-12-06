; KEYTST0 (BD36h): is the OFF key down? Direct matrix test, no key buffer, no wait.
; OUT (11h),1 selects strobe 0; IN (10h) bit 0 is the OFF key (key code 01h). If it is
; set, the routine waits about 80 loops and reads again (debounce). Then OUT (11h),0.
; Out: NZ = OFF held (both reads), Z = not held. A = 0 in both cases; other registers kept.
; The power-on code uses it to power off again while OFF is still down.
; Here: poll it in a loop; the queued OFF key is pressed after 20000 busy T-states.
; @setup keybusy 20000
; @keys 01
; @expect mem 1F00 00 01
        include "g850.inc"
        org     0100h

        call    KEYTST0                 ; nothing pressed yet
        ld      a, 0
        jr      z, $+4
        ld      a, 1
        ld      (1F00h), a              ; 0 = Z
        ld      hl, 0
poll:   inc     hl
        ld      a, h
        cp      40h
        ret     z                       ; give up (1F01h stays 0)
        call    KEYTST0
        jr      z, poll
        ld      a, 1
        ld      (1F01h), a              ; NZ: OFF seen
        ret
