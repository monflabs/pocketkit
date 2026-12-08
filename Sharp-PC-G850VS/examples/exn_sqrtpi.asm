; Compute SQR(2) * PI with the ROM math library and print the result.
; - FN_SQR is a far call to the bank-13 vector FF82h (square root of packed X).
; - FN_CALCOP (13:FFA3h) computes X = Y op X with the operator character in 796Dh.
; - The result is also stored in BASIC variable A (78C8h), so PRINT A shows it.
; - PRINTX (math.inc) formats X like BASIC's STR$ and prints it.
; Errors would come back as Cy=1 with the BASIC error code in 7F34h.
; @expect text 0 "SQR 2*PI="
; @expect text 1 "4.442882938"
; @expect mem 78C8 0000444288293800
; @expect reg cy 0
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0
        call    RPTCHR          ; clear the screen

        ld      hl, two         ; X = 2
        ld      de, FP_X
        ld      bc, 8
        ldir
        call    FN_SQR          ; X = 1.41421356237...
        ret     c
        ld      hl, pi          ; Y = pi
        ld      de, FP_Y
        ld      bc, 8
        ldir
        ld      a, '*'
        ld      (FP_OP), a
        call    FN_CALCOP       ; X = Y * X  (packed, signed)
        ret     c

        ld      hl, FP_X        ; keep the result: copy X to variable A
        ld      de, VAR_A
        ld      bc, 8
        ldir

        ld      hl, title
        ld      b, 9
        ld      de, 0000h
        call    PUTSTR
        ld      de, 0100h       ; row 1, column 0
        call    PRINTX          ; prints 10 significant digits; destroys X
        or      a               ; Cy = 0: success
        ret

two:    defb    00h, 00h, 20h, 00h, 00h, 00h, 00h, 00h    ; 2
pi:     defb    00h, 00h, 31h, 41h, 59h, 26h, 53h, 59h    ; 3.14159265359
title:  defm    "SQR 2*PI="

        include "math.inc"
