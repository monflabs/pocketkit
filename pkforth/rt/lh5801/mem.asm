;! provides: rt_2fetch rt_2store rt_pstore rt_on rt_off rt_count
;! needs: rt_t
; 2@ ( addr -- x1 x2 ): x2 at addr, x1 at addr+2
rt_2fetch:
        LDX     Y
        LIN     X
        STA     (rt_t)
        LIN     X
        STA     (rt_t+1)
        LIN     X
        SIN     U
        LDA     (X)
        SIN     U
        LDA     (rt_t)
        STA     YH
        LDA     (rt_t+1)
        STA     YL
        RTN
; 2! ( x1 x2 addr -- )
rt_2store:
        LDX     Y
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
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
        SIN     X
        BCH     rt_mem_pop
; +! ( n addr -- )
rt_pstore:
        LDX     Y
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        INC     X
        REC
        LDA     (X)
        ADC     YL
        STA     (X)
        DEC     X
        LDA     (X)
        ADC     YH
        STA     (X)
        BCH     rt_mem_pop
; ON OFF ( addr -- )
rt_on:
        LDX     Y
        LDI     A,0FFh
        SIN     X
        STA     (X)
        BCH     rt_mem_pop
rt_off:
        LDX     Y
        LDI     A,0
        SIN     X
        STA     (X)
rt_mem_pop:
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        RTN
; COUNT ( addr -- addr+1 u )
rt_count:
        LDX     Y
        INC     Y
        LDA     YH
        SIN     U
        LDA     YL
        SIN     U
        LDA     (X)
        STA     YL
        LDI     YH,0
        RTN
