;! provides: rt_fstar rt_fstar_0
;! needs: rt_fa rt_fb rt_fr rt_ma rt_ea rt_mb rt_eb rt_mu rt_eu rt_fp rt_fsg rt_fk rt_fca rt_fcb rt_fget2 rt_fret rt_fnan rt_fcls rt_funpk rt_fpack rt_fsign2 rt_fspec
; F* ( r1 r2 -- r3 ), IEEE 754 binary32: the significands' product by shift and add.
rt_fstar:
        SJP     rt_fget2
        SJP     rt_fstar_0
        JMP     rt_fret
rt_fstar_0:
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
        BZS     rt_fstar_nan
        LDA     (rt_fca)
        CPI     A,3
        BZS     rt_fstar_nan
        CPI     A,2
        BZS     rt_fstar_inf
        LDA     (rt_fcb)
        CPI     A,2
        BZS     rt_fstar_inf
        CPI     A,0
        BZS     rt_fstar_zero
        LDA     (rt_fca)
        CPI     A,0
        BZS     rt_fstar_zero
        LDI     XH,rt_fb >> 8
        LDI     XL,rt_fb & $FF
        SJP     rt_funpk
        LDA     (rt_eu)
        STA     (rt_eb)
        LDA     (rt_eu+1)
        STA     (rt_eb+1)
        LDI     A,0                     ; rt_fp = 0, 0, 0, mb (24 bits)
        STA     (rt_fp)
        STA     (rt_fp+1)
        STA     (rt_fp+2)
        LDA     (rt_mu+1)
        STA     (rt_fp+3)
        LDA     (rt_mu+2)
        STA     (rt_fp+4)
        LDA     (rt_mu+3)
        STA     (rt_fp+5)
        LDI     XH,rt_fa >> 8
        LDI     XL,rt_fa & $FF
        SJP     rt_funpk                ; rt_mu = ma
        LDI     A,24
        STA     (rt_fk)
rt_fstar_1:
        REC
        BII     (rt_fp+5),1
        BZS     rt_fstar_2
        LDA     (rt_fp+2)               ; the high half += ma
        ADC     (rt_mu+3)
        STA     (rt_fp+2)
        LDA     (rt_fp+1)
        ADC     (rt_mu+2)
        STA     (rt_fp+1)
        LDA     (rt_fp)
        ADC     (rt_mu+1)
        STA     (rt_fp)
rt_fstar_2:
        LDA     (rt_fp)                 ; the 48 bits >> 1, the carry in
        ROR
        STA     (rt_fp)
        LDA     (rt_fp+1)
        ROR
        STA     (rt_fp+1)
        LDA     (rt_fp+2)
        ROR
        STA     (rt_fp+2)
        LDA     (rt_fp+3)
        ROR
        STA     (rt_fp+3)
        LDA     (rt_fp+4)
        ROR
        STA     (rt_fp+4)
        LDA     (rt_fp+5)
        ROR
        STA     (rt_fp+5)
        LDA     (rt_fk)
        DEC     A
        STA     (rt_fk)
        BZR     rt_fstar_1
        LDA     (rt_fp)                 ; the product >> 16, a sticky bit for the rest
        STA     (rt_ma)
        LDA     (rt_fp+1)
        STA     (rt_ma+1)
        LDA     (rt_fp+2)
        STA     (rt_ma+2)
        LDA     (rt_fp+3)
        STA     (rt_ma+3)
        LDA     (rt_fp+4)
        ORA     (rt_fp+5)
        BZS     rt_fstar_3
        ORI     (rt_ma+3),1
rt_fstar_3:
        REC                             ; e = ea + eb - 126
        LDA     (rt_eu+1)
        ADC     (rt_eb+1)
        STA     (rt_ea+1)
        LDA     (rt_eu)
        ADC     (rt_eb)
        STA     (rt_ea)
        SEC
        LDA     (rt_ea+1)
        SBI     A,126
        STA     (rt_ea+1)
        LDA     (rt_ea)
        SBI     A,0
        STA     (rt_ea)
        JMP     rt_fpack
rt_fstar_inf:                           ; inf * 0 is NaN
        LDA     (rt_fca)
        CPI     A,0
        BZS     rt_fstar_nan
        LDA     (rt_fcb)
        CPI     A,0
        BZS     rt_fstar_nan
        LDI     A,1
        JMP     rt_fspec
rt_fstar_zero:
        LDI     A,0
        JMP     rt_fspec
rt_fstar_nan:
        JMP     rt_fnan
