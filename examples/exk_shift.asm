; SHIFT combinations. GETKEY (BCFDh) returns the key code + 80h when SHIFT
; is held; GETCHR (BCC4h) returns the character printed on the key in that
; state. SHIFT+A gives "[" ; keyword keys return A = FEh with the BASIC token
; in B (SHIFT+Z = INPUT, token 61h).
; @keys 89 89 91
; @expect mem 1F00 89 5B FE 61
        include "g850.inc"
        org     0100h

        call    GETKEY          ; SHIFT+A as a key code
        ld      (1F00h), a      ; 89h
        call    GETCHR          ; SHIFT+A as a character
        ld      (1F01h), a      ; '['
        call    GETCHR          ; SHIFT+Z: keyword key
        ld      (1F02h), a      ; FEh = token follows in B
        ld      a, b
        ld      (1F03h), a      ; 61h = INPUT
        ret
