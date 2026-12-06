; Keyboard macros: WAITCHAR, WAITKEYCODE + WAITRELEASE, INPUTLINE, INPUTNUM.
; Keys: BASIC (ignored by WAITCHAR), A; S; then the line "HI" + RETURN;
; then "2*3+1" + RETURN; then "2*" + RETURN (syntax error); then BREAK.
; The typed text replaces the '>' prompt; the '_' cursor stays after RETURN.
; @keys 19 09 0A 0E 31 28 2D 37 2E 27 2C 28 2D 37 28 100
; @expect mem 1F00 410A 0002 00 07 01 10 01
; @expect text 0 "A 0A"
; @expect text 1 "HI_"
; @expect text 2 "2*3+1_"
; @expect text 3 "7"
; @expect text 4 "2*_"
; @expect text 5 ">"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        CLRSCR
        WAITCHAR                ; BASIC is ignored, A -> 'A' (CAPS is on after boot)
        ld      (1F00h), a
        PUTCAT  0, 0, a
        WAITKEYCODE             ; S -> key code 0Ah
        ld      (1F01h), a
        PRINTHEX8 0, 2
        WAITRELEASE

        INPUTLINE 1             ; "HI" -> INBUF, B = 2
        ld      a, 0
        adc     a, 0
        ld      (1F02h), a      ; Cy = 0
        ld      a, b
        ld      (1F03h), a      ; length 2

        INPUTNUM 2              ; "2*3+1" -> X = 7
        ld      a, 0
        adc     a, 0
        ld      (1F04h), a      ; Cy = 0
        STX     1F10h           ; FTOUINT changes X: keep a copy
        call    FTOUINT
        ld      a, e
        ld      (1F05h), a      ; 7
        LDX     1F10h
        PRINTNUM 3, 0

        INPUTNUM 4              ; "2*" -> syntax error
        ld      a, 0
        adc     a, 0
        ld      (1F06h), a      ; Cy = 1
        ld      a, (ERRCODE)
        ld      (1F07h), a      ; 10h

        INPUTLINE 5             ; BREAK -> Cy = 1
        ld      a, 0
        adc     a, 0
        ld      (1F08h), a
        ret
