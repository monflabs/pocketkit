; WAITSEC (BC8Bh) waits B seconds but stops early when a key is pressed.
; It returns Cy = 1 in both cases, so test B: 0 = full time elapsed,
; otherwise B = seconds that were left. WAITSEC polls the keyboard in a busy
; loop, so the test harness delivers the key without waiting for a HALT.
; @timer
; @setup keybusy 1000000
; @keys 09
; @expect mem 1F00 01
        include "g850.inc"
        org     0100h

        ld      b, 5
        call    WAITSEC
        ld      a, b
        or      a
        ld      a, 0
        jr      z, full
        inc     a               ; A = 1: interrupted by a key
full:   ld      (1F00h), a
        ret
