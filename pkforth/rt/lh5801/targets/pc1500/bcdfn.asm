;! provides: rt_b_sqr rt_b_sin rt_b_cos rt_b_tan rt_b_asn rt_b_acs rt_b_atn rt_b_ln rt_b_log rt_b_exp rt_b_ten rt_b_rnd rt_b_deg rt_b_dms rt_b_degree rt_b_radian rt_b_grad
;! needs: rt_b_fn
; BASIC's functions of one number, on the top of the float stack (bcd.asm): the ROM's routines,
; with BASIC's results (12 digits, as in an expression), and the angle unit of the trigonometric
; ones (DEGREE RADIAN GRAD, as BASIC's statements).

rt_b_sqr:
        LDI     XH,0F0h
        LDI     XL,0E9h
        JMP     rt_b_fn
rt_b_ln:
        LDI     XH,0F1h
        LDI     XL,61h
        JMP     rt_b_fn
rt_b_log:
        LDI     XH,0F1h
        LDI     XL,65h
        JMP     rt_b_fn
rt_b_exp:
        LDI     XH,0F1h
        LDI     XL,0CBh
        JMP     rt_b_fn
rt_b_ten:                               ; 10 ^ x
        LDI     XH,0F1h
        LDI     XL,0D4h
        JMP     rt_b_fn
rt_b_cos:
        LDI     XH,0F3h
        LDI     XL,91h
        JMP     rt_b_fn
rt_b_tan:
        LDI     XH,0F3h
        LDI     XL,9Eh
        JMP     rt_b_fn
rt_b_sin:
        LDI     XH,0F3h
        LDI     XL,0A2h
        JMP     rt_b_fn
rt_b_acs:
        LDI     XH,0F4h
        LDI     XL,92h
        JMP     rt_b_fn
rt_b_atn:
        LDI     XH,0F4h
        LDI     XL,96h
        JMP     rt_b_fn
rt_b_asn:
        LDI     XH,0F4h
        LDI     XL,9Ah
        JMP     rt_b_fn
rt_b_deg:
        LDI     XH,0F5h
        LDI     XL,31h
        JMP     rt_b_fn
rt_b_dms:
        LDI     XH,0F5h
        LDI     XL,64h
        JMP     rt_b_fn
rt_b_rnd:
        LDI     XH,0F5h
        LDI     XL,0DDh
        JMP     rt_b_fn

; The angle unit is in the display's symbols, bits 0 to 2 of 764Fh
rt_b_degree:
        LDI     XL,3                    ; DE G
        BCH     rt_b_angle
rt_b_radian:
        LDI     XL,4                    ; RAD
        BCH     rt_b_angle
rt_b_grad:
        LDI     XL,6                    ; G RAD
rt_b_angle:
        LDA     (764Fh)
        ANI     A,0F8h
        REC
        ADC     XL
        STA     (764Fh)
        RTN
