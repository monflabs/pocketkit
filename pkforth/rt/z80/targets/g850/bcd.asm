;! provides: rt_b_lit rt_b_dup rt_b_drop rt_b_swap rt_b_over rt_b_add rt_b_sub rt_b_mul rt_b_div rt_b_pow rt_b_mod rt_b_negate rt_b_abs rt_b_int rt_b_sgn rt_b_pi rt_b_eq rt_b_ne rt_b_lt rt_b_gt rt_b_le rt_b_ge rt_b_zeq rt_b_zlt rt_b_froms rt_b_tos rt_b_fetch rt_b_store rt_b_fstore rt_b_depth rt_b_sfetch rt_b_sstore rt_b_fn rt_b_done rt_b_round rt_b_ix rt_b_err rt_b_mismatch
;! needs: rt_throw rt_bp
; BASIC's numbers: 10-digit BCD, 8 bytes, computed by the ROM of the PC-G850VS (kit chapter 5).
; They are the floats of --float bcd, on the float stack (the B-stack below), apart from the data
; stack: rt_bp is the address of the top number,
; and the stack grows up (the start code sets rt_bp when the program uses it, src/z80/z80_gen.c).
; The ROM's work registers X (7F10h) and Y (7F18h) are only used inside one routine.
; The operators go through APPLYOP, BASIC's own "apply" step, so that every result is BASIC's,
; with the 12 digits BASIC keeps between operations; as BASIC, a comparison rounds both numbers
; to 10 digits, and a variable gets the number rounded to 10 digits.
; Sharp-PC-G850VS/forth/bfuzz.py checks the results against BASIC's EVAL.
; Machine-word convention (src/ir/prims.h): arguments in BC, DE, HL (top last), results in
; HL or DE, HL; IX kept. ROM errors throw: 20h -43, 21h -42, 22h -46, 33h -11, others -(1000+e).

FARCALL equ     0BB6Bh                  ; far call stub: call FARCALL / defb bank / defw address;
                                        ; it returns to the caller of the stub
REG_X   equ     7F10h
ERRCODE equ     7F34h                   ; the ROM's error code after Cy = 1
EVALSTK equ     7A00h                   ; the evaluator stack: the left operands
EVALSP  equ     79F5h                   ; its offset (10h = empty)
UNPACKX equ     818Ah
PACKX   equ     81ACh
ROUND10 equ     81BBh                   ; round the unpacked X to 10 digits
FINT    equ     0BEC5h                  ; INT of X
FTOSINT equ     0BBB6h                  ; X -> HL, -32768..32767
V_APPLYOP equ   02FF13h                 ; X = (evaluator stack) op X, op = A (2Bh + ...)
V_SGN   equ     02D674h

; ---- the stack

