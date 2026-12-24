;! provides: rt_true rt_false rt_takenos rt_negy rt_negnos rt_eq rt_ne rt_lt rt_gt rt_ult rt_ugt rt_zeq rt_zne rt_zlt rt_zgt rt_within rt_max rt_min rt_umax rt_umin rt_abs
;! needs: rt_popx rt_t
; Comparisons, MAX MIN ABS. A subtraction of 16 bits through A leaves C (1: no borrow) and V
; (signed overflow); the sign is bit 7 of the high byte. Signed a < b: the sign of a - b,
; inverted when V is set. LDA, LDE, INC X and DEC X keep C and V.

rt_true:
        LDI     YH,0FFh
        LDI     YL,0FFh
        RTN
rt_false:
        LDI     YH,0
        LDI     YL,0
        RTN
; Y = the second item, already popped (its bytes still at U)
rt_takenos:
        LDX     U
        LIN     X
        STA     YH
        LDA     (X)
        STA     YL
        RTN
; Y = -Y
rt_negy:
        LDI     A,0
        SEC
        SBC     YL
        STA     YL
        LDI     A,0
        SBC     YH
        STA     YH
        RTN
; the second item = -itself
rt_negnos:
        LDX     U
        DEC     X
        LDI     A,0
        SEC
        SBC     (X)
        STA     (X)
        DEC     X
        LDI     A,0
        SBC     (X)
        STA     (X)
        RTN

; = <>: ( a b -- f )
rt_eq:
        DEC     U
        LDE     U
        CPA     YL
        BZR     rt_false
        LDA     (U)
        CPA     YH
        BZR     rt_false
        BCH     rt_true
rt_ne:
        DEC     U
        LDE     U
        CPA     YL
        BZR     rt_true
        LDA     (U)
        CPA     YH
        BZR     rt_true
        BCH     rt_false

; < ( a b -- f ): a - b
rt_lt:
        DEC     U
        LDE     U
        SEC
        SBC     YL
        LDA     (U)
        SBC     YH
rt_lt_sign:                             ; A: the high byte of a - b; V
        BVS     rt_lt_1
        BII     A,80h
        BZR     rt_true
        BCH     rt_false
rt_lt_1:
        BII     A,80h
        BZR     rt_false
        BCH     rt_true
; > ( a b -- f ): b < a, b - a
rt_gt:
        DEC     U
        SEC
        LDA     YL
        SBC     (U)
        DEC     U
        LDA     YH
        SBC     (U)
        BCH     rt_lt_sign
; U< ( a b -- f )
rt_ult:
        DEC     U
        LDE     U
        SEC
        SBC     YL
        LDA     (U)
        SBC     YH
        BCR     rt_true
        BCH     rt_false
; U> ( a b -- f )
rt_ugt:
        DEC     U
        SEC
        LDA     YL
        SBC     (U)
        DEC     U
        LDA     YH
        SBC     (U)
        BCR     rt_true
        BCH     rt_false

; 0= 0<> 0< 0>
rt_zeq:
        LDA     YL
        BZR     rt_false
        LDA     YH
        BZR     rt_false
        BCH     rt_true
rt_zne:
        LDA     YL
        BZR     rt_true
        LDA     YH
        BZR     rt_true
        BCH     rt_false
rt_zlt:
        LDA     YH
        BII     A,80h
        BZR     rt_true
        BCH     rt_false
rt_zgt:
        LDA     YH
        BII     A,80h
        BZR     rt_false
        LDA     YL
        BZR     rt_true
        LDA     YH
        BZR     rt_true
        BCH     rt_false

; WITHIN ( n lo hi -- f ): (n - lo) U< (hi - lo)
rt_within:
        SJP     rt_popx                 ; X = lo
        DEC     U
        LDE     U
        STA     (rt_t+1)
        LDA     (U)
        STA     (rt_t)                  ; n
        SEC
        LDA     YL
        SBC     XL
        STA     YL
        LDA     YH
        SBC     XH
        STA     YH                      ; hi - lo
        SEC
        LDA     (rt_t+1)
        SBC     XL
        STA     (rt_t+1)
        LDA     (rt_t)
        SBC     XH
        STA     (rt_t)                  ; n - lo
        SEC
        LDA     (rt_t+1)
        SBC     YL
        LDA     (rt_t)
        SBC     YH
        BCR     rt_true
        BCH     rt_false

; MAX MIN UMAX UMIN ( a b -- x ): a - b, then keep b (Y) or take a
rt_max:
        DEC     U
        LDE     U
        SEC
        SBC     YL
        LDA     (U)
        SBC     YH
        BVS     rt_max_1
        BII     A,80h
        BZS     rt_takenos              ; a >= b
        RTN
rt_max_1:
        BII     A,80h
        BZR     rt_takenos
        RTN
rt_min:
        DEC     U
        LDE     U
        SEC
        SBC     YL
        LDA     (U)
        SBC     YH
        BVS     rt_min_1
        BII     A,80h
        BZR     rt_takenos              ; a < b
        RTN
rt_min_1:
        BII     A,80h
        BZS     rt_takenos
        RTN
rt_umax:
        DEC     U
        LDE     U
        SEC
        SBC     YL
        LDA     (U)
        SBC     YH
        BCS     rt_takenos
        RTN
rt_umin:
        DEC     U
        LDE     U
        SEC
        SBC     YL
        LDA     (U)
        SBC     YH
        BCR     rt_takenos
        RTN

; ABS
rt_abs:
        LDA     YH
        BII     A,80h
        BZR     rt_negy
        RTN
