;! provides: rt_fplus rt_fminus rt_fplus_0
;! needs: rt_fa rt_fb rt_fr rt_ma rt_ea rt_mb rt_eb rt_mu rt_eu rt_fsg rt_fst rt_fk rt_fx rt_fca rt_fcb rt_fget2 rt_fret rt_fnan rt_fcls rt_funpk rt_fpack rt_fshr4 rt_fadd4 rt_fsub4
; F+ and F- ( r1 r2 -- r3 ), IEEE 754 binary32.
rt_fminus:
        SJP     rt_fget2
        LDA     (rt_fb)
        EAI     80h
        STA     (rt_fb)
        BCH     rt_fplus_1
rt_fplus:
        SJP     rt_fget2
rt_fplus_1:
        SJP     rt_fplus_0
        JMP     rt_fret
rt_fplus_0:
        LDI     XH,rt_fa >> 8
        LDI     XL,rt_fa & $FF
        SJP     rt_fcls
        STA     (rt_fca)
        LDI     XH,rt_fb >> 8
        LDI     XL,rt_fb & $FF
        SJP     rt_fcls
        STA     (rt_fcb)
        CPI     A,3
        BZS     rt_fplus_nan
        LDA     (rt_fca)
        CPI     A,3
        BZS     rt_fplus_nan
        LDA     (rt_fcb)
        CPI     A,2
        BZR     rt_fplus_2
        LDA     (rt_fca)                ; b infinite
        CPI     A,2
        BZR     rt_fplus_b
        LDA     (rt_fa)
        EOR     (rt_fb)
        BII     A,80h
        BZR     rt_fplus_nan            ; inf - inf
        BCH     rt_fplus_b
rt_fplus_2:
        LDA     (rt_fca)
        CPI     A,2
        BZS     rt_fplus_a              ; a infinite, b finite
        CPI     A,0
        BZR     rt_fplus_3
        LDA     (rt_fcb)                ; a zero
        CPI     A,0
        BZR     rt_fplus_b
        LDA     (rt_fa)                 ; -0 + -0 = -0, else +0
        AND     (rt_fb)
        STA     (rt_fr)
        LDI     A,0
        STA     (rt_fr+1)
        STA     (rt_fr+2)
        STA     (rt_fr+3)
        RTN
rt_fplus_3:
        LDA     (rt_fcb)
        CPI     A,0
        BZS     rt_fplus_a              ; b zero
        ; |a| >= |b|, or swap them
        LDA     (rt_fb)
        ANI     A,7Fh
        STA     (rt_fx)
        SEC
        LDA     (rt_fa+3)
        SBC     (rt_fb+3)
        LDA     (rt_fa+2)
        SBC     (rt_fb+2)
        LDA     (rt_fa+1)
        SBC     (rt_fb+1)
        LDA     (rt_fa)
        ANI     A,7Fh
        SBC     (rt_fx)
        BCS     rt_fplus_4
        LDI     XH,rt_fa >> 8
        LDI     XL,rt_fa & $FF
        LDI     YH,rt_fb >> 8
        LDI     YL,rt_fb & $FF
        LDI     A,4
        STA     (rt_fk)
rt_fplus_sw:
        LDA     (X)
        STA     (rt_fx)
        LDA     (Y)
        SIN     X
        LDA     (rt_fx)
        SIN     Y
        LDA     (rt_fk)
        DEC     A
        STA     (rt_fk)
        BZR     rt_fplus_sw
