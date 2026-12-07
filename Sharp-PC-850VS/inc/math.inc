; math.inc -- far-call stubs and print helpers for chapter 5 (numbers, strings,
; BASIC variables, expression evaluator).
;
; It contains CODE, so include it at the END of a program, after the final RET:
;                     ret
;                     include "math.inc"
; It needs g850.inc and g850mac.inc (included at the top of the program).
; Every stub is "CALL FARCALL / DEFB bank / DEFW addr" (macro FSTUB): AF BC DE HL
; pass through both ways and the caller's bank is restored. Values are packed
; 8-byte BCD. The vectors (V_xxx) and RAM names are defined in g850.inc.

; ---------------------------------------------------------------- bank 13 math
FN_CUR:     FSTUB V_CUR       ; cube root
FN_SQU:     FSTUB V_SQU       ; x^2
FN_RCP:     FSTUB V_RCP       ; 1/x
FN_TEN:     FSTUB V_TEN       ; 10^x
FN_HYP:     FSTUB V_HYP       ; sinh..atanh, token 8Ah-8Fh in FP_HYP
FN_FACT:    FSTUB V_FACT      ; x!
FN_ATN:     FSTUB V_ATN
FN_ACS:     FSTUB V_ACS
FN_ASN:     FSTUB V_ASN
FN_TAN:     FSTUB V_TAN
FN_COS:     FSTUB V_COS
FN_SIN:     FSTUB V_SIN
FN_SQR:     FSTUB V_SQR       ; square root
FN_MDF:     FSTUB V_MDF       ; round to the USING format
FN_CUB:     FSTUB V_CUB       ; x^3
FN_EXP:     FSTUB V_EXP
FN_LOG:     FSTUB V_LOG       ; log10
FN_LN:      FSTUB V_LN
FN_POWSTK:  FSTUB V_POWSTK    ; X = (stack top) ^ X, pops
FN_DIVSTK:  FSTUB V_DIVSTK    ; X = (stack top) / X, pops
FN_MULSTK:  FSTUB V_MULSTK    ; X = (stack top) * X, pops
FN_SUBP:    FSTUB V_SUBP      ; X = Y - X
FN_CALCOP:  FSTUB V_CALCOP    ; X = Y op X, op char in FP_OP

; ---------------------------------------------------------------- bank 02 functions
FN_ABS:     FSTUB V_ABS
FN_INT:     FSTUB V_INT
FN_REC:     FSTUB V_REC       ; EV_ARGC=2; results also in variables Y, Z
FN_POL:     FSTUB V_POL       ; EV_ARGC=2; results also in variables Y, Z
FN_SGN:     FSTUB V_SGN
FN_DEG:     FSTUB V_DEG
FN_RND:     FSTUB V_RND
FN_NOT:     FSTUB V_NOT
FN_AND:     FSTUB V_AND       ; X = (stack top) AND X, pops
FN_OR:      FSTUB V_OR
FN_XOR:     FSTUB V_XOR
FN_MOD:     FSTUB V_MOD       ; X = (stack top) MOD X, pops
FN_IDIV:    FSTUB V_IDIV      ; X = (stack top) \ X, pops

; ---------------------------------------------------------------- bank 02 strings
FN_ASC:     FSTUB V_ASC       ; string X -> code of first char (0 if empty)
FN_VAL:     FSTUB V_VAL       ; string X -> number (also "&H..")
FN_LEN:     FSTUB V_LEN       ; string X -> length
FN_CHR:     FSTUB V_CHR       ; number X -> 1-char string in STRBUF
FN_STR:     FSTUB V_STR       ; number X -> text in STRBUF (STR$)
FN_HEX:     FSTUB V_HEX       ; number X -> hex text in STRBUF (HEX$)
FN_LEFT:    FSTUB V_LEFT      ; LEFT$(stack top, X), EV_ARGC=2
FN_RIGHT:   FSTUB V_RIGHT     ; RIGHT$(stack top, X), EV_ARGC=2
FN_MID:     FSTUB V_MID       ; MID$(slot1, slot2, X), EV_ARGC=3
FN_CONCAT:  FSTUB V_CONCAT    ; (stack top) + X (strings must be adjacent)
FN_LT:      FSTUB V_LT        ; (stack top) <  X -> X = -1 / 0
FN_GT:      FSTUB V_GT        ; (stack top) >  X
FN_GE:      FSTUB V_GE        ; (stack top) >= X
FN_LE:      FSTUB V_LE        ; (stack top) <= X
FN_NE:      FSTUB V_NE        ; (stack top) <> X
                                ; "=" is the IOCS entry OPEQ (BB4Dh)

; ---------------------------------------------------------------- helpers
; PUSHX: push X onto the evaluator stack (as BASIC does with a left operand).
; Destroys AF BC DE HL.
PUSHX:      ld   hl, EV_SP
            ld   e, (hl)
            ld   a, e
            add  a, 8
            ld   (hl), a
            ld   d, EV_STK / 256
            ld   hl, FP_X
            ld   bc, 8
            ldir
            ret

; PRINTS: print the string whose descriptor is in X at row D, column E.
PRINTS:     ld   hl, (FP_X + 5)
            ld   a, (FP_X + 7)
            or   a
            ret  z
            ld   b, a
            jp   PUTSTR

; PRINTX: print number X (BASIC display format, via STR$) at row D, column E.
; Rounds X to 10 digits first, as the BASIC evaluator does (STR$ truncates).
; Uses STRBUF from offset 0. Destroys X and all registers (IX too).
PRINTX:     push de
            call UNPACKX
            call ROUND10
            call PACKX
            ld   hl, FMTFLAGS   ; clear the sticky exponent-format flag
            ld   a, (hl)        ; (bit 0), left set by an earlier STR$
            and  0FCh           ; of a large/small number
            ld   (hl), a
            xor  a
            ld   (STRPOS), a
            call FN_STR
            pop  de
            jr   PRINTS

; LOADX: copy the 8-byte number at HL into X. Destroys BC DE HL.
LOADX:      ld   de, FP_X
            ld   bc, 8
            ldir
            ret

; STRX: make X a string descriptor: HL = address, A = length. Keeps HL.
STRX:       ld   (FP_X + 5), hl
            ld   (FP_X + 7), a
            ld   a, STRMARK
            ld   (FP_X + 4), a
            ret
