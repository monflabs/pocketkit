;! provides: rt_draw rt_view rt_reverse
;! needs: rt_getxy
; DRAW VIEW REVERSE: pixel patterns at the cursor (xy), as in Forth850 v1.4.
; Machine-word convention (src/ir/prims.h): DRAW/VIEW DE = c-addr, HL = u; REVERSE HL = +n.
; Keep IX. Ported from Forth850 v1.4. Copyright (c) 2022, Robert van Engelen.
; BSD 3-Clause License (see pkforth/README.md).

GPF     equ     0BFD0h                  ; write B LCD bytes from HL at row D, text column E
LDPSTR  equ     0BD00h                  ; read B LCD bytes into HL from row D, text column E

; DRAW ( c-addr u -- ): write the u bytes (8-dot columns, bit 0 at the top) at xy; xy is kept
rt_draw:
        push    de
        push    hl
        call    rt_getxy                ; DE = xy, wrapped when x is beyond the right edge
        pop     bc
        ld      b, c                    ; B = u (low byte, as Forth850)
        pop     hl
        push    ix
        call    GPF
        pop     ix
        ret

; VIEW ( c-addr u -- ): read u bytes of the screen at xy into c-addr; xy is kept
rt_view:
        push    de
        push    hl
        call    rt_getxy
        pop     bc
        ld      b, c
        pop     hl
        push    ix
        call    LDPSTR
        pop     ix
        ret

; REVERSE ( +n -- ): invert the n characters at xy (none if n <= 0); xy is kept
rt_reverse:
        push    ix
        push    hl
        call    rt_getxy
        pop     bc                      ; C = n
        ld      hl, rt_reverse_buf
        jr      rt_reverse_3
rt_reverse_1:
        ld      b, 6
        push    de
        push    hl
        call    LDPSTR                  ; the 6 bytes of the character
        pop     hl
        push    hl
        ld      b, 6
rt_reverse_2:
        ld      a, (hl)
        cpl
        ld      (hl), a
        inc     hl
        djnz    rt_reverse_2
        ld      b, 6
        pop     hl
        pop     de
        push    de
        push    hl
        call    GPF
        pop     hl
        pop     de
        inc     e
rt_reverse_3:
        dec     c
        jp      p, rt_reverse_1
        pop     ix
        ret
rt_reverse_buf:
        defb    0, 0, 0, 0, 0, 0
