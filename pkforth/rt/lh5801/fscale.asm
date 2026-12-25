;! provides: rt_fscale
;! needs: rt_fshl4
; F.SCALE ( r n -- ud flag ), for REPRESENT: |r| * 10^n rounded to the nearest, ties to even,
; and true if it was rounded up; 2^32 or more gives 2^32-1 and false. The steps of
; f32_scale10() in src/fmath.c, on the same 36-byte number, here high byte first (rt_fzb:
; byte 35 - i is f32_scale10()'s byte i): m * 2^(e2+n+152), times or divided by 125 and 5,
; then rounded at rt_fzb+16 (2^152). Two shortcuts that change no result: a multiplication
; starts at m's lowest byte (the bytes under it stay 0) and stops at rt_fzb+9 (2^208: the
; number is under 2^214); a division stops at rt_fzb+17 (2^144), as the quotient's bytes
; from there up do not depend on the bytes under them, which only make the sticky bit, with
; the remainder.
; Y = n, (U-2) r's high cell, (U-4) its low cell (high byte first). ud replaces r, and Y = the
; flag. Changes A, X and Y; keeps U.
rt_fscale:
        LDA     YH                      ; n, kept between -64 and 64
        BII     A,80h
        BZR     rt_fscale_neg
        CPI     A,0
        BZR     rt_fscale_big
        LDA     YL
        CPI     A,65
        BCR     rt_fscale_n
rt_fscale_big:
        LDI     A,64
        BCH     rt_fscale_n
rt_fscale_neg:
        CPI     A,0FFh
        BZR     rt_fscale_small
        LDA     YL
        CPI     A,0C0h
        BCS     rt_fscale_n
rt_fscale_small:
        LDI     A,0C0h
rt_fscale_n:
        STA     (rt_fzn)
        LDI     XH,rt_fzb >> 8          ; B := 0, and the sticky bit
        LDI     XL,rt_fzb & $FF
        LDI     YL,36
        LDI     A,0
rt_fscale_clr:
        SIN     X
        DEC     YL
        BZR     rt_fscale_clr
        STA     (rt_fzs)
        LDX     U                       ; the float: (U-2) and (U-1), then (U-4) and (U-3)
        DEC     X
        LDE     X
        STA     (rt_fzm)
        SHL                             ; C = the exponent's low bit
        LDE     X
        ROL
        STA     (rt_fze)                ; the exponent field
        LDE     X
        STA     (rt_fzm+2)
        LDA     (X)
        STA     (rt_fzm+1)
        ANI     (rt_fzm),7Fh
        LDA     (rt_fze)
        BZS     rt_fscale_sub
        ORI     (rt_fzm),80h
        BCH     rt_fscale_e
rt_fscale_sub:
        LDA     (rt_fzm)
        ORA     (rt_fzm+1)
        ORA     (rt_fzm+2)
        BZS     rt_fscale_zero
        LDI     A,1                     ; a subnormal number: the exponent of the field 1
        STA     (rt_fze)
rt_fscale_e:
        LDI     YH,0                    ; Y = t = field - 150 + n = e2 + n
        LDA     (rt_fzn)
        BII     A,80h
        BZS     rt_fscale_1
        LDI     YH,0FFh
rt_fscale_1:
        REC
        ADC     (rt_fze)
        STA     YL
        LDA     YH
        ADI     A,0
        STA     YH
        SEC
        LDA     YL
        SBI     A,150
        STA     YL
        LDA     YH
        SBI     A,0
        STA     YH
        LDA     (rt_fzn)                ; n >= 0 and t >= 32: 2^32 or more
        BII     A,80h
        BZR     rt_fscale_s
        LDA     YH
        BII     A,80h
        BZR     rt_fscale_s
        CPI     A,0
        BZR     rt_fscale_sat
        LDA     YL
        CPI     A,32
        BCS     rt_fscale_sat
rt_fscale_s:
        LDA     YL                      ; Y = s = t + 152
        REC
        ADI     A,152
        STA     YL
        LDA     YH
        ADI     A,0
        STA     YH
        BII     A,80h
        BZR     rt_fscale_zero          ; s < 0: less than 1/2
        LDA     YL
        ANI     A,7
        STA     (rt_fzx)                ; s mod 8
        LDA     YL
        SHR
        SHR
        SHR
        STA     (rt_fzo)
        LDA     YH
        BZS     rt_fscale_2
        LDA     (rt_fzo)
        ORI     A,20h
        STA     (rt_fzo)
