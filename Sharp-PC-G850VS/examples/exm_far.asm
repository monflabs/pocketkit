; FAR, FSTUB and a hand-written stub: the same call, three ways. Errors come back in Cy.
; @expect mem 1F00 0000141421356237
; @expect mem 1F08 0000141421356237
; @expect mem 1F10 0000141421356237
; @expect mem 1F18 0122
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        LDX     two
        FAR     V_SQR           ; 1. inline: 11 bytes here
        STX     1F00h

        LDX     two
        call    sqr             ; 2. stub made by FSTUB: 3 bytes per call
        STX     1F08h

        LDX     two
        call    sqr2            ; 3. the same stub written by hand
        STX     1F10h

        LDX     minus2
        FAR     V_SQR           ; SQR -2: Cy = 1, ERRCODE = 22h
        ld      a, 0
        adc     a, 0            ; A = Cy
        ld      (1F18h), a
        ld      a, (ERRCODE)
        ld      (1F19h), a
        ret

sqr:    FSTUB   V_SQR
sqr2:   call    FARCALL
        defb    V_SQR >> 16     ; 13h
        defw    V_SQR & 0FFFFh  ; FF82h

two:    defb    00h, 00h, 20h, 00h, 00h, 00h, 00h, 00h      ; 2
minus2: defb    00h, 08h, 20h, 00h, 00h, 00h, 00h, 00h      ; -2 (sign nibble 8)
