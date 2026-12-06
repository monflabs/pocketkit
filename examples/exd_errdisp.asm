; ERRDISP (BE08h) shows "ERROR nn" for the BCD error code in 7F34h, and
; ERRLINE (BB6Eh) shows any 24-character message (HL). Both print on the
; row after LASTROW (7923h), scrolling if needed, then set LASTROW to it.
; Side effects: 7903h bit 1 is set (the mode keys are locked, as after a
; BASIC error) and the status symbols are redrawn. MODEUNLK (BD33h) undoes
; the lock. ERRDISP also stores IX in 7F38h.
; @setup w 7F34 26
; @expect text 0 "ERROR 26"
; @expect text 1 "DISK FULL?"
; @expect mem 7922 1701
; @expect mem 7903 60
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR
        ld      a, 0FFh
        ld      (LASTROW), a    ; first message goes to row 0

        call    ERRDISP         ; "ERROR 26" from 7F34h
        ld      hl, msg
        call    ERRLINE         ; 24 characters from HL, on the next row
        call    MODEUNLK        ; clear the mode-key lock (7903h bit 1)
        ret

msg:    defm    "DISK FULL?              "   ; exactly 24 characters