rt_fscale_2:
        LDI     A,32                    ; rt_fzo = 32 - s / 8: m's first byte at rt_fzb + rt_fzo
        SEC
        SBC     (rt_fzo)
        STA     (rt_fzo)
        LDI     A,0
        STA     (rt_fzv)
        LDA     (rt_fzm)
        STA     (rt_fzv+1)
        LDA     (rt_fzm+1)
        STA     (rt_fzv+2)
        LDA     (rt_fzm+2)
        STA     (rt_fzv+3)
        LDA     (rt_fzx)
        BZS     rt_fscale_put
rt_fscale_shl:
        LDI     XH,rt_fzv+3 >> 8
        LDI     XL,rt_fzv+3 & $FF
        SJP     rt_fshl4
        LDA     (rt_fzx)
        DEC     A
        STA     (rt_fzx)
        BZR     rt_fscale_shl
rt_fscale_put:
        LDI     XH,rt_fzb >> 8
        LDI     XL,rt_fzb & $FF
        LDA     (rt_fzo)
        ADR     X
        LDA     (rt_fzv)
        SIN     X
        LDA     (rt_fzv+1)
        SIN     X
        LDA     (rt_fzv+2)
        SIN     X
        LDA     (rt_fzv+3)
        STA     (X)
        LDA     (rt_fzn)                ; |n|: the factors of 5 still to do
        BII     A,80h
        BZS     rt_fscale_k
        EAI     0FFh
        INC     A
rt_fscale_k:
        STA     (rt_fzk)
rt_fscale_pass:
        LDA     (rt_fzk)
        BZS     rt_fscale_done
        CPI     A,3
        BCR     rt_fscale_k1
        SBI     A,3
        STA     (rt_fzk)
        LDI     A,125
        STA     (rt_fzd)
        LDI     A,3
        STA     (rt_fzt)
        BCH     rt_fscale_3
rt_fscale_k1:
        DEC     A
        STA     (rt_fzk)
        LDI     A,5
        STA     (rt_fzd)
        LDI     A,1
        STA     (rt_fzt)
rt_fscale_3:
        LDA     (rt_fzn)
        BII     A,80h
        BZR     rt_fscale_div
        LDI     XH,rt_fzb+3 >> 8        ; B := B * 5^t, from m's lowest byte up to rt_fzb+9
        LDI     XL,rt_fzb+3 & $FF
        LDA     (rt_fzo)
        ADR     X
        LDA     (rt_fzo)
        SEC
        SBI     A,5
        STA     YL
        LDI     A,0
        STA     (rt_fzc)
rt_fscale_mb:
        LDA     (X)                     ; rt_fzh:rt_fzl = the byte * 5^t
        STA     (rt_fzl)
        LDI     A,0
        STA     (rt_fzh)
        LDA     (rt_fzt)
        STA     (rt_fzq)
rt_fscale_m5:
        LDA     (rt_fzl)
        STA     (rt_fzl2)
        LDA     (rt_fzh)
        STA     (rt_fzh2)
        LDA     (rt_fzl)
        SHL
        STA     (rt_fzl)
        LDA     (rt_fzh)
        ROL
        STA     (rt_fzh)
        LDA     (rt_fzl)
        SHL
        STA     (rt_fzl)
        LDA     (rt_fzh)
        ROL
        STA     (rt_fzh)
        LDA     (rt_fzl)
        REC
        ADC     (rt_fzl2)
        STA     (rt_fzl)
        LDA     (rt_fzh)
        ADC     (rt_fzh2)
        STA     (rt_fzh)
        LDA     (rt_fzq)
        DEC     A
        STA     (rt_fzq)
        BZR     rt_fscale_m5
        LDA     (rt_fzl)                ; + the carry
        REC
        ADC     (rt_fzc)
        SDE     X
        LDA     (rt_fzh)
        ADI     A,0
        STA     (rt_fzc)
        DEC     YL
        BZR     rt_fscale_mb
        SJP     rt_fscale_top
        BZR     rt_fscale_sat
        BCH     rt_fscale_pass
rt_fscale_div:
        LDI     XH,rt_fzb >> 8          ; B := B / d, from the top down to rt_fzb+17: YH the
        LDI     XL,rt_fzb & $FF         ; remainder, YL the count
        LDI     YL,18
        LDI     YH,0
