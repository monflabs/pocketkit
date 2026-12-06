; EVALSTR for the functions BFN cannot call: FRE, INKEY$, INP.
; FRE: free memory = (VARBOTTOM) - (BASEND) - 1, the bytes between the end
; of the BASIC program and the variables (here 7700h - 201Ch - 1 = 22243).
; INP 23: port 17h (interrupt mask, 0Fh), compared with IN A,(17h).
; INKEY$: no key down -> "" (length 0); then, polling while the test presses
; the A key (keybusy), "A".
; 1F00 FRE (packed)  1F08 INP 23 (packed)  1F10 IN A,(17h)  1F11 INKEY$
; length with no key  1F12 INKEY$ char  1F13 loop count (nonzero)
; 1F14 FRE as an integer  1F16 (VARBOTTOM) - (BASEND) - 1 by hand
; @setup keybusy 200000
; @keys 09
; @expect mem 1F00 0040222430000000 0010150000000000 0F 00 41
; @expect mem 1F14 E356 E356
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        EVALSTR "FRE"
        STX     1F00h
        call    FTOUINT         ; HL = FRE
        ld      (1F14h), hl
        ld      hl, (VARBOTTOM)
        ld      de, (BASEND)
        or      a
        sbc     hl, de
        dec     hl
        ld      (1F16h), hl     ; the same, computed

        in      a, (17h)
        ld      (1F10h), a
        EVALSTR "INP 23"
        STX     1F08h

        EVALSTR "INKEY$"        ; nothing pressed yet
        ld      a, (REG_X + 7)
        ld      (1F11h), a

        xor     a
        ld      (1F13h), a
poll:   ld      hl, 1F13h
        inc     (hl)
        jr      z, done         ; give up after 255 tries
        EVALSTR "INKEY$"
        ld      a, (REG_X + 7)
        or      a
        jr      z, poll
        ld      hl, (REG_X + 5)
        ld      a, (hl)
        ld      (1F12h), a
done:   ret
