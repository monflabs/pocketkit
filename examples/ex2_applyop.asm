; Apply a function or operator chosen by its token: 02:FF13 (APPLYOP, 02:E4FB).
; In: A = function token (80h-F3h) or operator code; X = the (right) operand;
; binary operators take the left operand from the evaluator stack (EVALSP).
; Codes: 80h+ functions via the table 02:E5DC (string functions need a string);
; 2Bh + (also string concat), 2Dh -, 2Ah *, 2Fh /, 5Eh ^, 5Ch \, C6h MOD,
; A1h AND, A2h OR, A5h XOR, 3Ch <, 3Dh =, 3Eh >, 61h >=, 62h <=, 63h <>;
; 64h unary +, 65h unary -. 7F0Ah = the token. Out: X, Cy + ERRCODE.
; Here: SQR 16 = 4; 10 - 3 = 7; 2 ^ 10 = 1024; 5 < 3 = 0; unary - 3 = -3;
; + with an empty stack -> 10h; LEN (D2h) of a number -> 90h.
; @expect mem 1F00 0000400000000000 0000700000000000 0030102400000000
; @expect mem 1F18 0000000000000000 0008300000000000
; @expect mem 1F28 10 90
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      hl, n16
        ld      a, 94h          ; SQR
        call    op1
        ld      de, 1F00h
        call    putx
        ld      hl, n10
        ld      de, n3
        ld      a, '-'
        call    op2
        ld      de, 1F08h
        call    putx
        ld      hl, n2
        ld      de, n10
        ld      a, '^'
        call    op2
        ld      de, 1F10h
        call    putx
        ld      hl, n5
        ld      de, n3
        ld      a, '<'
        call    op2
        ld      de, 1F18h
        call    putx
        ld      hl, n3
        ld      a, 65h          ; unary minus
        call    op1
        ld      de, 1F20h
        call    putx
        ld      hl, n3
        ld      a, '+'          ; nothing on the stack
        call    op1
        ld      a, (ERRCODE)
        ld      (1F28h), a
        ld      hl, n3
        ld      a, 0D2h         ; LEN needs a string
        call    op1
        ld      a, (ERRCODE)
        ld      (1F29h), a
        ret

; op1: X = (HL), stack empty, apply A.  op2: stack = (HL), X = (DE), apply A.
op1:    push    af
        ld      a, 10h
        ld      (EVALSP), a
        jr      setx
op2:    push    af
        push    de
        ld      de, EVALSTK + 10h
        ld      bc, 8
        ldir
        ld      a, 18h
        ld      (EVALSP), a
        pop     hl
setx:   ld      de, REG_X
        ld      bc, 8
        ldir
        pop     af
        FAR     V_APPLYOP
        ret
putx:   ld      hl, REG_X
        ld      bc, 8
        ldir
        ret

n16:    defb    00h, 10h, 16h, 0, 0, 0, 0, 0
n10:    defb    00h, 10h, 10h, 0, 0, 0, 0, 0
n5:     defb    00h, 00h, 50h, 0, 0, 0, 0, 0
n3:     defb    00h, 00h, 30h, 0, 0, 0, 0, 0
n2:     defb    00h, 00h, 20h, 0, 0, 0, 0, 0
