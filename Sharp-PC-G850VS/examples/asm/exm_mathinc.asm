; math.inc: the stubs that the exn_ examples do not call, and its helpers.
; Each result X is copied to 1F00h + 8*i (packed BCD, see chapter 5).
; One argument: LOADX, then the stub. Two: LOADX + PUSHX the left operand,
; LOADX the right one into X, then the stub (it pops the stack).
; FN_SUBP takes its left operand from Y instead; FN_REC also needs the
; argument count 2 in EV_ARGC; FN_VAL takes a string made with STRX.
; Angle unit DEG. The stubs keep 12 digits, not rounded to 10 as EVAL does:
; ACS 0.5 = 59.9999999996, ASN 0.5 = 30.0000000004, COS 60 = 0.500000000001.
; @expect mem 1F00 0020100000000000
; @expect mem 1F08 0010270000000000
; @expect mem 1F10 0010599999999996
; @expect mem 1F18 0010300000000004
; @expect mem 1F20 0000100000000000
; @expect mem 1F28 9990500000000001
; @expect mem 1F30 0000100000000000
; @expect mem 1F38 0000000000000000
; @expect mem 1F40 0000300000000000
; @expect mem 1F48 0000200000000000
; @expect mem 1F50 0000200000000000
; @expect mem 1F58 0008600000000000
; @expect mem 1F60 0000350000000000
; @expect mem 1F68 0010420000000000
; @expect mem 1F70 0000800000000000
; @expect mem 1F78 0010140000000000
; @expect mem 1F80 0000300000000000
; @expect mem 1F88 0008100000000000
; @expect mem 1F90 0000000000000000
; @expect mem 1F98 0008100000000000
; @expect mem 1FA0 0000700000000000
; @expect mem 1FA8 0000100000000000
; @expect mem 1FB0 0010125000000000
; @expect mem 7808 0000100000000000
; @expect mem 7800 0000173205080800
; @expect mem 79F5 10
; @expect text 0 "1.732050808"
; @expect text 1 "12.5"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        CLRSCR
        ld      a, 10h
        ld      (EV_SP), a      ; empty evaluator stack
        ld      a, (SYSFLAGS)   ; angle unit DEG (bits 4-6 = 60h)
        and     8Fh
        or      60h
        ld      (SYSFLAGS), a
        ld      hl, 1F00h
        ld      (dest), hl

        ; one argument: X = f(X)
        ld      hl, n2
        ld      ix, FN_TEN      ; 10^2
        call    un
        ld      hl, n3
        ld      ix, FN_CUB      ; 3^3
        call    un
        ld      hl, half
        ld      ix, FN_ACS      ; ACS 0.5
        call    un
        ld      hl, half
        ld      ix, FN_ASN      ; ASN 0.5
        call    un
        ld      hl, n45
        ld      ix, FN_TAN      ; TAN 45
        call    un
        ld      hl, n60
        ld      ix, FN_COS      ; COS 60
        call    un
        ld      hl, n0
        ld      ix, FN_EXP      ; EXP 0
        call    un
        ld      hl, n1
        ld      ix, FN_LN       ; LN 1
        call    un
        ld      hl, m3
        ld      ix, FN_ABS      ; ABS -3
        call    un
        ld      hl, n27
        ld      ix, FN_INT      ; INT 2.7
        call    un
        ld      hl, n6
        ld      ix, FN_RND      ; RND 6: 1..6
        call    un
        ld      hl, n5
        ld      ix, FN_NOT      ; NOT 5
        call    un

        ; two operands: X = (stack top) op X
        ld      hl, n7
        ld      de, n2
        ld      ix, FN_DIVSTK   ; 7 / 2
        call    bin
        ld      hl, n6
        ld      de, n7
        ld      ix, FN_MULSTK   ; 6 * 7
        call    bin
        ld      hl, n12
        ld      de, n10
        ld      ix, FN_AND      ; 12 AND 10
        call    bin
        ld      hl, n12
        ld      de, n10
        ld      ix, FN_OR       ; 12 OR 10
        call    bin
        ld      hl, n17
        ld      de, n5
        ld      ix, FN_IDIV     ; 17 \ 5
        call    bin
        ld      hl, n5
        ld      de, n5
        ld      ix, FN_GE       ; 5 >= 5
        call    bin
        ld      hl, n3
        ld      de, n2
        ld      ix, FN_LE       ; 3 <= 2
        call    bin
        ld      hl, n3
        ld      de, n2
        ld      ix, FN_NE       ; 3 <> 2
        call    bin

        ; X = Y - X: the left operand in Y, no stack
        ld      hl, n10
        ld      de, FP_Y
        ld      bc, 8
        ldir
        ld      hl, n3
        ld      ix, FN_SUBP     ; 10 - 3
        call    un

        ; REC(2, 60): two arguments, count 2 in EV_ARGC
        ld      a, 2
        ld      (EV_ARGC), a
        ld      hl, n2
        ld      de, n60
        ld      ix, FN_REC      ; x = 2 COS 60
        call    bin
        ld      a, 1
        ld      (EV_ARGC), a

        ; VAL "12.5": a string descriptor made with STRX
        ld      hl, txt
        ld      a, 4
        call    STRX
        ld      ix, FN_VAL
        call    callix
        call    store

        ; print one number and one string with the helpers
        ld      hl, 7800h       ; variable Z, set by REC
        call    LOADX
        ld      de, 0000h
        call    PRINTX          ; rounded to 10 digits, as PRINT does
        ld      hl, txt
        ld      a, 4
        call    STRX
        ld      de, 0100h
        jp      PRINTS          ; "12.5"

; un: X = (HL), then call the stub at IX and store X
un:     call    LOADX
        call    callix
        jr      store
; bin: push (HL), X = (DE), call the stub at IX and store X
bin:    push    de
        call    LOADX
        call    PUSHX
        pop     hl
        call    LOADX
        call    callix
store:  ld      de, (dest)
        ld      hl, FP_X
        ld      bc, 8
        ldir
        ld      (dest), de
        ret
callix: jp      (ix)

dest:   defw    0
txt:    defm    "12.5"
        defb    0           ; VAL writes 0Dh here for a moment
n0:     defb    00h, 00h, 00h, 00h, 00h, 00h, 00h, 00h
n1:     defb    00h, 00h, 10h, 00h, 00h, 00h, 00h, 00h
n2:     defb    00h, 00h, 20h, 00h, 00h, 00h, 00h, 00h
n3:     defb    00h, 00h, 30h, 00h, 00h, 00h, 00h, 00h
m3:     defb    00h, 08h, 30h, 00h, 00h, 00h, 00h, 00h
n5:     defb    00h, 00h, 50h, 00h, 00h, 00h, 00h, 00h
n6:     defb    00h, 00h, 60h, 00h, 00h, 00h, 00h, 00h
n7:     defb    00h, 00h, 70h, 00h, 00h, 00h, 00h, 00h
n10:    defb    00h, 10h, 10h, 00h, 00h, 00h, 00h, 00h
n12:    defb    00h, 10h, 12h, 00h, 00h, 00h, 00h, 00h
n17:    defb    00h, 10h, 17h, 00h, 00h, 00h, 00h, 00h
n45:    defb    00h, 10h, 45h, 00h, 00h, 00h, 00h, 00h
n60:    defb    00h, 10h, 60h, 00h, 00h, 00h, 00h, 00h
n27:    defb    00h, 00h, 27h, 00h, 00h, 00h, 00h, 00h
half:   defb    99h, 90h, 50h, 00h, 00h, 00h, 00h, 00h

        include "math.inc"
