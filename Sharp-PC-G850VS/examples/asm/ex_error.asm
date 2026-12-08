; Error convention: a ROM math routine that fails returns Cy = 1 and stores
; the BASIC error number (BCD) in 7F34h. Only the core routines in bank 0
; also return it in A; the bank-13 functions (SQR, LN, ...) leave A
; undefined, so always read 7F34h. ERRDISP (BE08h) shows "ERROR nn" for the
; code in 7F34h on the next line, as BASIC does.
; Here SQR(-2) fails with error 22h (illegal operation).
; @expect reg cy 1
; @expect reg a 22
; @expect mem 7F34 22
; @expect text 1 "ERROR 22"
        include "g850.inc"
        org     0100h

        ld      hl, minus2
        ld      de, REG_X
        ld      bc, 8
        ldir
        call    sqr
        ret     nc              ; no error: done
        call    ERRDISP         ; display the error message for (7F34h)
        ld      a, (ERRCODE)    ; return the code in A, with Cy = 1
        scf
        ret

sqr:    call    FARCALL
        defb    13h
        defw    0FF82h

minus2: defb    00h, 08h, 20h, 00h, 00h, 00h, 00h, 00h   ; -2 (sign nibble 8)
