;! provides: rt_inkeys
; INKEY$ ( -- c-addr u ): BASIC's INKEY$: the character of the key held down, or the empty
; string; it does not wait. BASIC's EVAL runs the tokenised text "INKEY$" (INKEY$ is not
; dispatched by APPLYOP). The text is in BASIC's string buffer (7E00h), until the next
; INKEY$, B>STR, B., HEX$ or DMS$. Keeps IX.

rt_inkeys:
        push    ix
        xor     a
        ld      (79F7h), a              ; STRPOS: an empty string buffer
        ld      ix, rt_inkeys_tok - 1
        call    0BFBBh                  ; EVAL
        pop     ix
        ld      hl, 0
        ld      d, h
        ld      e, l
        ret     c                       ; (no error is expected)
        ld      de, (7F15h)             ; the descriptor in X: address, length
        ld      a, (7F17h)
        ld      l, a
        ret
rt_inkeys_tok:
        defb    0FEh, 0E9h, 0Dh         ; INKEY$, tokenised