; (B#) ( addr -- ) B: ( -- r ): push the 8 bytes at HL (a literal, F@)
rt_b_lit:
        ld      de, (rt_bp)
        ex      de, hl
        ld      bc, 8
        add     hl, bc
        ld      (rt_bp), hl
        ex      de, hl
        ldir
        ret

rt_b_dup:
        ld      hl, (rt_bp)
        jr      rt_b_lit
rt_b_over:
        ld      hl, (rt_bp)
        ld      de, -8
        add     hl, de
        jr      rt_b_lit

rt_b_drop:
        ld      hl, (rt_bp)
        ld      de, -8
        add     hl, de
        ld      (rt_bp), hl
        ret

rt_b_swap:
        ld      hl, (rt_bp)
        ld      de, -8
        add     hl, de                  ; HL = second
        ld      de, (rt_bp)             ; DE = top
        ld      b, 8
rt_b_swap1:
        ld      c, (hl)
        ld      a, (de)
        ld      (hl), a
        ld      a, c
        ld      (de), a
        inc     hl
        inc     de
        djnz    rt_b_swap1
        ret

rt_b_pi:                                ; BASIC's PI, with its 12 digits
        ld      hl, rt_b_pival
        jr      rt_b_lit
rt_b_pival:
        defb    00h, 00h, 31h, 41h, 59h, 26h, 53h, 59h

; ---- calling the ROM

; X = the top number
rt_b_tox:
        ld      hl, (rt_bp)
        ld      de, REG_X
        ld      bc, 8
        ldir
        ret

; the ROM routine has run: throw on Cy, else the top number = X. Keeps IX (saved in rt_b_ix).
rt_b_done:
        ld      ix, (rt_b_ix)
        jr      c, rt_b_err
rt_b_setx:
        ld      hl, REG_X
        ld      de, (rt_bp)
        ld      bc, 8
        ldir
        ret

rt_b_err:
        ld      a, (ERRCODE)
        ld      hl, -43
        cp      20h                     ; overflow
        jp      z, rt_throw
        inc     hl
        cp      21h                     ; division by zero: -42
        jp      z, rt_throw
        ld      hl, -46
        cp      22h                     ; illegal argument
        jp      z, rt_throw
        ld      hl, -11
        cp      33h                     ; out of range
        jp      z, rt_throw
        ld      e, a
        ld      d, 0
        ld      hl, -1000
        or      a
        sbc     hl, de
        jp      rt_throw

; one-number function: A = bank, HL = address of the ROM routine; top = f(top)
rt_b_fn:
        ld      (rt_b_stub + 3), a
        ld      (rt_b_stub + 4), hl
        ld      (rt_b_ix), ix
        call    rt_b_tox
        call    rt_b_stub
        jp      rt_b_done
rt_b_stub:                              ; FARCALL returns to the caller of this stub
        call    FARCALL                 ; bank and address written by rt_b_fn
        defb    0
        defw    0
rt_b_ix:
        defw    0

; + - * / ^ MOD: the second number is the left operand, on the evaluator stack, the top
; number the right one, in X; then X = left op X by APPLYOP, with the operator code in A
rt_b_add:
        ld      a, 2Bh                  ; +
        jr      rt_b_op
rt_b_sub:
        ld      a, 2Dh                  ; -
        jr      rt_b_op
rt_b_mul:
        ld      a, 2Ah                  ; *
        jr      rt_b_op
rt_b_div:
        ld      a, 2Fh                  ; /
        jr      rt_b_op
rt_b_pow:
        ld      a, 5Eh                  ; ^
        jr      rt_b_op
rt_b_mod:
        ld      a, 0C6h                 ; MOD
rt_b_op:
        ld      (rt_b_opc), a
        ld      (rt_b_ix), ix
        ld      hl, (rt_bp)
        ld      de, REG_X
        ld      bc, 8
        ldir                            ; X = top; HL = top + 8
        ld      de, -16
        add     hl, de
        ld      (rt_bp), hl             ; the second is the top now, and gets the result
        ld      de, EVALSTK + 10h
        ld      c, 8
        ldir                            ; the first slot of the evaluator stack = second
        ld      a, 18h
        ld      (EVALSP), a
        ld      a, (rt_b_opc)
        call    rt_b_far_apply
        jp      rt_b_done
rt_b_far_apply:                         ; a far call returns to the caller of its stub
        call    FARCALL
        defb    V_APPLYOP >> 16
        defw    V_APPLYOP & 0FFFFh
rt_b_opc:
        defb    0

rt_b_int:
        ld      (rt_b_ix), ix
        call    rt_b_tox
        call    FINT
        jp      rt_b_done

rt_b_sgn:
        ld      a, V_SGN >> 16
        ld      hl, V_SGN & 0FFFFh
        jp      rt_b_fn

; BNEGATE BABS: the sign is bit 3 of byte 1; zero stays positive
rt_b_negate:
        ld      hl, (rt_bp)
        inc     hl
        inc     hl
        ld      a, (hl)                 ; the first digits: 0 only for zero
        or      a
        ret     z
        dec     hl
        ld      a, (hl)
        xor     08h
        ld      (hl), a
        ret
rt_b_abs:
        ld      hl, (rt_bp)
        inc     hl
        res     3, (hl)
        ret

; ---- comparisons

; round the number at HL to 10 digits, in place, if its last two digits are not 0
rt_b_round:
        push    hl
        ld      de, 7
        add     hl, de
        ld      a, (hl)
        pop     hl
        or      a
        ret     z
        push    hl
        ld      de, REG_X
        ld      bc, 8
        ldir
        ld      (rt_b_ix), ix
        call    UNPACKX
        call    ROUND10
        call    PACKX
        ld      ix, (rt_b_ix)
        pop     de
        ld      hl, REG_X
        ld      bc, 8
        ldir
        ret

; compare the second number a with the top b, as BASIC (rounded to 10 digits), and drop both:
; A = 0 (a = b), 1 (a > b) or FFh (a < b)
rt_b_cmp:
        ld      hl, (rt_bp)
        ld      de, -16
        add     hl, de
        ld      (rt_bp), hl
        ld      de, 8
        add     hl, de                  ; a
        push    hl
        call    rt_b_round
        pop     hl
        push    hl
        ld      de, 8
        add     hl, de                  ; b
        push    hl
        call    rt_b_round
        pop     de                      ; DE = b
        pop     hl                      ; HL = a
        call    rt_b_class
        ld      c, a                    ; C = class of a: 0 zero, 1 positive, FFh negative
        ex      de, hl
        call    rt_b_class              ; A = class of b
        ex      de, hl
        cp      c
        jr      z, rt_b_cmp1
        ; different classes: their order is the order of the numbers (FFh < 0 < 1, signed)
        sub     c                       ; b - a, in -2..2
        jp      m, rt_b_one             ; b < a
        ld      a, 0FFh
        ret
rt_b_one:
        ld      a, 1
        ret
rt_b_cmp1:
        or      a
        ret     z                       ; both zero
        ld      b, a                    ; the sign of both
        ; the magnitudes: byte 0 + 80h (exponent, negative ones stored as 1000 + e),
        ; the high nibble of byte 1, then bytes 2 to 6
        ld      a, (de)
        add     a, 80h
        ld      c, a
        ld      a, (hl)
        add     a, 80h
        cp      c
        jr      nz, rt_b_cmp2
        inc     hl
        inc     de
        ld      a, (de)
        and     0F0h
        ld      c, a
        ld      a, (hl)
        and     0F0h
        cp      c
        jr      nz, rt_b_cmp2
        ld      c, 5
rt_b_cmp3:
        inc     hl
        inc     de
        ld      a, (de)
        cp      (hl)
        jr      nz, rt_b_cmp4
        dec     c
        jr      nz, rt_b_cmp3
        xor     a
        ret
rt_b_cmp4:                              ; "ld a,(de) / cp (hl)": Cy = |b| < |a|
        ld      a, 1
        jr      c, rt_b_cmp5
        ld      a, 0FFh
        jr      rt_b_cmp5
rt_b_cmp2:                              ; A = key of a, C = key of b: Cy = a < b
        ld      a, 0FFh
        jr      c, rt_b_cmp5
        ld      a, 1
rt_b_cmp5:                              ; A = order of |a| and |b|; negative numbers reverse it
        bit     7, b
        ret     z
        neg
        ret

; A = 0 if the number at HL is zero, 1 if positive, FFh if negative; keeps HL, DE
rt_b_class:
        inc     hl
        inc     hl
        ld      a, (hl)
        dec     hl
        dec     hl
        or      a
        ret     z
        inc     hl
        bit     3, (hl)
        dec     hl
        ld      a, 1
        ret     z
        ld      a, 0FFh
        ret

rt_b_eq:
        call    rt_b_cmp
        or      a
        jr      z, rt_b_true
rt_b_false:
        ld      hl, 0
        ret
rt_b_true:
        ld      hl, -1
        ret
rt_b_ne:
        call    rt_b_cmp
        or      a
        jr      nz, rt_b_true
        jr      rt_b_false
rt_b_lt:
        call    rt_b_cmp
        inc     a
        jr      z, rt_b_true
        jr      rt_b_false
rt_b_ge:
        call    rt_b_cmp
        inc     a
        jr      nz, rt_b_true
        jr      rt_b_false
rt_b_gt:
        call    rt_b_cmp
        dec     a
        jr      z, rt_b_true
        jr      rt_b_false
rt_b_le:
        call    rt_b_cmp
        dec     a
        jr      nz, rt_b_true
        jr      rt_b_false

; B0= B0<: rounding never changes whether a number is zero or negative
rt_b_zeq:
        call    rt_b_zclass
        or      a
        jr      z, rt_b_true
        jr      rt_b_false
rt_b_zlt:
        call    rt_b_zclass
        inc     a
        jr      z, rt_b_true
        jr      rt_b_false
rt_b_zclass:
        ld      hl, (rt_bp)
        call    rt_b_class
        ld      de, -8
        add     hl, de
        ld      (rt_bp), hl
        ret

; ---- integers

; S>B ( n -- ) B: ( -- r ): HL = n, converted without the ROM
rt_b_froms:
        ld      (rt_b_ix), ix
        ld      de, (rt_bp)
        push    hl
        ld      hl, 8
        add     hl, de
        ld      (rt_bp), hl
        ld      d, h
        ld      e, l                    ; DE = the new top
        xor     a
        ld      b, 8
rt_b_froms0:
        ld      (hl), a
        inc     hl
        djnz    rt_b_froms0
        pop     hl
        ld      a, h
        or      l
        ret     z                       ; 0: all zero bytes
        ld      c, 0                    ; C = the sign nibble
        bit     7, h
        jr      z, rt_b_froms1
        ld      c, 08h
        xor     a                       ; HL = -HL (32768 stays 8000h, read as unsigned)
        sub     l
        ld      l, a
        sbc     a, a
        sub     h
        ld      h, a
rt_b_froms1:
        push    de                      ; the number
        push    bc
        ; the five decimal digits, most significant first, into rt_b_dig
        ld      ix, rt_b_dig
        ld      de, 10000
        call    rt_b_digit
        ld      de, 1000
        call    rt_b_digit
        ld      de, 100
        call    rt_b_digit
        ld      de, 10
        call    rt_b_digit
        ld      (ix + 0), l
        ld      ix, (rt_b_ix)
        ; skip the leading zeros: B = exponent (4 down to 0)
        ld      hl, rt_b_dig
        ld      b, 4
rt_b_froms2:
        ld      a, (hl)
        or      a
        jr      nz, rt_b_froms3
        inc     hl
        dec     b
        jr      rt_b_froms2
rt_b_froms3:
        pop     de                      ; E = sign nibble
        ld      a, b
        rlca
        rlca
        rlca
        rlca
        or      e
        pop     de                      ; DE = the number
        inc     de
        ld      (de), a                 ; byte 1: exponent units, sign
        inc     de                      ; the mantissa: B + 1 digits from HL, two per byte
        inc     b
rt_b_froms4:
        ld      a, (hl)
        inc     hl
        rlca
        rlca
        rlca
        rlca
        ld      (de), a
        dec     b
        ret     z
        ld      a, (hl)
        inc     hl
        ex      de, hl
        or      (hl)
        ld      (hl), a
        ex      de, hl
        inc     de
        djnz    rt_b_froms4
        ret
rt_b_digit:                             ; (IX) = HL / DE, HL = HL mod DE, IX + 1
        xor     a
rt_b_digit1:
        or      a
        sbc     hl, de
        jr      c, rt_b_digit2
        inc     a
        jr      rt_b_digit1
rt_b_digit2:
        add     hl, de
        ld      (ix + 0), a
        inc     ix
        ret
rt_b_dig:
        defs    5

; (B>S), F>S of --float bcd ( -- n ) B: ( r -- ): truncated toward zero, -32768..65535 (32768 and
; above as their unsigned cell), else THROW -11
rt_b_tos:
        call    rt_b_tos1
        ret     nc
        ld      a, (ERRCODE)
        cp      33h                     ; out of range: 32768 to 65535 give INT(r) - 65536, as
        jr      nz, rt_b_err1           ; F>S does with --float f32 (the unsigned cells)
        ld      hl, (rt_bp)
        ld      de, 8
        add     hl, de
        ld      (rt_bp), hl             ; r again
        call    rt_b_int
        ld      hl, rt_b_65536
        call    rt_b_lit
        call    rt_b_sub
        call    rt_b_tos1
        jr      c, rt_b_err1            ; below -32768, or 98304 and above
        bit     7, h
        ret     nz                      ; 32768 to 65535
        ld      a, 33h                  ; 65536 to 98303
        ld      (ERRCODE), a
rt_b_err1:
        jp      rt_b_err
rt_b_tos1:                              ; HL = r, dropped; Cy = 1 if the ROM failed
        ld      (rt_b_ix), ix
        call    rt_b_tox
        ld      hl, (rt_bp)
        ld      de, -8
        add     hl, de
        ld      (rt_bp), hl
        call    FTOSINT
        ld      ix, (rt_b_ix)
        ret
rt_b_65536:
        defb    00h, 40h, 65h, 53h, 60h, 00h, 00h, 00h

; ---- BASIC's fixed variables A-Z and A$-Z$ (8 bytes each)

; (B@) ( addr -- ) B: ( -- r ): THROW -1144 (type mismatch, error 90h) if it holds a string
rt_b_fetch:
        ld      a, (hl)
        cp      0F5h
        jp      nz, rt_b_lit
rt_b_mismatch:
        ld      hl, -1144
        jp      rt_throw

; (BDEPTH) ( -- n ): FDEPTH of --float bcd, from rt_b0, the empty stack's rt_bp (z80_gen.c)
rt_b_depth:
        ld      hl, (rt_bp)
        ld      de, (rt_b0)
        or      a
        sbc     hl, de
        srl     h
        rr      l
        srl     h
        rr      l
        srl     h
        rr      l
        ret

; (BF!) ( addr -- ) B: ( r -- ): F! of --float bcd, the 8 bytes as they are
rt_b_fstore:
        push    hl
        ld      hl, (rt_bp)
        push    hl
        call    rt_b_drop
        pop     hl
        pop     de
        ld      bc, 8
        ldir
        ret

; (B!) ( addr -- ) B: ( r -- ): the number rounded to 10 digits, as BASIC stores it
rt_b_store:
        push    hl
        ld      hl, (rt_bp)
        push    hl
        call    rt_b_round
        call    rt_b_drop
        pop     hl                      ; the number
        pop     de                      ; the variable
        ld      bc, 8
        ldir
        ret

; (B$@) ( addr -- c-addr u ): the text of A$-Z$ (F5h then up to 7 characters, 00h after);
; an empty variable (all 0) is the empty string; a number is THROW -1144
rt_b_sfetch:
        ld      a, (hl)
        inc     hl
        ld      d, h
        ld      e, l                    ; DE = c-addr
        cp      0F5h
        jr      z, rt_b_sfetch1
        or      a
        jr      nz, rt_b_mismatch
        ld      b, 7                    ; 0: empty only if the 7 other bytes are 0 too
rt_b_sfetch0:
        or      (hl)
        inc     hl
        djnz    rt_b_sfetch0
        or      a
        jr      nz, rt_b_mismatch
        ld      hl, 0
        ret
rt_b_sfetch1:
        ld      bc, 7 * 256             ; B = 7, C = length
rt_b_sfetch2:
        ld      a, (hl)
        or      a
        jr      z, rt_b_sfetch3
        inc     hl
        inc     c
        djnz    rt_b_sfetch2
rt_b_sfetch3:
        ld      h, 0
        ld      l, c
        ret

; (B$!) ( c-addr u addr -- ): F5h, then the first 7 characters at most, then 00h
rt_b_sstore:
        ld      (hl), 0F5h
        inc     hl
        ld      a, d
        or      a
        ld      a, e
        jr      z, rt_b_sstore1
        ld      a, 7
rt_b_sstore1:
        cp      8
        jr      c, rt_b_sstore2
        ld      a, 7
rt_b_sstore2:                           ; A = characters to copy, BC = c-addr, HL = destination
        ld      d, a
        ld      e, 7
rt_b_sstore3:
        ld      a, d
        or      a
        jr      z, rt_b_sstore4
        ld      a, (bc)
        inc     bc
        dec     d
        jr      rt_b_sstore5
rt_b_sstore4:
        xor     a
rt_b_sstore5:
        ld      (hl), a
        inc     hl
        dec     e
        jr      nz, rt_b_sstore3
        ret
