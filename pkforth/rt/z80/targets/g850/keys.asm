;! provides: rt_inkey rt_keyq rt_keyclear rt_getkey rt_beep
;! needs:
; The keyboard words INKEY KEY? KEY-CLEAR GETKEY and BEEP, as in Forth850 v1.4.
; Machine-word convention (src/ir/prims.h): results in HL; keep IX.
; BEEP is ported from Forth850 v1.4. Copyright (c) 2022, Robert van Engelen.
; BSD 3-Clause License (see pkforth/README.md).

INKEY   equ     0BE53h                  ; A = key code, Cy = 1 if a key is down; keeps C, DE, HL, IX, IY
GETCHR  equ     0BCC4h                  ; wait for a key: A = character; keeps DE, IX, IY

; INKEY ( -- x ): the key held down, 0 if none, 52h if several
rt_inkey:
        call    INKEY
        ld      l, a
        ld      h, 0
        ret

; KEY? ( -- flag ): true if a key is held down
rt_keyq:
        call    INKEY
        sbc     a, a
        ld      l, a
        ld      h, a
        ret

; KEY-CLEAR ( -- ): wait until no key is held down
rt_keyclear:
        call    INKEY
        jr      c, rt_keyclear
        ret

; GETKEY ( -- char ): wait for a key; its character or Forth850's special key code.
; While it waits, the ROM's own cursor blink (7965h bit 2) is off: it would draw a block at
; BASIC's print position (7920h), which has nothing to do with the program's cursor.
rt_getkey:
        push    ix
        ld      hl, 7965h
        ld      a, (hl)
        push    af
        res     2, (hl)
        call    GETCHR                  ; keeps DE
        ld      e, a
        pop     af
        and     04h
        ld      hl, 7965h
        or      (hl)
        ld      (hl), a                 ; bit 2 as it was
        pop     ix
        ld      l, e
        ld      h, 0
        ret

; BEEP ( -- ): a short beep of about 2 kHz on the speaker (port 18h), interrupts off
rt_beep:
        di
        xor     a
        ld      l, a
        ld      h, a
rt_beep_1:
        out     (18h), a
rt_beep_2:
        dec     l
        jr      nz, rt_beep_2
        cpl
        dec     h
        jr      nz, rt_beep_1
        ei
        ret
