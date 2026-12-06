; POINT from machine code: the BASIC function POINT(x,y) at 02:F5D8h (vector 02:FF52h).
; POINT is a two-argument function, called like REC/POL: x on the evaluator
; stack (PUSHX), y in X (packed BCD), argument count 2 in EVALARGC (79F2h).
; It reads the dot with LCDRDPIX and returns X = 1 (dot set), 0 (dot clear)
; or -1 (off screen, negative coordinates included: no error). Cy = 1 and
; ERRCODE on error, e.g. 10h when EVALARGC is not 2.
; Here pixel (100,5) is set, then POINT is called for six points and the
; results (01 / 00 / FF) are stored at 1F00h-1F05h:
;   (100,5) set, (101,5) clear, (5,100) y off screen, (144,0) x off screen,
;   (-1,0) negative, (143,47) clear corner.
; 1F06h = ERRCODE after POINT with one argument.
; @expect pixel 100 5 1
; @expect mem 1F00 0100FFFFFF00
; @expect mem 1F06 10
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        CLRSCR
        GINIT   GM_SET
        GPSET   100, 5

        ld      hl, tests
        ld      de, 1F00h
loop:   push    de              ; result pointer
        ld      e, (hl)
        inc     hl
        ld      d, (hl)
        inc     hl
        ld      c, (hl)
        inc     hl
        ld      b, (hl)
        inc     hl
        push    hl              ; table pointer
        ex      de, hl          ; HL = x
        ld      d, b
        ld      e, c            ; DE = y
        call    point
        pop     hl
        pop     de
        ret     c               ; error: stop (the test then fails)
        ld      (de), a
        inc     de
        ld      a, e
        cp      06h
        jr      nz, loop

        ld      a, 1
        ld      (EVALARGC), a   ; POINT(x): wrong argument count
        call    fpoint
        ld      a, (ERRCODE)
        ld      (1F06h), a      ; 10h
        ret

tests:  defw    100, 5, 101, 5, 5, 100, 144, 0, -1, 0, 143, 47

; point: A = POINT(HL,DE): 1 set, 0 clear, FFh off screen. Cy = 1 on error.
; Destroys AF BC DE HL IX (POINT points IX at the popped stack slot).
point:  push    de
        ld      a, 10h
        ld      (EV_SP), a      ; empty evaluator stack
        ld      (REG_Y), hl
        call    I2F             ; X = x
        call    PUSHX           ; x onto the evaluator stack
        pop     hl
        ld      (REG_Y), hl
        call    I2F             ; X = y
        ld      a, 2
        ld      (EVALARGC), a   ; POINT checks the argument count
        call    fpoint          ; X = 1, 0 or -1 (the stack is popped)
        ret     c
        ld      a, (REG_X+2)    ; first mantissa byte: 10h or 00h
        or      a
        ret     z               ; 0
        ld      a, (REG_X+1)
        and     08h             ; sign nibble: 8 = negative
        ld      a, 1
        ret     z               ; +1
        ld      a, 0FFh         ; -1
        ret

fpoint: FSTUB   V_POINT

        include "math.inc"
