;! provides: rt_b_tostr rt_b_val
;! needs: rt_b_tox rt_b_litx rt_b_err rt_b_popy rt_popx rt_throw
; BASIC's numbers as text (bcd.asm): STR$ and VAL of the ROM. A string is in AR-X as D0h at
; 7A04h, its address at 7A05h (high byte first) and its length at 7A07h.

; (B>STR) ( -- c-addr u ) B: ( r -- ): the text that BASIC's STR$ gives, in its string buffer
; at 7B10h, until the next (B>STR)
rt_b_tostr:
        SJP     rt_b_tox
        PSH     U
        LDI     A,10h                   ; an empty string buffer
        STA     (7894h)
        SJP     0D9CFh
        CPI     UH,0
        BZR     rt_b_io_err
        POP     U
        LDA     (7A05h)
        SIN     U
        LDA     (7A06h)
        SIN     U
        LDI     YH,0
        LDA     (7A07h)
        STA     YL
        RTN
rt_b_io_err:
        JMP     rt_b_err

; (STR>B) ( c-addr u -- ) B: ( -- r ): BASIC's VAL: the number at the start of the text, or 0
rt_b_val:
        CPI     YH,0
        BZS     rt_b_val1
        LDI     YH,0FFh                 ; longer than 255 characters: -24
        LDI     YL,0E8h
        JMP     rt_throw
rt_b_val1:
        SJP     rt_popx
        LDA     XH
        STA     (7A05h)
        LDA     XL
        STA     (7A06h)
        LDA     YL
        STA     (7A07h)
        LDI     A,0D0h
        STA     (7A04h)
        PSH     U
        SJP     0D9D7h
        CPI     UH,0
        BZR     rt_b_io_err
        POP     U
        SJP     rt_b_popy
        LDI     XH,7Ah
        LDI     XL,0
        JMP     rt_b_litx
