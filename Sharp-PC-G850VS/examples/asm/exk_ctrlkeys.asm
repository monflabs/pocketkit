; KEY2ASC (BE56h) on the special keys: they give control codes, and with
; SHIFT (key code + 80h) some give another code (mode keys and functions).
; Key codes in:  BASIC 19h, SHIFT+BASIC 99h (ASMBL), ANS 23h, SHIFT+ANS
; A3h (contrast), SHIFT+MDF C8h (STAT), . 25h, SHIFT+. A5h (DRG),
; RETURN 28h, SHIFT+RETURN A8h (P<->NP), INS 33h, SHIFT+INS B3h (DEL),
; BS 3Ah, SHIFT+BS BAh, CLS 50h, SHIFT+CLS D0h, TAB 1Dh, <- 21h, ON/BREAK 51h,
; OFF 01h, and the lock keys CAPS 1Bh, kana 1Ch, 2ndF 49h.
; With 78F0h bit 3 set, KEY2ASC returns the key code unchanged (last byte).
; @expect mem 0200 01F015F2042E130D0712090808 0C0B0A1D0506 141110 09
        include "g850.inc"
        org     0100h

        ld      hl, LOCKFLAGS
        res     4, (hl)         ; no 2ndF
        ld      hl, codes
        ld      de, 0200h
next:   ld      a, (hl)
        or      a
        jr      z, raw
        push    hl
        push    de
        call    KEY2ASC
        pop     de
        pop     hl
        ld      (de), a
        inc     de
        inc     hl
        jr      next

raw:    push    de
        ld      hl, 78F0h
        set     3, (hl)
        ld      a, 09h          ; key 'A'
        call    KEY2ASC         ; A = 09h, not converted
        ld      hl, 78F0h
        res     3, (hl)
        pop     de
        ld      (de), a
        ret

codes:  defb    19h, 99h, 23h, 0A3h, 0C8h, 25h, 0A5h, 28h, 0A8h, 33h, 0B3h
        defb    3Ah, 0BAh, 50h, 0D0h, 1Dh, 21h, 51h, 01h, 1Bh, 1Ch, 49h, 0
