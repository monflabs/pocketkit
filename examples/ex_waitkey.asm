; Wait for a key, convert it to ASCII, and show it.
; GETCHR (BCC4h) waits for a key and returns its ASCII code in A.
; @keys 09
; @expect text 0 "KEY=A"
; @expect reg a 41
        include "g850.inc"
        org     0100h
        call    GETCHR
        push    af
        ld      hl, msg
        ld      b, 4
        ld      de, 0000h
        call    PUTSTR
        pop     af
        push    af
        ld      de, 0004h
        call    PUTCHR
        pop     af
        ret
msg:    defm    "KEY="
