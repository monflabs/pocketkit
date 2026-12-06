; Read data from another ROM bank directly: copy the 5-byte font pattern of
; "A" from bank 04h. Switch with interrupts off, keep the 7900h shadow in
; sync (the interrupt handler and the trampolines rely on it), and restore
; the original bank before returning.
; The font table address is stored at FFD4h in bank 04h; a glyph is 5 bytes,
; the table starts at character code 10h.
; @expect mem 0200 7C1211127C
; @expect reg a 01
        include "g850.inc"
        org     0100h

        di
        ld      a, (7900h)      ; current bank (shadow)
        push    af
        ld      a, 04h
        ld      (7900h), a
        call    SETBANK         ; BB4Ah: A = bank (does not update 7900h itself)
        ld      hl, (0FFD4h)    ; font table base in bank 04h
        ld      de, ('A' - 10h) * 5
        add     hl, de
        ld      de, 0200h
        ld      bc, 5
        ldir                    ; copy the glyph to RAM
        pop     af
        ld      (7900h), a
        call    SETBANK         ; back to the caller's bank
        ei
        ret
