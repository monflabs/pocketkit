;! provides: rt_fa rt_fb rt_fr rt_ma rt_ea rt_mb rt_eb rt_mu rt_eu rt_fp rt_fsg rt_fst rt_fk rt_fx rt_fca rt_fcb rt_fget2 rt_fget1 rt_fret rt_fnan rt_fcls rt_funpk rt_fpack rt_fshl4 rt_fshr4 rt_fadd4 rt_fsub4 rt_fsign2 rt_fspec
;! needs:
; IEEE 754 binary32 on the LH5801: what the float routines share. A float is two cells on the
; data stack, its high 16 bits on top (Y), its low 16 bits under it. The routines work on
; floats and numbers in scratch memory, high byte first. They change A, X and Y, keep U.
; rt_fget2: r1 r2 on the stack -> rt_fa = r1, rt_fb = r2; U drops 4 bytes (one cell is left,
;   for the result's low cell).
; rt_fget1: r -> rt_fa, the stack unchanged. rt_fret: rt_fr -> the two cells on top.
; rt_fcls: X = a float -> A = 0 zero, 1 finite and not zero, 2 infinite, 3 NaN.
; rt_funpk: X = a finite float, not zero -> rt_mu = its significand (bit 23 set; 4 bytes,
;   the first 0), rt_eu = its exponent (2 bytes, signed): the float = rt_mu * 2^(rt_eu-150).
; rt_fpack: rt_ma (not 0), rt_ea (signed), rt_fsg (bit 7: the sign) -> rt_fr = the float
;   sign * rt_ma / 2^31 * 2^(rt_ea-127), rounded to the nearest (ties to even): infinite when
;   too large, subnormal or zero when too small. Changes rt_ma, rt_ea.
; rt_fshl4: X = the last byte of a 4-byte number: shifted left, C the bit out.
; rt_fshr4: X = its first byte: shifted right, C the bit out.
; rt_fadd4, rt_fsub4: X, Y = the last bytes of two 4-byte numbers: (X) += (Y), (X) -= (Y);
;   C: the carry (add) or no borrow (subtract).
; rt_fsign2: rt_fsg = the sign of rt_fa * rt_fb.
; rt_fspec: A = 0: rt_fr = a zero, 1: an infinity, with the sign rt_fsg.
rt_fa:  .block  4
rt_fb:  .block  4
rt_fr:  .block  4
rt_ma:  .block  4
rt_ea:  .block  2
rt_mb:  .block  4
rt_eb:  .block  2
rt_mu:  .block  4
rt_eu:  .block  2
rt_fp:  .block  6
rt_fsg: .block  1
rt_fst: .block  1
rt_fk:  .block  1
rt_fx:  .block  1
rt_fca: .block  1
rt_fcb: .block  1

rt_fget2:
        LDA     YH
        STA     (rt_fb)
        LDA     YL
        STA     (rt_fb+1)
        LDX     U
        DEC     X
        LDE     X
        STA     (rt_fb+3)
        LDE     X
        STA     (rt_fb+2)
        LDE     X
        STA     (rt_fa+1)
        LDE     X
        STA     (rt_fa)
        LDE     X
        STA     (rt_fa+3)
        LDA     (X)
        STA     (rt_fa+2)
        DEC     U
        DEC     U
        DEC     U
        DEC     U
        RTN
rt_fget1:
        LDA     YH
        STA     (rt_fa)
        LDA     YL
        STA     (rt_fa+1)
        LDX     U
        DEC     X
        LDE     X
        STA     (rt_fa+3)
        LDA     (X)
        STA     (rt_fa+2)
        RTN
rt_fret:
        LDX     U
        DEC     X
        LDA     (rt_fr+3)
        SDE     X
        LDA     (rt_fr+2)
        STA     (X)
        LDA     (rt_fr)
        STA     YH
        LDA     (rt_fr+1)
        STA     YL
        RTN
rt_fnan:
        LDI     A,7Fh
        STA     (rt_fr)
        LDI     A,0C0h
        STA     (rt_fr+1)
        LDI     A,0
        STA     (rt_fr+2)
        STA     (rt_fr+3)
        RTN
rt_fspec:
        CPI     A,0
        BZR     rt_fpack_inf
        LDA     (rt_fsg)
        STA     (rt_fr)
        LDI     A,0
        STA     (rt_fr+1)
        STA     (rt_fr+2)
        STA     (rt_fr+3)
        RTN
rt_fsign2:
        LDA     (rt_fa)
        EOR     (rt_fb)
        ANI     A,80h
        STA     (rt_fsg)
        RTN

rt_fcls:
        LIN     X
        ANI     A,7Fh
        STA     (rt_fx)
        LIN     X                       ; the second byte: the exponent's low bit
        STA     (rt_fk)
        SHL
        LDA     (rt_fx)
        ROL                             ; A = the exponent
        CPI     A,0FFh
        BZS     rt_fcls_2
        CPI     A,0
        BZR     rt_fcls_1
        LDA     (rt_fk)                 ; exponent 0: zero, or subnormal
        ANI     A,7Fh
        ORA     (X)
        INC     X
        ORA     (X)
        BZS     rt_fcls_0
rt_fcls_1:
        LDI     A,1
        RTN
rt_fcls_0:
        LDI     A,0
        RTN
rt_fcls_2:
        LDA     (rt_fk)                 ; exponent 255: infinite or NaN
        ANI     A,7Fh
        ORA     (X)
        INC     X
        ORA     (X)
        BZS     rt_fcls_3
        LDI     A,3
        RTN
rt_fcls_3:
        LDI     A,2
        RTN

rt_funpk:
        LIN     X
        ANI     A,7Fh
        STA     (rt_fx)
        LIN     X
        STA     (rt_mu+1)
        SHL
        LDA     (rt_fx)
        ROL
        STA     (rt_eu+1)               ; the exponent field
        LIN     X
        STA     (rt_mu+2)
        LDA     (X)
        STA     (rt_mu+3)
        LDI     A,0
        STA     (rt_mu)
        STA     (rt_eu)
        LDA     (rt_eu+1)
        BZS     rt_funpk_1
        ORI     (rt_mu+1),80h
        RTN
rt_funpk_1:
        ANI     (rt_mu+1),7Fh           ; subnormal: normalise
        LDI     A,1
        STA     (rt_eu+1)
rt_funpk_2:
        LDI     XH,rt_mu+3 >> 8
        LDI     XL,rt_mu+3 & $FF
        SJP     rt_fshl4
        LDA     (rt_eu+1)
        SEC
        SBI     A,1
        STA     (rt_eu+1)
        LDA     (rt_eu)
        SBI     A,0
        STA     (rt_eu)
        BII     (rt_mu+1),80h
        BZS     rt_funpk_2
        RTN

rt_fshl4:
        REC
        LDA     (X)
        ROL
        SDE     X
        LDA     (X)
        ROL
        SDE     X
        LDA     (X)
        ROL
        SDE     X
        LDA     (X)
        ROL
        STA     (X)
        RTN
rt_fshr4:
        REC
        LDA     (X)
        ROR
        SIN     X
        LDA     (X)
        ROR
        SIN     X
        LDA     (X)
        ROR
        SIN     X
        LDA     (X)
        ROR
        STA     (X)
        RTN
rt_fadd4:
        REC
        LDA     (X)
        ADC     (Y)
        SDE     X
        DEC     Y
        LDA     (X)
        ADC     (Y)
        SDE     X
        DEC     Y
        LDA     (X)
        ADC     (Y)
        SDE     X
        DEC     Y
        LDA     (X)
        ADC     (Y)
        STA     (X)
        RTN
rt_fsub4:
        SEC
        LDA     (X)
        SBC     (Y)
        SDE     X
        DEC     Y
        LDA     (X)
        SBC     (Y)
        SDE     X
        DEC     Y
        LDA     (X)
        SBC     (Y)
        SDE     X
        DEC     Y
        LDA     (X)
        SBC     (Y)
        STA     (X)
        RTN

rt_fpack:
        BII     (rt_ma),80h             ; normalise: up to bit 31
        BZR     rt_fpack_2
        LDI     XH,rt_ma+3 >> 8
        LDI     XL,rt_ma+3 & $FF
        SJP     rt_fshl4
        LDA     (rt_ea+1)
        SEC
        SBI     A,1
        STA     (rt_ea+1)
        LDA     (rt_ea)
        SBI     A,0
        STA     (rt_ea)
        BCH     rt_fpack
rt_fpack_2:
        LDA     (rt_ea)
        BII     A,80h
        BZR     rt_fpack_un             ; negative
        CPI     A,0
        BZR     rt_fpack_inf            ; 256 or more
        LDA     (rt_ea+1)
        CPI     A,0FFh
        BZS     rt_fpack_inf
        CPI     A,0
        BZR     rt_fpack_rnd
rt_fpack_un:                            ; below the normal range: shift right 1 - e, e = 1
        SEC
        LDI     A,1
        SBC     (rt_ea+1)
        STA     (rt_fk)
        LDI     A,0
        SBC     (rt_ea)
        BZR     rt_fpack_tiny
        LDA     (rt_fk)
        CPI     A,32
        BCS     rt_fpack_tiny
        LDI     A,0
        STA     (rt_fst)
rt_fpack_3:
        LDI     XH,rt_ma >> 8
        LDI     XL,rt_ma & $FF
        SJP     rt_fshr4
        BCR     rt_fpack_4
        LDI     A,1
        STA     (rt_fst)                ; a bit shifted out: sticky
rt_fpack_4:
        LDA     (rt_fk)
        DEC     A
        STA     (rt_fk)
        BZR     rt_fpack_3
        LDA     (rt_fst)
        BZS     rt_fpack_5
        ORI     (rt_ma+3),1
        BCH     rt_fpack_5
rt_fpack_tiny:
        LDI     A,0
        STA     (rt_ma)
        STA     (rt_ma+1)
        STA     (rt_ma+2)
        LDI     A,1
        STA     (rt_ma+3)
rt_fpack_5:
        LDI     A,0
        STA     (rt_ea)
        LDI     A,1
        STA     (rt_ea+1)
rt_fpack_rnd:
        LDI     A,0
        STA     (rt_fx)                 ; the carry out of the significand's rounding
        LDA     (rt_ma+3)               ; the 8 bits under the significand
        CPI     A,80h
        BCR     rt_fpack_7              ; below half
        BZR     rt_fpack_6              ; above
        BII     (rt_ma+2),1             ; half: to even
        BZS     rt_fpack_7
rt_fpack_6:
        SEC
        LDA     (rt_ma+2)
        ADI     A,0
        STA     (rt_ma+2)
        LDA     (rt_ma+1)
        ADI     A,0
        STA     (rt_ma+1)
        LDA     (rt_ma)
        ADI     A,0
        STA     (rt_ma)
        LDI     A,0
        ROL
        STA     (rt_fx)
rt_fpack_7:                             ; ((e - 1) << 23) + the significand
        LDA     (rt_ea+1)
        SEC
        SBI     A,1
        SHR
        STA     (rt_fr)
        LDI     A,0
        ROR
        REC
        ADC     (rt_ma)
        STA     (rt_fr+1)
        LDA     (rt_fr)
        ADC     (rt_fx)
        ORA     (rt_fsg)
        STA     (rt_fr)
        LDA     (rt_ma+1)
        STA     (rt_fr+2)
        LDA     (rt_ma+2)
        STA     (rt_fr+3)
        RTN
rt_fpack_inf:
        LDA     (rt_fsg)
        ORI     A,7Fh
        STA     (rt_fr)
        LDI     A,80h
        STA     (rt_fr+1)
        LDI     A,0
        STA     (rt_fr+2)
        STA     (rt_fr+3)
        RTN
