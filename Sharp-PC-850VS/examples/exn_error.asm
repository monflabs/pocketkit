; Error handling. Every math routine returns Cy=1 on error and leaves the
; BASIC error number, in BCD, in 7F34h (22h = illegal function argument,
; 21h = division by zero, 20h = overflow, 33h = out of range).
; Only the bank-0/02 core routines also return the code in A; the bank-13
; vectors leave A undefined, so always read 7F34h.
; SQR -4 -> ERROR 22;  1/0 with FN_RCP -> ERROR 21;  9E99*9E99 -> ERROR 20.
; @expect text 0 "SQR -4: ERROR 22"
; @expect text 1 "1/0:    ERROR 21"
; @expect text 2 "9E99^2: ERROR 20"
; @expect mem 7F34 20
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0
        call    RPTCHR

        ld      hl, m4
        call    setx
        call    FN_SQR          ; illegal argument
        ld      hl, t1
        ld      d, 0
        call    report

        xor     a               ; X = 0
        ld      hl, FP_X
        ld      b, 8
clr:    ld      (hl), a
        inc     hl
        djnz    clr
        call    FN_RCP          ; 1/X with X = 0
        ld      hl, t2
        ld      d, 1
        call    report

        ld      hl, big
        call    setx
        call    FN_SQU          ; X^2 overflows
        ld      hl, t3
        ld      d, 2
        call    report
        ret

; report: Cy from the math call, HL = 8-char label, D = row
report: push    af
        ld      e, 0
        ld      b, 8
        push    de
        call    PUTSTR
        pop     de
        pop     af
        ld      e, 8
        jr      c, failed
        ld      hl, okmsg
        ld      b, 2
        jp      PUTSTR
failed: push    de
        ld      hl, errmsg
        ld      b, 6
        call    PUTSTR
        pop     de
        ld      e, 14
        ld      a, (FP_ERR)     ; BCD error number
        push    af
        rrca
        rrca
        rrca
        rrca
        and     0Fh
        add     a, '0'
        push    de
        call    PUTCHR          ; tens digit
        pop     de
        inc     e
        pop     af
        and     0Fh
        add     a, '0'
        jp      PUTCHR          ; units digit

setx:   ld      de, FP_X
        ld      bc, 8
        ldir
        ret

m4:     defb    00h, 08h, 40h, 00h, 00h, 00h, 00h, 00h    ; -4
big:    defb    09h, 90h, 90h, 00h, 00h, 00h, 00h, 00h    ; 9E99
t1:     defm    "SQR -4: "
t2:     defm    "1/0:    "
t3:     defm    "9E99^2: "
okmsg:  defm    "OK"
errmsg: defm    "ERROR "

        include "math.inc"
