; KEYSCAN (BFFAh) is one raw scan of the keyboard matrix, no debounce:
; A = key code (+80h with SHIFT) and Cy = 1, or A = 0 and Cy = 0. It keeps
; BC, DE and HL (it works in the alternate registers). INKEY (BE53h) scans
; twice and also returns the code in B; it keeps C, DE and HL.
; Here: KEYSCAN with no key, then GETKEY waits for SHIFT+A (89h), then
; KEYSCAN and INKEY read the key while it is still held. The test values
; in BC, DE and HL must survive.
; 0200h: A of the first KEYSCAN, GETKEY's code, KEYSCAN's and INKEY's code,
; B after INKEY; 0205h: Cy of KEYSCAN while held; 0206h: C, D, E, H, L kept.
; @keys 89
; @expect mem 0200 00 89 89 89 89 01 33 44 55 66 77
        include "g850.inc"
        org     0100h

        ld      bc, 2233h
        ld      de, 4455h
        ld      hl, 6677h
        call    KEYSCAN         ; nothing pressed: A = 0, Cy = 0
        ld      (0200h), a
        call    GETKEY          ; wait for a key press
        ld      (0201h), a
        call    KEYSCAN         ; still held: A = 89h, Cy = 1
        ld      (0202h), a
        ld      a, 0
        rla
        ld      (0205h), a
        call    INKEY           ; A = B = 89h
        ld      (0203h), a
        ld      a, b
        ld      (0204h), a
        ld      a, c
        ld      (0206h), a
        ld      a, d            ; store D, E in that order
        ld      (0207h), a
        ld      a, e
        ld      (0208h), a
        ld      a, h
        ld      (0209h), a
        ld      a, l
        ld      (020Ah), a
release:
        call    INKEY           ; wait until the key is released
        jr      c, release
        ret
