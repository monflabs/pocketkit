;! provides: rt_fslash rt_fslash_0
;! needs: rt_fa rt_fb rt_fr rt_ma rt_ea rt_mb rt_eb rt_mu rt_eu rt_fp rt_fsg rt_fk rt_fca rt_fcb rt_fget2 rt_fret rt_fnan rt_fcls rt_funpk rt_fpack rt_fsign2 rt_fspec rt_fshl4 rt_fadd4 rt_fsub4
; F/ ( r1 r2 -- r3 ), IEEE 754 binary32: the significands' quotient, 32 bits, by restoring
; division.
rt_fslash:
        SJP     rt_fget2
        SJP     rt_fslash_0
        JMP     rt_fret
rt_fslash_0:
        SJP     rt_fsign2
        LDI     XH,rt_fa >> 8
        LDI     XL,rt_fa & $FF
        SJP     rt_fcls
        STA     (rt_fca)
        LDI     XH,rt_fb >> 8
        LDI     XL,rt_fb & $FF
        SJP     rt_fcls
        STA     (rt_fcb)
        CPI     A,3
        BZS     rt_fslash_nan
        LDA     (rt_fca)
        CPI     A,3
        BZS     rt_fslash_nan
        CPI     A,2
        BZR     rt_fslash_1
        LDA     (rt_fcb)                ; inf / inf, inf / finite
        CPI     A,2
        BZS     rt_fslash_nan
        BCH     rt_fslash_inf
rt_fslash_1:
        LDA     (rt_fcb)
        CPI     A,2
        BZS     rt_fslash_zero          ; finite / inf
        CPI     A,0
        BZR     rt_fslash_2
        LDA     (rt_fca)                ; x / 0
        CPI     A,0
        BZS     rt_fslash_nan
rt_fslash_inf:
        LDI     A,1
        JMP     rt_fspec
rt_fslash_2:
        LDA     (rt_fca)
        CPI     A,0
        BZS     rt_fslash_zero
        LDI     XH,rt_fb >> 8
        LDI     XL,rt_fb & $FF
        SJP     rt_funpk
        LDA     (rt_mu)
        STA     (rt_mb)
        LDA     (rt_mu+1)
        STA     (rt_mb+1)
        LDA     (rt_mu+2)
        STA     (rt_mb+2)
        LDA     (rt_mu+3)
        STA     (rt_mb+3)
        LDA     (rt_eu)
        STA     (rt_eb)
        LDA     (rt_eu+1)
        STA     (rt_eb+1)
        LDI     XH,rt_fa >> 8
        LDI     XL,rt_fa & $FF
        SJP     rt_funpk                ; rt_mu: the remainder, from ma
        LDI     A,0
        STA     (rt_ma)
        STA     (rt_ma+1)
        STA     (rt_ma+2)
        STA     (rt_ma+3)               ; the quotient
        LDI     A,32
        STA     (rt_fk)
rt_fslash_3:
        LDI     XH,rt_ma+3 >> 8
        LDI     XL,rt_ma+3 & $FF
        SJP     rt_fshl4
        LDI     XH,rt_mu+3 >> 8
        LDI     XL,rt_mu+3 & $FF
        LDI     YH,rt_mb+3 >> 8
        LDI     YL,rt_mb+3 & $FF
        SJP     rt_fsub4
        BCS     rt_fslash_4
        LDI     XH,rt_mu+3 >> 8         ; below the divisor: back
        LDI     XL,rt_mu+3 & $FF
        LDI     YH,rt_mb+3 >> 8
        LDI     YL,rt_mb+3 & $FF
        SJP     rt_fadd4
        BCH     rt_fslash_5
rt_fslash_4:
        ORI     (rt_ma+3),1
rt_fslash_5:
        LDI     XH,rt_mu+3 >> 8
        LDI     XL,rt_mu+3 & $FF
        SJP     rt_fshl4
        LDA     (rt_fk)
        DEC     A
        STA     (rt_fk)
        BZR     rt_fslash_3
        LDA     (rt_mu)
        ORA     (rt_mu+1)
        ORA     (rt_mu+2)
        ORA     (rt_mu+3)
        BZS     rt_fslash_6
        ORI     (rt_ma+3),1             ; sticky
rt_fslash_6:
        SEC                             ; e = ea - eb + 127
        LDA     (rt_eu+1)
        SBC     (rt_eb+1)
        STA     (rt_ea+1)
        LDA     (rt_eu)
        SBC     (rt_eb)
        STA     (rt_ea)
        REC
        LDA     (rt_ea+1)
        ADI     A,127
        STA     (rt_ea+1)
        LDA     (rt_ea)
        ADI     A,0
        STA     (rt_ea)
        JMP     rt_fpack
rt_fslash_zero:
        LDI     A,0
        JMP     rt_fspec
rt_fslash_nan:
        JMP     rt_fnan
