; The four entries of the EDKEY core (00:B626h) differ only in the bank left at C000h.
; EDKEY (BFDFh) jumps straight to B626h, which maps bank 0Dh for the editor actions
; and then bank 1: it always returns with bank 1 mapped (7900h = 1).
; EDPUTCH (BB86h) far-calls it: the caller's bank is restored.
; EDKEY4 (BCB8h) maps bank 1, runs it, returns with bank 4 mapped (for bank-4 callers).
; KEYB86B3 (BE23h) is the same with bank 3. All read the key from 7906h (EDGETKEY).
; Here bank 2 is mapped before each call; 7900h and port 69h are logged after it,
; and the four keys A S D F land in the input line.
; @keys 09 0A 0B 0C
; @expect mem 1F00 01 01 02 02 04 04 03 03
; @expect mem 7C00 415344460D
        include "g850.inc"
        org     0100h

        ld      a, 0FFh
        ld      (7923h), a
        call    INPROMPT
        ld      hl, tab
        ld      de, 1F00h
next:   ld      c, (hl)                 ; BC = entry to test
        inc     hl
        ld      b, (hl)
        inc     hl
        ld      a, b
        or      c
        ret     z
        push    hl
        push    de
        push    bc
        call    EDGETKEY                ; key -> 7906h
        di
        ld      a, 2                    ; map bank 2 (and keep 7900h in step)
        ld      (7900h), a
        call    SETBANK
        ei
        pop     hl
        ld      de, back
        push    de
        jp      (hl)                    ; call the entry
back:   pop     de
        ld      a, (7900h)
        ld      (de), a                 ; bank number in 7900h
        inc     de
        in      a, (69h)
        ld      (de), a                 ; bank really mapped
        inc     de
        pop     hl
        jr      next
tab:    defw    EDKEY, EDPUTCH, EDKEY4, KEYB86B3, 0
