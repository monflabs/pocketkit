;! provides: rt_fstar
;! needs: rt_fargs2 rt_fret rt_fpack rt_funpk rt_fnan
; F* ( r1 r2 -- r3 ), IEEE 754 binary32.
rt_fstar:
        call    rt_fargs2
        mov     di,dx
        xor     di,bx
        push    di                      ; the sign of the result
        and     dh,7Fh
        and     bh,7Fh
        cmp     dx,7F80h
        jb      rt_fstar_1
        ja      rt_fstar_nan
        test    ax,ax
        jne     rt_fstar_nan
rt_fstar_1:
        cmp     bx,7F80h
        jb      rt_fstar_2
        ja      rt_fstar_nan
        test    cx,cx
        jne     rt_fstar_nan
        mov     di,dx                   ; b infinite: inf * 0 is NaN
        or      di,ax
        je      rt_fstar_nan
rt_fstar_inf:
        mov     dx,7F80h
        xor     ax,ax
rt_fstar_sign:
        pop     di
        and     di,8000h
        or      dx,di
        jmp     rt_fret
rt_fstar_nan:
        pop     di
        call    rt_fnan
        jmp     rt_fret
rt_fstar_2:
        mov     di,bx
        or      di,cx
        jne     rt_fstar_3
        cmp     dx,7F80h                ; b zero
        je      rt_fstar_nan
rt_fstar_zero:
        xor     dx,dx
        xor     ax,ax
        jmp     rt_fstar_sign
rt_fstar_3:
        cmp     dx,7F80h
        je      rt_fstar_inf
        mov     di,dx
        or      di,ax
        je      rt_fstar_zero
        push    bx
        push    cx
        call    rt_funpk
        pop     cx
        pop     bx
        push    di
        push    ax
        push    dx
        mov     dx,bx
        mov     ax,cx
        call    rt_funpk
        pop     bx
        pop     cx                      ; BX:CX = ma, DX:AX = mb
        pop     bp
        add     di,bp                   ; ea + eb
        push    di
        ; the 48-bit product, >> 16 in CX:DI, and a sticky bit for the 16 bits below
        mov     bp,ax
        push    dx
        mul     cx                      ; ma.low * mb.low
        mov     di,dx
        pop     dx
        push    ax                      ; the low 16 bits
        mov     ax,dx
        push    ax
        mul     cx                      ; + mb.high * ma.low
        add     di,ax
        adc     dx,0
        mov     cx,dx
        mov     ax,bx
        mul     bp                      ; + ma.high * mb.low
        add     di,ax
        adc     cx,dx
        pop     ax
        mul     bl                      ; + high * high << 16
        add     cx,ax
        mov     dx,cx
        pop     ax
        test    ax,ax
        mov     ax,di
        je      rt_fstar_4
        or      al,1
rt_fstar_4:
        pop     di
        sub     di,126
        pop     bp
        call    rt_fpack
        jmp     rt_fret
