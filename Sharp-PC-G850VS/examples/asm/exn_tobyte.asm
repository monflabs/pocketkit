; Byte conversions, the string test and CHR$ 0.
; FTOBYTE (BEFBh), NUM2INT (BD5Ah): packed X -> 0..255 in HL and (7F18h).
;   NUM2INT also returns the value in DE; FTOBYTE returns DE = 7F18h.
; FTOBYTENZ (BF55h): the same with the range 1..255.
; Out of range: Cy = 1, 7F34h = 33h. A string in X: Cy = 1, 7F34h = 90h.
; CHKSTR (BF0Dh): Cy = 1 if X is a number; Cy = 0 and Z = 1 if X is a
;   string (byte 4 = D0h). A is kept.
; CHR$ 0 (FN_CHR with X = 0) gives the empty string: D0h descriptor, length 0.
; Results at 7000h: value (L) or error code, one byte per test.
; @expect mem 7000 FF FF 187F FF 00 33 33 90
; @expect mem 7010 01 01 5A D0 00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      hl, n255
        call    LOADX
        call    FTOBYTE         ; 255
        ld      a, l
        ld      (7000h), a
        ld      hl, n255
        call    LOADX
        call    NUM2INT         ; 255, also in DE
        ld      a, e
        ld      (7001h), a
        ld      hl, n255
        call    LOADX
        call    FTOBYTE
        ld      (7002h), de     ; DE = 7F18h, the address
        ld      hl, n255
        call    LOADX
        call    FTOBYTENZ       ; 255
        ld      a, l
        ld      (7004h), a

        ld      hl, zero
        call    LOADX
        call    FTOBYTE         ; 0 is allowed here
        ld      a, l
        ld      (7005h), a
        ld      hl, zero
        call    LOADX
        call    FTOBYTENZ       ; but not here: 33h
        call    err
        ld      (7006h), a
        ld      hl, n256
        call    LOADX
        call    NUM2INT         ; 256: 33h
        call    err
        ld      (7007h), a
        ld      hl, 7E00h       ; a string: 90h
        ld      a, 1
        call    STRX
        call    FTOBYTE
        call    err
        ld      (7008h), a

        ld      a, 5Ah          ; CHKSTR on the string still in X
        call    CHKSTR          ; Cy = 0, Z = 1, A kept
        push    af
        ld      (7012h), a
        pop     hl              ; L = flags
        ld      a, l
        and     41h             ; Z and Cy
        cp      40h             ; Z = 1, Cy = 0?
        ld      a, 1
        jr      z, s1
        xor     a
s1:     ld      (7010h), a      ; 1
        ld      hl, n255
        call    LOADX
        call    CHKSTR          ; a number: Cy = 1
        ld      a, 0
        rla
        ld      (7011h), a      ; Cy = 1

        ld      hl, zero        ; CHR$ 0
        call    LOADX
        xor     a
        ld      (STRPOS), a
        call    FN_CHR
        ld      a, (FP_X + 4)
        ld      (7013h), a      ; D0h: a string
        ld      a, (FP_X + 7)
        ld      (7014h), a      ; length 0
        ret

; err: A = 7F34h if Cy, else FFh
err:    ld      a, 0FFh
        ret     nc
        ld      a, (ERRCODE)
        ret

zero:   defb    00h, 00h, 00h, 00h, 00h, 00h, 00h, 00h
n255:   defb    00h, 20h, 25h, 50h, 00h, 00h, 00h, 00h
n256:   defb    00h, 20h, 25h, 60h, 00h, 00h, 00h, 00h

        include "math.inc"
