; Two-operand functions that take their LEFT operand from the evaluator
; stack: ^ (FN_POWSTK), MOD, \ , AND/OR/XOR, and POL/REC.
; The stack is at 7A00h; 79F5h is the index of the next free slot (10h when
; empty). PUSHX (math.inc) copies X to the slot and adds 8; the function pops
; it. Here: 2^10, -17 MOD 5, 12 XOR 10, and POL(8,6) which also needs the
; argument count 2 in 79F2h and returns r in X and in variable Y, theta in Z.
; @expect text 0 "2^10=1024"
; @expect text 1 "-17 MOD 5=-2"
; @expect text 2 "12 XOR 10=6"
; @expect text 3 "POL(8,6)=10"
; @expect mem 79F5 10
; @expect mem 7808 0010100000000000
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0
        call    RPTCHR
        ld      a, 10h
        ld      (EV_SP), a      ; empty evaluator stack

        ld      hl, n2
        ld      de, n10
        ld      ix, FN_POWSTK
        ld      bc, 0005h       ; row 0, column 5
        call    binop
        ld      hl, t1
        ld      de, 0000h
        ld      b, 5
        call    PUTSTR

        ld      hl, m17
        ld      de, n5
        ld      ix, FN_MOD
        ld      bc, 010Ah
        call    binop
        ld      hl, t2
        ld      de, 0100h
        ld      b, 10
        call    PUTSTR

        ld      hl, n12
        ld      de, n10
        ld      ix, FN_XOR
        ld      bc, 020Ah
        call    binop
        ld      hl, t3
        ld      de, 0200h
        ld      b, 10
        call    PUTSTR

        ld      a, 2
        ld      (EV_ARGC), a    ; POL/REC check the argument count
        ld      hl, n8
        ld      de, n6
        ld      ix, FN_POL
        ld      bc, 0309h
        call    binop
        ld      hl, t4
        ld      de, 0300h
        ld      b, 9
        jp      PUTSTR

; binop: X = (HL) op (DE) with the stub at IX; print X at row B, column C
binop:  push    bc
        push    de
        ld      de, FP_X
        ld      bc, 8
        ldir
        call    PUSHX           ; left operand onto the stack
        pop     hl
        ld      de, FP_X
        ld      bc, 8
        ldir                    ; right operand in X
        call    callix
        pop     de              ; D = row, E = column
        ret     c
        jp      PRINTX
callix: jp      (ix)


n2:     defb    00h, 00h, 20h, 00h, 00h, 00h, 00h, 00h
n10:    defb    00h, 10h, 10h, 00h, 00h, 00h, 00h, 00h
m17:    defb    00h, 18h, 17h, 00h, 00h, 00h, 00h, 00h
n5:     defb    00h, 00h, 50h, 00h, 00h, 00h, 00h, 00h
n12:    defb    00h, 10h, 12h, 00h, 00h, 00h, 00h, 00h
n8:     defb    00h, 00h, 80h, 00h, 00h, 00h, 00h, 00h
n6:     defb    00h, 00h, 60h, 00h, 00h, 00h, 00h, 00h
t1:     defm    "2^10="
t2:     defm    "-17 MOD 5="
t3:     defm    "12 XOR 10="
t4:     defm    "POL(8,6)="

        include "math.inc"
