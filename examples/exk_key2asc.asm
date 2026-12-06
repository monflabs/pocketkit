; KEY2ASC (BE56h): key code -> character, following the lock keys.
; The table at 8AC5h has three columns per key: plain, SHIFT/2ndF, CAPS.
;   CAPS on (the state after boot): 'A' key 09h -> 'A'
;   CAPS off (7901h bit 1 = 0):      09h -> 'a'
;   SHIFT (key code + 80h):          89h -> '['
;   2ndF lock (7901h bit 4 = 1):     09h -> '['
;   keyword keys give A = FEh and B = token: SHIFT+Z (91h) -> FEh 61h (INPUT)
;   codes >= 53h give A = 0 (Cy = 0)
; KEYTBL (BE92h) uses a fixed table (upper case, no locks): 09h -> 'A'.
; KEY2AS2 (BD57h) ignores CAPS for letters: 09h -> 'A' even with CAPS off.
; @expect mem 0200 41 61 5B 5B FE 61 00 41 41
        include "g850.inc"
        org     0100h
        ld      ix, 0200h
        ld      hl, 7901h       ; lock flags
        ld      a, 09h
        call    KEY2ASC
        ld      (ix+0), a       ; 'A' (CAPS on)
        res     1, (hl)         ; CAPS off
        ld      a, 09h
        call    KEY2ASC
        ld      (ix+1), a       ; 'a'
        ld      a, 89h          ; SHIFT + A
        call    KEY2ASC
        ld      (ix+2), a       ; '['
        set     4, (hl)         ; 2ndF on
        ld      a, 09h
        call    KEY2ASC
        ld      (ix+3), a       ; '['
        res     4, (hl)         ; 2ndF off
        ld      a, 91h          ; SHIFT + Z
        call    KEY2ASC
        ld      (ix+4), a       ; FEh: a BASIC keyword
        ld      (ix+5), b       ; 61h = INPUT token
        ld      a, 55h          ; not a key
        call    KEY2ASC
        ld      (ix+6), a       ; 0
        ld      a, 09h
        call    KEYTBL
        ld      (ix+7), a       ; 'A'
        ld      a, 09h
        call    KEY2AS2
        ld      (ix+8), a       ; 'A' although CAPS is off
        set     1, (hl)         ; CAPS on again
        ret
