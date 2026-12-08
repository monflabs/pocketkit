; Read arguments after BASIC CALL: CALL 259,(x,y) with GET2INT (BC3Ah).
; The BASIC CALL handler (00:9555h) evaluates the address, saves the text
; pointer in 79B5h/79B6h (IX = the last character of the address, so
; (IX+1) is the next character), jumps to the routine and reloads IX from
; 79B5h when it returns. A routine can therefore parse more text after the
; address and store the new pointer in 79B5h: BASIC continues from there.
; GET2INT: IX = byte before "(" -> HL = first, DE = second argument, both
; full expressions converted to SIGNED 16-bit (FTOSINT BBB6h: X -> integer,
; -32768..32767). IX is left on the ")". Cy=1 and 7F34h on error.
; The test feeds the CALL handler the text "259,(-5,A*2)" with A = 7, the
; same text BASIC would hand it after the CALL keyword.
; Then FTOSINT alone: -1234.7 -> FB2Eh; 40000 -> Cy=1, error 33h.
; @setup w 78C8 0000700000000000
; @expect mem 1F00 FBFF 0E00 0D7D 2EFB 33
; @expect text 0 "X=-5 Y=14"
        include "g850.inc"
        include "g850mac.inc"
CALLHND equ     9555h           ; bank-0 CALL statement handler (internal address)

        org     0100h
        jp      main

; ---- the routine BASIC calls: CALL 259,(x,y)   (259 = 0103h)
handler:
        ld      a, (ix+1)
        cp      ','
        ret     nz              ; no arguments: BASIC goes on (error 10h there)
        inc     ix              ; IX on ',' = the byte before '('
        call    GET2INT         ; HL = x, DE = y
        ret     c               ; (BASIC CALL clears Cy: errors cannot be passed back)
        ld      (1F00h), hl
        ld      (1F02h), de
        ld      (CALLIX), ix    ; BASIC continues after the ')'
        ret

; ---- test driver: run the CALL handler on "259,(-5,A*2)"
main:
        CLRSCR
        ld      hl, text
        ld      de, TOKBUF + 2
        ld      bc, textlen
        ldir
        ld      ix, TOKBUF + 1  ; as after the CALL token (FEh xx)
        call    CALLHND
        ld      (1F04h), ix     ; IX after the CALL = the ")" (7D0Dh)

        PRINTAT 0, 0, "X="
        ld      hl, (1F00h)
        PRINTINT 0, 2
        PRINTAT 0, 5, "Y="
        ld      hl, (1F02h)
        PRINTINT 0, 7

        LDX     m1234           ; FTOSINT on its own: X -> signed integer
        call    FTOSINT
        ld      (1F06h), hl     ; FB2Eh = -1234
        LDX     n40000
        call    FTOSINT         ; out of range
        ld      a, (ERRCODE)
        ld      (1F08h), a      ; 33h
        ret

text:   defm    "259,(-5,A*2)"
        defb    0Dh
textlen equ     $ - text
m1234:  defb    00h, 38h, 12h, 34h, 70h, 00h, 00h, 00h  ; -1234.7
n40000: defb    00h, 40h, 40h, 00h, 00h, 00h, 00h, 00h  ; 40000
