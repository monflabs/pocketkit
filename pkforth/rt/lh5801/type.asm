;! provides: rt_type rt_typer
;! needs: rt_emit
; TYPE ( addr u -- ) through EMIT, which keeps X, Y and U.
rt_type:
        DEC     U
        LDE     U
        STA     XL
        LDA     (U)
        STA     XH
        SJP     rt_typer
        DEC     U
        LDE     U
        STA     YL
        LDA     (U)
        STA     YH
        RTN

; TYPE with its operands in registers: X = addr, Y = u.
rt_typer:
        LDA     YL
        BZR     rt_typer_1
        LDA     YH
        BZS     rt_typer_2
rt_typer_1:
        LIN     X
        SJP     rt_emit
        DEC     Y
        BCH     rt_typer
rt_typer_2:
        RTN
