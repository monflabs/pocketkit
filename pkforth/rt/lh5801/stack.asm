;! provides: rt_popx rt_pushx rt_tuck rt_rot rt_mrot rt_2dup rt_2swap rt_2over rt_pick rt_depth
;! needs: rt_t
; The stack words that are not inline. The TOS is in Y; the other items are in memory below
; U, high byte first: the second item at U-2 (high) and U-1 (low).

; X = the second item, popped
rt_popx:
        DEC     U
        LDE     U
        STA     XL
        LDA     (U)
        STA     XH
        RTN
; push X under the TOS
rt_pushx:
        LDA     XH
        SIN     U
        LDA     XL
        SIN     U
        RTN

; TUCK ( a b -- b a b )
rt_tuck:
        SJP     rt_popx
        LDA     YH
        SIN     U
        LDA     YL
        SIN     U
        JMP     rt_pushx

; ROT ( a b c -- b c a )
rt_rot:
        SJP     rt_popx                 ; X = b
        DEC     U
        LDE     U
        STA     (rt_t+1)
        LDA     (U)
        STA     (rt_t)                  ; a
        SJP     rt_pushx
        LDA     YH
        SIN     U
        LDA     YL
        SIN     U
        LDA     (rt_t)
        STA     YH
        LDA     (rt_t+1)
        STA     YL
        RTN

; -ROT ( a b c -- c a b )
rt_mrot:
        SJP     rt_popx                 ; X = b
        DEC     U
        LDE     U
        STA     (rt_t+1)
        LDA     (U)
        STA     (rt_t)                  ; a
        LDA     YH
        SIN     U
        LDA     YL
        SIN     U
        LDA     (rt_t)
        SIN     U
        LDA     (rt_t+1)
        SIN     U
        STX     Y
        RTN

; 2DUP ( a b -- a b a b )
rt_2dup:
        LDX     U
        DEC     X
        DEC     X
        LDA     YH
        SIN     U
        LDA     YL
        SIN     U
        LIN     X
        SIN     U
        LDA     (X)
        SIN     U
        RTN

; 2SWAP ( a b c d -- c d a b )
rt_2swap:
        LDA     YH
        STA     (rt_t+6)
        LDA     YL
        STA     (rt_t+7)                ; d
        DEC     U
        LDE     U
        STA     (rt_t+5)
        LDA     (U)
        STA     (rt_t+4)                ; c
        DEC     U
        LDE     U
        STA     (rt_t+3)
        LDA     (U)
        STA     (rt_t+2)                ; b
        DEC     U
        LDE     U
        STA     (rt_t+1)
        LDA     (U)
        STA     (rt_t)                  ; a
        LDA     (rt_t+4)
        SIN     U
        LDA     (rt_t+5)
        SIN     U
        LDA     (rt_t+6)
        SIN     U
        LDA     (rt_t+7)
        SIN     U
        LDA     (rt_t)
        SIN     U
        LDA     (rt_t+1)
        SIN     U
        LDA     (rt_t+2)
        STA     YH
        LDA     (rt_t+3)
        STA     YL
        RTN

; 2OVER ( a b c d -- a b c d a b )
rt_2over:
        LDX     U
        DEC     X
        DEC     X
        DEC     X
        DEC     X
        DEC     X
        DEC     X                       ; a
        LDA     YH
        SIN     U
        LDA     YL
        SIN     U
        LIN     X
        SIN     U
        LIN     X
        SIN     U
        LIN     X
        STA     YH
        LDA     (X)
        STA     YL
        RTN

; PICK ( xu .. x0 u -- xu .. x0 xu ): xu is at U - 2 - 2u
rt_pick:
        LDX     U
        LDA     YL
        SHL
        STA     YL
        LDA     YH
        ROL
        STA     YH
        INC     Y
        INC     Y
        SEC
        LDA     XL
        SBC     YL
        STA     XL
        LDA     XH
        SBC     YH
        STA     XH
        LIN     X
        STA     YH
        LDA     (X)
        STA     YL
        RTN

; DEPTH ( -- n ): (U - rt_sp0) / 2
rt_depth:
        SEC
        LDA     UL
        SBC     (rt_sp0+1)
        STA     (rt_t+1)
        LDA     UH
        SBC     (rt_sp0)
        SHR
        STA     (rt_t)
        LDA     (rt_t+1)
        ROR
        STA     (rt_t+1)
        LDA     YH
        SIN     U
        LDA     YL
        SIN     U
        LDA     (rt_t)
        STA     YH
        LDA     (rt_t+1)
        STA     YL
        RTN
