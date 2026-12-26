;! provides: rt_ftrunc rt_floor rt_fround rt_fint_0
;! needs: rt_fa rt_fr rt_ma rt_ea rt_mu rt_fsg rt_fst rt_fk rt_fx rt_fget1 rt_fret rt_fnan rt_fpack rt_fshr4 rt_fspec
; FTRUNC FLOOR FROUND ( r1 -- r2 ): to an integer value toward zero, down, and to the
; nearest (ties to even). Infinities and zeros stay as they are; NaN gives NaN.
; The significand is shifted right by the bits of the fraction: the last bit out is the
; round bit, the others the sticky bits; the integer left (below 2^24) is converted back.
rt_ftrunc:
        LDI     A,0
        BCH     rt_fint
rt_floor:
        LDI     A,1
        BCH     rt_fint
rt_fround:
        LDI     A,2
rt_fint:
        STA     (rt_fst)                ; the mode
        SJP     rt_fget1
        SJP     rt_fint_0
        JMP     rt_fret
rt_fint_0:
        LDA     (rt_fa)
        ANI     A,80h
        STA     (rt_fsg)
        LDA     (rt_fa+1)               ; the exponent
        SHL
        LDA     (rt_fa)
        ROL
        STA     (rt_fx)
        CPI     A,0FFh
        BZR     rt_fint_1
        LDA     (rt_fa+1)               ; infinite or NaN
        ANI     A,7Fh
        ORA     (rt_fa+2)
        ORA     (rt_fa+3)
        BZS     rt_fint_same
        JMP     rt_fnan
rt_fint_1:
        CPI     A,150
        BCS     rt_fint_same            ; already an integer
        LDA     (rt_fa+1)               ; the significand
        STA     (rt_mu+1)
        LDA     (rt_fa+2)
        STA     (rt_mu+2)
        LDA     (rt_fa+3)
        STA     (rt_mu+3)
        LDI     A,0
        STA     (rt_mu)
        LDI     A,25                    ; subnormal: every bit out
        STA     (rt_fk)
        LDA     (rt_fx)
        CPI     A,0
        BZS     rt_fint_2
        ORI     (rt_mu+1),80h
        SEC
        LDI     A,150
        SBC     (rt_fx)
        CPI     A,25
        BCS     rt_fint_2
        STA     (rt_fk)                 ; 150 - e: 1-24
rt_fint_2:
        LDI     A,0
        STA     (rt_ea)                 ; the round bit
        STA     (rt_ea+1)               ; the sticky bits
rt_fint_3:
        LDA     (rt_ea)
        ORA     (rt_ea+1)
        STA     (rt_ea+1)
        LDI     XH,rt_mu >> 8
        LDI     XL,rt_mu & $FF
        SJP     rt_fshr4
        LDI     A,0
        ROL
        STA     (rt_ea)
        LDA     (rt_fk)
        DEC     A
        STA     (rt_fk)
        BZR     rt_fint_3
        LDA     (rt_fst)
        CPI     A,1
        BZR     rt_fint_4
        LDA     (rt_fsg)                ; FLOOR: one more in magnitude when negative and inexact
        BZS     rt_fint_6
        LDA     (rt_ea)
        ORA     (rt_ea+1)
        BZS     rt_fint_6
        BCH     rt_fint_5
rt_fint_4:
        CPI     A,2
        BZR     rt_fint_6
        LDA     (rt_ea)                 ; FROUND: the round bit, and a sticky bit or odd
        BZS     rt_fint_6
        LDA     (rt_ea+1)
        BZR     rt_fint_5
        BII     (rt_mu+3),1
        BZS     rt_fint_6
rt_fint_5:
        SEC
        LDA     (rt_mu+3)
        ADI     A,0
        STA     (rt_mu+3)
        LDA     (rt_mu+2)
        ADI     A,0
        STA     (rt_mu+2)
        LDA     (rt_mu+1)
        ADI     A,0
        STA     (rt_mu+1)
rt_fint_6:
        LDA     (rt_mu+1)
        ORA     (rt_mu+2)
        ORA     (rt_mu+3)
        BZR     rt_fint_7
        LDI     A,0                     ; 0, with the sign
        JMP     rt_fspec
rt_fint_7:
        LDI     A,0                     ; the integer, exactly: m * 2^(158-127) / 2^31
        STA     (rt_ma)
        LDA     (rt_mu+1)
        STA     (rt_ma+1)
        LDA     (rt_mu+2)
        STA     (rt_ma+2)
        LDA     (rt_mu+3)
        STA     (rt_ma+3)
        LDI     A,0
        STA     (rt_ea)
        LDI     A,158
        STA     (rt_ea+1)
        JMP     rt_fpack
rt_fint_same:
        LDA     (rt_fa)
        STA     (rt_fr)
        LDA     (rt_fa+1)
        STA     (rt_fr+1)
        LDA     (rt_fa+2)
        STA     (rt_fr+2)
        LDA     (rt_fa+3)
        STA     (rt_fr+3)
        RTN
