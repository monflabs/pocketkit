;! provides: rt_type rt_typer
;! needs: rt_emit
; TYPE ( addr u -- ) through EMIT, which keeps every register but AX and ES.
rt_type:
        mov     bp,bx
        lodsw
        mov     bx,ax
        lodsw
        xchg    ax,bx
; TYPE with its operands in registers: AX = addr, BP = u. Keeps BX, CX, DX and DI.
rt_typer:
        push    di
        mov     di,ax
        or      bp,bp
        jz      rt_typer_2
rt_typer_1:
        mov     al,[di]
        inc     di
        call    rt_emit
        dec     bp
        jnz     rt_typer_1
rt_typer_2:
        pop     di
        ret
