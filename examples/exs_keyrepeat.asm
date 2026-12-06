; KEYREPEAT (BCDCh): make GETKEY repeat the key that is being held down.
; Call it after GETKEY has returned a key, while that key is still down. It loads the
; repeat counter 797Eh from the delay 78F1h and sets 7965h bit 1 (if that bit is already
; set it returns at once, NZ, A unchanged; else A = 0). GETKEY then counts 797Eh down
; once per wait pass (one HALT, i.e. one interrupt) and returns the same key again at 0,
; reloading 797Eh from the interval 78F2h. Releasing the key, or pressing another,
; clears 7965h bit 1: call KEYREPEAT again after each new key.
; Boot values: delay 78F1h = 50h, interval 78F2h = 08h passes. The emulator holds a key
; only briefly, so this example shortens both to 2.
; Without KEYREPEAT the second GETKEY would wait for a new key press.
; @setup w 78F1 0202
; @keys 09
; @expect mem 1F00 09 02 09
        include "g850.inc"
        org     0100h

        call    GETKEY                  ; A pressed: 09h
        ld      (1F00h), a
        call    KEYREPEAT               ; still held: arm the repeat
        ld      a, (7965h)
        and     02h
        ld      (1F01h), a              ; bit 1 set
        call    GETKEY                  ; returns 09h again (auto-repeat)
        ld      (1F02h), a
        ret
