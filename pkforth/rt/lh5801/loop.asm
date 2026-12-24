;! provides: rt_do rt_loop rt_ploop
;! needs: rt_t
; DO LOOP +LOOP. X = the address of the loop's index in the word's frame on S, its limit
; following it (each high byte first). They return Z set when the loop is over.

; DO ( limit index -- ): Z: index = limit (for ?DO)
rt_do:
        LDA     YH
        SIN     X
        LDA     YL
        SIN     X
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        LDA     YH
        SIN     X
        LDA     YL
        STA     (X)                     ; X: the limit's low byte
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        LDA     (X)
        DEC     X
        DEC     X
        CPA     (X)                     ; the index's low byte
        BZR     rt_do_1
        INC     X
        LDA     (X)
        DEC     X
        DEC     X
        CPA     (X)
rt_do_1:
        RTN

; LOOP: index + 1; Z: index = limit
rt_loop:
        INC     X
        ADI     (X),1
        BCR     rt_loop_1
        DEC     X
        ADI     (X),1
        INC     X
rt_loop_1:
        LDA     (X)                     ; the index's low byte
        INC     X
        INC     X
        CPA     (X)
        BZR     rt_loop_2
        DEC     X
        LDA     (X)
        DEC     X
        DEC     X
        CPA     (X)
rt_loop_2:
        RTN

; +LOOP ( n -- ): the loop is over when the index crosses the boundary between limit-1 and
; limit: with v = (index - limit) XOR 8000h, when v + n overflows
rt_ploop:
        LIN     X
        STA     (rt_t+2)
        LIN     X
        STA     (rt_t+3)
        LIN     X
        STA     (rt_t+4)
        LDA     (X)
        STA     (rt_t+5)
        DEC     X
        DEC     X                       ; the index's low byte
        SEC
        LDA     (rt_t+3)
        SBC     (rt_t+5)
        STA     (rt_t+1)
        LDA     (rt_t+2)
        SBC     (rt_t+4)
        EAI     80h
        STA     (rt_t)                  ; v
        REC
        LDA     (X)
        ADC     YL
        STA     (X)
        DEC     X
        LDA     (X)
        ADC     YH
        STA     (X)                     ; index + n
        REC
        LDA     (rt_t+1)
        ADC     YL
        LDA     (rt_t)
        ADC     YH                      ; V: crossed
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        BVS     rt_ploop_1
        LDI     A,1                     ; Z = 0: again
        RTN
rt_ploop_1:
        LDI     A,0                     ; Z = 1: over
        RTN
