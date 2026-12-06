; String concatenation and comparison.
; "+" (FN_CONCAT, 02:C000h) does not copy anything: it only adds the lengths,
; so the right string must start right after the left one (BASIC copies every
; string operand into 7E00h one after the other). With numbers it adds.
; Relational operators take the left operand from the evaluator stack and the
; right one in X; the result in X is -1 (true) or 0 (false). Strings are
; compared byte by byte; mixing a string and a number gives error 90.
; "=" is the IOCS entry OPEQ (BB4Dh); <, >, <=, >=, <> are in math.inc.
; @expect text 0 "GOOD MORNING"
; @expect text 1 "ABC=ABC  -1"
; @expect text 2 "ABC<ABD  -1"
; @expect text 3 "3>5      0"
; @expect mem 79F5 10
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0
        call    RPTCHR
        ld      a, 10h
        ld      (EV_SP), a

        ld      hl, s1          ; "GOOD " then "MORNING", adjacent in 7E00h
        ld      de, STRBUF
        ld      bc, 12
        ldir
        ld      a, 12
        ld      (STRPOS), a
        ld      hl, STRBUF
        ld      a, 5
        call    STRX
        call    PUSHX           ; left: "GOOD "
        ld      hl, STRBUF + 5
        ld      a, 7
        call    STRX            ; right: "MORNING"
        call    FN_CONCAT       ; X = (7E00h, 12)
        ld      de, 0000h
        call    PRINTS

        ld      hl, sabc         ; "ABC" = "ABC"
        ld      a, 3
        call    STRX
        call    PUSHX
        ld      hl, sabc2
        ld      a, 3
        call    STRX
        call    OPEQ
        ld      hl, t1
        ld      d, 1
        call    show

        ld      hl, sabc         ; "ABC" < "ABD"
        ld      a, 3
        call    STRX
        call    PUSHX
        ld      hl, sabd
        ld      a, 3
        call    STRX
        call    FN_LT
        ld      hl, t2
        ld      d, 2
        call    show

        ld      hl, n3          ; 3 > 5 (numbers)
        call    LOADX
        call    PUSHX
        ld      hl, n5
        call    LOADX
        call    FN_GT
        ld      hl, t3
        ld      d, 3
        jp      show

; show: label (9 chars) at HL on row D, then the number X
show:   push    de
        ld      e, 0
        push    de
        push    hl
        ld      hl, FP_X        ; keep X while printing the label
        ld      de, save
        ld      bc, 8
        ldir
        pop     hl
        pop     de
        ld      b, 9
        call    PUTSTR
        ld      hl, save
        call    LOADX
        pop     de
        ld      e, 9
        jp      PRINTX

save:   defs    8
s1:     defm    "GOOD MORNING"
sabc:    defm    "ABC"
sabc2:   defm    "ABC"
sabd:    defm    "ABD"
t1:     defm    "ABC=ABC  "
t2:     defm    "ABC<ABD  "
t3:     defm    "3>5      "
n3:     defb    00h, 00h, 30h, 00h, 00h, 00h, 00h, 00h
n5:     defb    00h, 00h, 50h, 00h, 00h, 00h, 00h, 00h

        include "math.inc"
