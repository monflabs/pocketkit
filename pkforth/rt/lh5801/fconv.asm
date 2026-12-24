;! provides: rt_dtof rt_ftod
;! needs: rt_fa rt_fr rt_ma rt_ea rt_mu rt_fsg rt_fk rt_fx rt_fget1 rt_fret rt_fpack rt_fshl4 rt_fshr4 rt_throw
; D>F ( d -- r ): rounded to the nearest. F>D ( r -- d ): toward zero; THROW -11 when r is
; NaN, infinite or out of the double's range.
rt_dtof:
        SJP     rt_fget1                ; rt_fa = d, 32 bits
        LDA     (rt_fa)
        ANI     A,80h
        STA     (rt_fsg)
        BZS     rt_dtof_1
        SEC                             ; the magnitude
        LDI     A,0
        SBC     (rt_fa+3)
        STA     (rt_fa+3)
        LDI     A,0
        SBC     (rt_fa+2)
        STA     (rt_fa+2)
        LDI     A,0
        SBC     (rt_fa+1)
        STA     (rt_fa+1)
        LDI     A,0
        SBC     (rt_fa)
        STA     (rt_fa)
rt_dtof_1:
        LDA     (rt_fa)
        STA     (rt_ma)
        LDA     (rt_fa+1)
        STA     (rt_ma+1)
        LDA     (rt_fa+2)
        STA     (rt_ma+2)
        LDA     (rt_fa+3)
        STA     (rt_ma+3)
        ORA     (rt_ma+2)
        ORA     (rt_ma+1)
        ORA     (rt_ma)
        BZR     rt_dtof_2
        STA     (rt_fr)                 ; 0 -> +0
        STA     (rt_fr+1)
        STA     (rt_fr+2)
        STA     (rt_fr+3)
        JMP     rt_fret
rt_dtof_2:
        LDI     A,0
        STA     (rt_ea)
        LDI     A,158                   ; rt_ma / 2^31 * 2^31
        STA     (rt_ea+1)
        SJP     rt_fpack
        JMP     rt_fret

rt_ftod:
        SJP     rt_fget1
        LDA     (rt_fa+1)               ; the exponent
        SHL
        LDA     (rt_fa)
        ROL
        STA     (rt_fx)
        CPI     A,127
        BCR     rt_ftod_zero            ; |r| < 1
        CPI     A,158
        BCS     rt_ftod_big             ; 2^31 or more, infinite or NaN
        LDI     A,0                     ; the significand
        STA     (rt_mu)
        LDA     (rt_fa+1)
        ORI     A,80h
        STA     (rt_mu+1)
        LDA     (rt_fa+2)
        STA     (rt_mu+2)
        LDA     (rt_fa+3)
        STA     (rt_mu+3)
        LDA     (rt_fx)
        SEC
        SBI     A,150
        BCR     rt_ftod_r
        BZS     rt_ftod_3
        STA     (rt_fk)                 ; times 2^(e-150): 1-7 bits
rt_ftod_l:
        LDI     XH,rt_mu+3 >> 8
        LDI     XL,rt_mu+3 & $FF
        SJP     rt_fshl4
        LDA     (rt_fk)
        DEC     A
        STA     (rt_fk)
        BZR     rt_ftod_l
        BCH     rt_ftod_3
rt_ftod_r:
        EAI     0FFh                    ; 150 - e: 1-23
        INC     A
        STA     (rt_fk)
rt_ftod_r1:
        LDI     XH,rt_mu >> 8
        LDI     XL,rt_mu & $FF
        SJP     rt_fshr4
        LDA     (rt_fk)
        DEC     A
        STA     (rt_fk)
        BZR     rt_ftod_r1
rt_ftod_3:
        BII     (rt_fa),80h
        BZS     rt_ftod_4
        SEC
        LDI     A,0
        SBC     (rt_mu+3)
        STA     (rt_mu+3)
        LDI     A,0
        SBC     (rt_mu+2)
        STA     (rt_mu+2)
        LDI     A,0
        SBC     (rt_mu+1)
        STA     (rt_mu+1)
        LDI     A,0
        SBC     (rt_mu)
        STA     (rt_mu)
rt_ftod_4:
        LDA     (rt_mu)
        STA     (rt_fr)
        LDA     (rt_mu+1)
        STA     (rt_fr+1)
        LDA     (rt_mu+2)
        STA     (rt_fr+2)
        LDA     (rt_mu+3)
        STA     (rt_fr+3)
        JMP     rt_fret
rt_ftod_zero:
        LDI     A,0
        STA     (rt_mu)
        STA     (rt_mu+1)
        STA     (rt_mu+2)
        STA     (rt_mu+3)
        BCH     rt_ftod_4
rt_ftod_big:
        LDA     (rt_fa)                 ; only -2^31 fits: CF000000h
        CPI     A,0CFh
        BZR     rt_ftod_err
        LDA     (rt_fa+1)
        ORA     (rt_fa+2)
        ORA     (rt_fa+3)
        BZR     rt_ftod_err
        LDI     A,80h
        STA     (rt_mu)
        LDI     A,0
        STA     (rt_mu+1)
        STA     (rt_mu+2)
        STA     (rt_mu+3)
        BCH     rt_ftod_4
rt_ftod_err:
        LDI     YH,0FFh
        LDI     YL,0F5h
        JMP     rt_throw