rt_fplus_4:
        LDA     (rt_fa)
        ANI     A,80h
        STA     (rt_fsg)                ; the sign of the larger
        LDA     (rt_fa)
        EOR     (rt_fb)
        STA     (rt_fst)                ; bit 7: subtract the magnitudes
        LDI     XH,rt_fb >> 8
        LDI     XL,rt_fb & $FF
        SJP     rt_funpk                ; mb << 7: (mu+1 .. mu+3, 0) >> 1, eb
        LDA     (rt_mu+1)
        STA     (rt_mb)
        LDA     (rt_mu+2)
        STA     (rt_mb+1)
        LDA     (rt_mu+3)
        STA     (rt_mb+2)
        LDI     A,0
        STA     (rt_mb+3)
        LDA     (rt_eu)
        STA     (rt_eb)
        LDA     (rt_eu+1)
        STA     (rt_eb+1)
        LDI     XH,rt_mb >> 8
        LDI     XL,rt_mb & $FF
        SJP     rt_fshr4
        LDI     XH,rt_fa >> 8
        LDI     XL,rt_fa & $FF
        SJP     rt_funpk                ; ma << 7, ea
        LDA     (rt_mu+1)
        STA     (rt_ma)
        LDA     (rt_mu+2)
        STA     (rt_ma+1)
        LDA     (rt_mu+3)
        STA     (rt_ma+2)
        LDI     A,0
        STA     (rt_ma+3)
        LDA     (rt_eu)
        STA     (rt_ea)
        LDA     (rt_eu+1)
        STA     (rt_ea+1)
        LDI     XH,rt_ma >> 8
        LDI     XL,rt_ma & $FF
        SJP     rt_fshr4
        SEC                             ; d = ea - eb
        LDA     (rt_ea+1)
        SBC     (rt_eb+1)
        STA     (rt_fk)
        LDA     (rt_ea)
        SBC     (rt_eb)
        BZR     rt_fplus_far
        LDA     (rt_fk)
        CPI     A,31
        BCS     rt_fplus_far
        CPI     A,0
        BZS     rt_fplus_6
        LDI     A,0
        STA     (rt_fx)                 ; sticky
rt_fplus_5:
        LDI     XH,rt_mb >> 8
        LDI     XL,rt_mb & $FF
        SJP     rt_fshr4
        BCR     rt_fplus_5a
        LDI     A,1
        STA     (rt_fx)
rt_fplus_5a:
        LDA     (rt_fk)
        DEC     A
        STA     (rt_fk)
        BZR     rt_fplus_5
        LDA     (rt_fx)
        BZS     rt_fplus_6
        ORI     (rt_mb+3),1
        BCH     rt_fplus_6
rt_fplus_far:                           ; only a sticky bit left of b
        LDI     A,0
        STA     (rt_mb)
        STA     (rt_mb+1)
        STA     (rt_mb+2)
        LDI     A,1
        STA     (rt_mb+3)
rt_fplus_6:
        LDI     XH,rt_ma+3 >> 8
        LDI     XL,rt_ma+3 & $FF
        LDI     YH,rt_mb+3 >> 8
        LDI     YL,rt_mb+3 & $FF
        BII     (rt_fst),80h
        BZR     rt_fplus_sub
        SJP     rt_fadd4
        BCH     rt_fplus_7
rt_fplus_sub:
        SJP     rt_fsub4
        LDA     (rt_ma)
        ORA     (rt_ma+1)
        ORA     (rt_ma+2)
        ORA     (rt_ma+3)
        BZS     rt_fplus_zero           ; x - x = +0
rt_fplus_7:
        SEC                             ; e = ea + 1
        LDA     (rt_ea+1)
        ADI     A,0
        STA     (rt_ea+1)
        LDA     (rt_ea)
        ADI     A,0
        STA     (rt_ea)
        JMP     rt_fpack
rt_fplus_zero:
        LDI     A,0
        STA     (rt_fr)
        STA     (rt_fr+1)
        STA     (rt_fr+2)
        STA     (rt_fr+3)
        RTN
rt_fplus_nan:
        JMP     rt_fnan
rt_fplus_a:
        LDI     XH,rt_fa >> 8
        LDI     XL,rt_fa & $FF
        BCH     rt_fplus_cp
rt_fplus_b:
        LDI     XH,rt_fb >> 8
        LDI     XL,rt_fb & $FF
rt_fplus_cp:                            ; rt_fr = the float at X
        LDI     YH,rt_fr >> 8
        LDI     YL,rt_fr & $FF
        LIN     X
        SIN     Y
        LIN     X
        SIN     Y
        LIN     X
        SIN     Y
        LDA     (X)
        STA     (Y)
        RTN
