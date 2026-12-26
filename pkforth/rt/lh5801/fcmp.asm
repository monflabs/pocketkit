;! provides: rt_fcmp rt_fcmpd rt_fscmp
;! needs: rt_fa rt_fb rt_fca rt_fget2 rt_fcls rt_fsget2
; f32's comparison, IEEE 754: (FCMP) ( r1 r2 -- n ) and (FSCMP) ( a -- n ), n = -1, 0 or 1 as r1
; is below, equal to or above r2, 2 if one is a NaN (-0 equals 0).
; rt_fcmp: rt_fa = r1, rt_fb = r2 (high byte first) -> Y = n. Changes A, X and Y; keeps U.
; rt_fcmpd: (FCMP) on the data stack.
; rt_fscmp: (FSCMP), Y = a, the cell that points at the float stack's top: r2 there, r1
; under it, both left in place (fstack.asm's rt_fsget2 copies them).
rt_fcmpd:
        SJP     rt_fget2
        DEC     U
        DEC     U
        JMP     rt_fcmp
rt_fscmp:
        SJP     rt_fsget2
rt_fcmp:
        LDI     XH,rt_fa >> 8
        LDI     XL,rt_fa & $FF
        SJP     rt_fcls
        CPI     A,3
        BZS     rt_fcmp_un
        STA     (rt_fca)
        LDI     XH,rt_fb >> 8
        LDI     XL,rt_fb & $FF
        SJP     rt_fcls
        CPI     A,3
        BZS     rt_fcmp_un
        ORA     (rt_fca)
        BZS     rt_fcmp_eq              ; 0 = -0
        LDA     (rt_fa)
        EOR     (rt_fb)
        BII     A,80h
        BZS     rt_fcmp_1               ; the same sign
        LDA     (rt_fa)                 ; r1 negative: below
        BCH     rt_fcmp_s
rt_fcmp_1:
        LDA     (rt_fa)
        CPA     (rt_fb)
        BZR     rt_fcmp_2
        LDA     (rt_fa+1)
        CPA     (rt_fb+1)
        BZR     rt_fcmp_2
        LDA     (rt_fa+2)
        CPA     (rt_fb+2)
        BZR     rt_fcmp_2
        LDA     (rt_fa+3)
        CPA     (rt_fb+3)
        BZR     rt_fcmp_2
rt_fcmp_eq:
        LDI     YL,0
        LDI     YH,0
        RTN
rt_fcmp_un:
        LDI     YL,2
        LDI     YH,0
        RTN
rt_fcmp_2:                              ; C: r1's bits above r2's
        BCS     rt_fcmp_3
        LDA     (rt_fa)                 ; below: -1, unless negative
        EAI     80h
        BCH     rt_fcmp_s
rt_fcmp_3:
        LDA     (rt_fa)                 ; above: 1, unless negative
; A's bit 7: -1, otherwise 1
rt_fcmp_s:
        BII     A,80h
        BZS     rt_fcmp_p
        LDI     YL,0FFh
        LDI     YH,0FFh
        RTN
rt_fcmp_p:
        LDI     YL,1
        LDI     YH,0
        RTN
