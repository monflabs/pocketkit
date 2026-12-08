; SOUND: a long low beep, then three short high ones. SOUND returns Cy = 0 even
; when ON/BREAK stops it, so the program reads port 1Fh bit 7 (BREAK still down)
; to stop early (exm_soundbrk.asm shows a beep stopped by BREAK).
; @expect beeps
; @expect out 18
; @expect mem 1F00 00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        SOUND   60, 300, 1      ; tone 60, 300 cycles, once
        in      a, (1Fh)
        rlca                    ; Cy = BREAK down
        jr      c, stopped
        SOUND   5, 200, 3       ; tone 5 (high), 200 cycles, three times
        xor     a
        ld      (1F00h), a      ; 0 = played to the end
        ret
stopped:
        ld      a, 1
        ld      (1F00h), a
        ret
