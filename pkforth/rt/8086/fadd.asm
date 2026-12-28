;! provides: rt_fplus rt_fminus rt_fadd
;! needs: rt_fargs2 rt_fret rt_fpack rt_funpk rt_fnan
; F+ and F- ( r1 r2 -- r3 ), and rt_fadd: DX:AX = DX:AX + BX:CX, IEEE 754 binary32.
rt_fminus:
        call    rt_fargs2
        xor     bh,80h
        jmp     rt_fplus_1
rt_fplus:
        call    rt_fargs2
rt_fplus_1:
        call    rt_fadd
        jmp     rt_fret

rt_fadd:
        mov     di,dx
        and     di,7FFFh                ; DI:AX = |a|
        mov     bp,bx
        and     bp,7FFFh                ; BP:CX = |b|
        cmp     di,7F80h
        jb      rt_fadd_1
        ja      rt_fadd_nan
        test    ax,ax
        jne     rt_fadd_nan
rt_fadd_1:
        cmp     bp,7F80h
        jb      rt_fadd_2
        ja      rt_fadd_nan
        test    cx,cx
        jne     rt_fadd_nan
        cmp     di,7F80h                ; b infinite
        jne     rt_fadd_retb
        mov     di,dx
        xor     di,bx
        js      rt_fadd_nan             ; inf - inf
rt_fadd_retb:
        mov     dx,bx
        mov     ax,cx
rt_fadd_ret:
        ret
rt_fadd_nan:
        jmp     rt_fnan
rt_fadd_azero:
        or      bp,cx
        jne     rt_fadd_retb
        and     dx,bx                   ; -0 + -0 = -0, else +0
        ret
rt_fadd_2:
        cmp     di,7F80h
        je      rt_fadd_ret             ; a infinite, b finite
        test    di,di
        jne     rt_fadd_3
        test    ax,ax
        je      rt_fadd_azero
rt_fadd_3:
        test    bp,bp
        jne     rt_fadd_4
        jcxz    rt_fadd_ret             ; b zero: a
rt_fadd_4:
        cmp     di,bp
        ja      rt_fadd_6
        jb      rt_fadd_5
        cmp     ax,cx
        jae     rt_fadd_6
rt_fadd_5:
        xchg    dx,bx                   ; a: the larger magnitude
        xchg    ax,cx
rt_fadd_6:
        mov     bp,dx                   ; the sign of the result, and bit 0: subtract
        and     bp,8000h
        mov     di,dx
        xor     di,bx
        jns     rt_fadd_7
        inc     bp
rt_fadd_7:
        push    bp
        push    bx
        push    cx
        and     dh,7Fh
        call    rt_funpk
        call    rt_fadd_shl7
        pop     cx
        pop     bx
        push    ax
        push    dx
        push    di
        mov     dx,bx
        mov     ax,cx
        and     dh,7Fh
        call    rt_funpk
        call    rt_fadd_shl7
        pop     bp                      ; ea
        mov     cx,bp
        sub     cx,di                   ; d = ea - eb
        je      rt_fadd_11
        cmp     cx,31
        jb      rt_fadd_8
        mov     ax,1                    ; only a sticky bit left of b
        xor     dx,dx
        jmp     rt_fadd_11
rt_fadd_8:
        cmp     cx,16
        jb      rt_fadd_10
        sub     cx,16
        test    ax,ax
        mov     ax,dx
        mov     dx,0
        je      rt_fadd_10
        or      al,1                    ; sticky
rt_fadd_10:
        mov     di,ax                   ; DX:AX >> CL (0-15)
        mov     bx,dx
        shr     ax,cl
        shr     dx,cl
        neg     cl
        add     cl,16
        shl     bx,cl
        or      ax,bx
        shl     di,cl                   ; the bits shifted out
        test    di,di
        je      rt_fadd_11
        or      al,1
rt_fadd_11:
        mov     bx,dx
        mov     cx,ax                   ; BX:CX = b
        mov     di,bp
        pop     dx
        pop     ax                      ; DX:AX = a
        pop     bp
        inc     di
        test    bp,1
        jne     rt_fadd_12
        add     ax,cx
        adc     dx,bx
        jmp     rt_fpack
rt_fadd_12:
        sub     ax,cx
        sbb     dx,bx
        mov     bx,dx
        or      bx,ax
        je      rt_fadd_zero            ; x - x = +0
        jmp     rt_fpack
rt_fadd_zero:
        ret
rt_fadd_shl7:                           ; DX:AX << 7: the leading bit from 23 to 30
        mov     dh,dl
        mov     dl,ah
        mov     ah,al
        xor     al,al
        shr     dx,1
        rcr     ax,1
        ret
