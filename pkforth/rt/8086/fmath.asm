;! provides: rt_fargs2 rt_fret rt_fpack rt_funpk rt_fnan
;! needs:
; IEEE 754 binary32 on the 8086: what the float routines share. A float is two cells on the
; data stack, its high 16 bits on top (BX), its low 16 bits under them. The routines work on
; it in DX:AX. They may change every register but SI, which follows the stack.
; rt_fargs2: r1 r2 on the data stack -> DX:AX = r1, BX:CX = r2, the two floats' cells popped
;   but one (the result's low cell goes at [si]).
; rt_fret: DX:AX -> the float in BX and [si].
; rt_fpack: DX:AX = m (not 0), DI = e, BP = the sign (bit 15) -> DX:AX = the float
;   sign * m / 2^31 * 2^(e-127), rounded to the nearest (ties to even): infinite when too
;   large, subnormal or zero when too small. Changes BX and CX.
; rt_funpk: DX:AX = a finite float, not zero, its sign clear -> DX:AX = its significand (bit 23
;   set) and DI = its exponent, a = DX:AX * 2^(DI-150) (DI below 1 for a subnormal number).
;   Changes CX.
; rt_fnan: DX:AX = the NaN (7FC00000h).
rt_fargs2:
        mov     cx,[si]                 ; r2 in BX:CX
        mov     dx,[si+2]
        mov     ax,[si+4]
        add     si,4
        ret
rt_fret:
        mov     bx,dx
        mov     [si],ax
        ret
rt_fnan:
        mov     dx,7FC0h
        xor     ax,ax
        ret

rt_fpack:
        test    dx,dx
        js      rt_fpack_2
        jne     rt_fpack_1
        mov     dx,ax                   ; 16 places at once
        xor     ax,ax
        sub     di,16
        test    dx,dx
        js      rt_fpack_2
rt_fpack_1:
        dec     di                      ; up to bit 31
        add     ax,ax
        adc     dx,dx
        jns     rt_fpack_1
rt_fpack_2:
        cmp     di,255
        jge     rt_fpack_inf
        test    di,di
        jg      rt_fpack_5
        mov     cx,1                    ; below the normal range: shift right 1 - e
        sub     cx,di
        mov     di,1
        cmp     cx,32
        jae     rt_fpack_tiny
        xor     bx,bx
rt_fpack_3:
        shr     dx,1
        rcr     ax,1
        jnc     rt_fpack_4
        inc     bx                      ; a bit was lost
rt_fpack_4:
        loop    rt_fpack_3
        test    bx,bx
        je      rt_fpack_5
        or      al,1                    ; sticky
        jmp     rt_fpack_5
rt_fpack_tiny:
        xor     dx,dx
        mov     ax,1
rt_fpack_5:
        mov     cl,al                   ; the 8 bits under the significand
        mov     al,ah
        mov     ah,dl
        mov     dl,dh
        xor     dh,dh
        cmp     cl,80h
        jb      rt_fpack_7
        ja      rt_fpack_6
        test    al,1                    ; half: to even
        je      rt_fpack_7
rt_fpack_6:
        add     ax,1
        adc     dx,0
rt_fpack_7:
        dec     di                      ; bit 23 of the significand adds 1 to the exponent
        mov     cx,di
        mov     ch,cl                   ; the exponent << 7
        xor     cl,cl
        shr     cx,1
        add     dx,cx
rt_fpack_8:
        and     bp,8000h
        or      dx,bp
        ret
rt_fpack_inf:
        mov     dx,7F80h
        xor     ax,ax
        jmp     rt_fpack_8

rt_funpk:
        mov     cx,dx
        shl     cx,1
        mov     cl,ch
        xor     ch,ch                   ; the exponent field
        mov     di,cx
        and     dx,7Fh
        jcxz    rt_funpk_1
        or      dl,80h
        ret
rt_funpk_1:
        inc     di                      ; subnormal: normalise
rt_funpk_2:
        add     ax,ax
        adc     dx,dx
        dec     di
        test    dl,80h
        je      rt_funpk_2
        ret
