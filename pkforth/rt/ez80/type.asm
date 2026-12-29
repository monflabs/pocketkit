;! provides: rt_type rt_typer
;! needs: rt_emit
; TYPE ( addr n -- ) through EMIT, which keeps every register.
rt_type:
        ex      de, hl
        ld      iy, (ix+0)
        ld      hl, (ix+3)
        lea     ix, ix+6
; TYPE with its operands in registers: IY = addr, DE = n. Keeps HL and BC.
rt_typer:
        push    hl
        or      a
        sbc     hl, hl
        adc     hl, de                  ; n = 0?
        pop     hl
        ret     z
        ld      a, (iy+0)
        call    rt_emit
        inc     iy
        dec     de
        jr      rt_typer