rt_fscale_dz:
        LDA     (X)                     ; the 0 bytes on top stay 0
        BZR     rt_fscale_db
        INC     X
        DEC     YL
        BZR     rt_fscale_dz
        BCH     rt_fscale_pass
rt_fscale_db:
        LDI     A,8
        STA     (rt_fzq)
rt_fscale_dbit:
        LDA     (X)
        SHL
        STA     (X)
        LDA     YH
        ROL                             ; 2 * YH + 1 < 256: YH < d <= 125
        CPA     (rt_fzd)
        BCR     rt_fscale_dn
        SBC     (rt_fzd)
        ORI     (X),1
rt_fscale_dn:
        STA     YH
        LDA     (rt_fzq)
        DEC     A
        STA     (rt_fzq)
        BZR     rt_fscale_dbit
        INC     X
        DEC     YL
        BZR     rt_fscale_db
        LDA     YH
        BZS     rt_fscale_pass
        STA     (rt_fzs)
        BCH     rt_fscale_pass
rt_fscale_done:
        SJP     rt_fscale_top
        BZR     rt_fscale_sat
        LDI     XH,rt_fzb+18 >> 8       ; the bits under the half, or the sticky bit
        LDI     XL,rt_fzb+18 & $FF
        LDI     YL,18
        LDA     (rt_fzb+17)
        ANI     A,7Fh
        ORA     (rt_fzs)
rt_fscale_r:
        ORA     (X)
        INC     X
        DEC     YL
        BZR     rt_fscale_r
        STA     (rt_fzs)
        LDA     (rt_fzb+17)             ; the half
        BII     A,80h
        BZS     rt_fscale_down
        LDA     (rt_fzs)
        BZR     rt_fscale_up            ; more than a half
        LDA     (rt_fzb+16)
        BII     A,1
        BZS     rt_fscale_down          ; a half, and the integer even
rt_fscale_up:
        SEC
        LDA     (rt_fzb+16)
        ADI     A,0
        STA     (rt_fzb+16)
        LDA     (rt_fzb+15)
        ADI     A,0
        STA     (rt_fzb+15)
        LDA     (rt_fzb+14)
        ADI     A,0
        STA     (rt_fzb+14)
        LDA     (rt_fzb+13)
        ADI     A,0
        STA     (rt_fzb+13)
        BCS     rt_fscale_sat           ; it was 2^32-1
        LDI     YH,0FFh
        LDI     YL,0FFh
        BCH     rt_fscale_out
rt_fscale_sat:
        LDI     A,0FFh
        BCH     rt_fscale_fill
rt_fscale_zero:
        LDI     A,0
rt_fscale_fill:
        STA     (rt_fzb+13)
        STA     (rt_fzb+14)
        STA     (rt_fzb+15)
        STA     (rt_fzb+16)
rt_fscale_down:
        LDI     YH,0
        LDI     YL,0
rt_fscale_out:                          ; rt_fzb+13 to +16 replace r, Y = the flag
        LDX     U
        DEC     X
        LDA     (rt_fzb+14)
        SDE     X
        LDA     (rt_fzb+13)
        SDE     X
        LDA     (rt_fzb+16)
        SDE     X
        LDA     (rt_fzb+15)
        STA     (X)
        RTN
rt_fscale_top:                          ; Z clear: a byte at 2^184 or above is not 0
        LDI     XH,rt_fzb >> 8
        LDI     XL,rt_fzb & $FF
        LDI     YL,13
        LDI     A,0
rt_fscale_t:
        ORA     (X)
        INC     X
        DEC     YL
        BZR     rt_fscale_t
        CPI     A,0
        RTN
rt_fzb: .block  36
rt_fzn: .block  1                       ; n, between -64 and 64
rt_fzk: .block  1                       ; the factors of 5 still to do
rt_fzd: .block  1                       ; the divisor of a pass: 125 or 5
rt_fzt: .block  1                       ; a pass's factors of 5: 3 or 1
rt_fzs: .block  1                       ; the sticky bit
rt_fze: .block  1                       ; the exponent field
rt_fzm: .block  3                       ; m
rt_fzv: .block  4                       ; m * 2^(s mod 8)
rt_fzx: .block  1                       ; s mod 8
rt_fzo: .block  1                       ; m's first byte in rt_fzb
rt_fzc: .block  1                       ; a multiplication's carry
rt_fzq: .block  1                       ; a count
rt_fzl: .block  1                       ; a byte times 5^t
rt_fzh: .block  1
rt_fzl2: .block 1
rt_fzh2: .block 1
