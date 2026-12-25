;! provides: rt_b_dot rt_b_tostr rt_b_val rt_b_hexs rt_b_dmss
;! needs: rt_b_fn rt_type rt_emit rt_throw
; BASIC's numbers as text (bcd.asm): STR$ and VAL of the ROM's bank 02h.

STRPOS  equ     79F7h                   ; next free byte of the string buffer, 7E00h + (79F7h)
FMTFLAGS equ    79DFh                   ; bit 0: STR$ chose the exponent form (sticky)
V_STR   equ     02F4BCh
V_VAL   equ     02F35Dh
EVALARGC equ    79F2h                   ; the number of arguments, for APPLYOP

; (B>STR) ( -- c-addr u ) B: ( r -- ): the text BASIC prints, in its string buffer at 7E00h
; (valid until the next (B>STR), (B.) or (STR>B); STR$ copies it, lib/float/bcd.fs)
rt_b_tostr:
        ld      (rt_b_ix), ix
        ld      hl, (rt_bp)
        ld      de, REG_X
        ld      bc, 8
        ldir
        ld      hl, (rt_bp)
        ld      de, -8
        add     hl, de
        ld      (rt_bp), hl
        call    UNPACKX                 ; rounded to 10 digits, as BASIC prints it
        call    ROUND10
        call    PACKX
        ld      hl, FMTFLAGS
        ld      a, (hl)
        and     0FCh
        ld      (hl), a
        xor     a
        ld      (STRPOS), a
        call    rt_b_far_str
        ld      ix, (rt_b_ix)
        jp      c, rt_b_done            ; Cy: rt_b_done throws
        ld      de, (REG_X + 5)
        ld      a, (REG_X + 7)
        ld      l, a
        ld      h, 0
        ret

; B. B: ( r -- ): print it as BASIC does, then a space
rt_b_dot:
        call    rt_b_tostr
        ld      b, h
        ld      c, l
        call    rt_type
        ld      a, ' '
        jp      rt_emit

; (STR>B), VAL ( c-addr u -- ) B: ( -- r ): BASIC's VAL ("12.5" 12.5, "&H1F" 31, "AB" 0)
rt_b_val:
        ld      a, h
        or      a
        jr      z, rt_b_val1
        ld      hl, -24                 ; longer than 255 characters
        jp      rt_throw
rt_b_val1:
        ld      (REG_X + 5), de
        ld      a, l
        ld      (REG_X + 7), a
        ld      a, 0D0h
        ld      (REG_X + 4), a
        ld      (rt_b_ix), ix
        call    rt_b_far_val
        ld      ix, (rt_b_ix)
        jp      c, rt_b_done
        ld      hl, REG_X
        jp      rt_b_lit

; HEX$ DMS$ ( -- c-addr u ) B: ( r -- ): BASIC's HEX$ and DMS$, through APPLYOP with their
; tokens; the text is in BASIC's string buffer, as for (B>STR)
rt_b_hexs:
        ld      a, 0F2h                 ; TK_HEX
        jr      rt_b_strfn
rt_b_dmss:
        ld      a, 0F3h                 ; TK_DMSS
rt_b_strfn:
        ld      (rt_b_tok), a
        ld      (rt_b_ix), ix
        ld      hl, (rt_bp)
        ld      de, REG_X
        ld      bc, 8
        ldir
        ld      hl, (rt_bp)
        ld      de, -8
        add     hl, de
        ld      (rt_bp), hl
        ld      a, 10h                  ; an empty evaluator stack and string buffer
        ld      (EVALSP), a
        xor     a
        ld      (STRPOS), a
        inc     a
        ld      (EVALARGC), a           ; one argument
        ld      a, (rt_b_tok)
        ld      (REG_X - 6), a          ; 7F0Ah: the token, as APPLYOP expects it
        call    rt_b_far_fn
        ld      ix, (rt_b_ix)
        jp      c, rt_b_done            ; Cy: rt_b_done throws (33h out of range: -11)
        ld      de, (REG_X + 5)
        ld      a, (REG_X + 7)
        ld      l, a
        ld      h, 0
        ret
rt_b_tok:
        defb    0

; far-call stubs: FARCALL returns to the caller of the stub
rt_b_far_fn:
        call    0BB6Bh
        defb    02h                     ; APPLYOP 02:FF13
        defw    0FF13h
rt_b_far_str:
        call    0BB6Bh
        defb    V_STR >> 16
        defw    V_STR & 0FFFFh
rt_b_far_val:
        call    0BB6Bh
        defb    V_VAL >> 16
        defw    V_VAL & 0FFFFh
