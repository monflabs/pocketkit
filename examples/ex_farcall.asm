; Call a routine in another ROM bank through the far-call trampoline.
; SQR lives in bank 13h at vector FF82h. A three-line stub (CALL FARCALL /
; DEFB bank / DEFW address) maps the bank, runs the routine and restores the
; previous bank. Call the stub, not FARCALL itself.
; PRTVAL (BF85h) then formats X as BASIC would print it (into 7A80h).
; @expect mem 7F10 0000141421356237
; @expect text 0 "SQR 2 = 1.414213562"
        include "g850.inc"
        org     0100h

        ld      hl, two         ; X = 2 (8-byte packed BCD)
        ld      de, REG_X
        ld      bc, 8
        ldir
        call    sqr             ; X = sqrt(X)
        ret     c               ; Cy = 1: error, code in A and (7F34h)
        call    PRTVAL          ; text at 7A80h, decimal point at 7A8Bh

        ld      a, ' '          ; clear the screen
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR
        ld      hl, label
        ld      b, 7
        ld      de, 0000h
        call    PUTSTR
        ld      hl, 7A89h       ; sign column; the integer digit is at 7A8Ah, "." at 7A8Bh
        ld      b, 13
        ld      de, 0007h
        call    PUTSTR
        or      a               ; Cy = 0: success
        ret

sqr:    call    FARCALL         ; stub: CALL sqr behaves like a direct call
        defb    13h             ; bank
        defw    0FF82h          ; SQR vector in bank 13h

two:    defb    00h, 00h, 20h, 00h, 00h, 00h, 00h, 00h
label:  defm    "SQR 2 ="
