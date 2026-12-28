;! provides: rt_dtof rt_ftod
;! needs: rt_fret rt_fpack rt_throw
; D>F ( d -- r ): rounded to the nearest. F>D ( r -- d ): toward zero; THROW -11 when r is
; NaN, infinite or out of the double's range.
rt_dtof:
        mov     dx,bx                   ; DX:AX = d
        mov     ax,[si]
        mov     bp,dx                   ; the sign
        test    dx,dx
        jns     rt_dtof_1
        neg     dx
        neg     ax
        sbb     dx,0
rt_dtof_1:
        mov     di,dx
        or      di,ax
        je      rt_dtof_zero            ; 0 is 0.0
        mov     di,158
        call    rt_fpack
        jmp     rt_fret
rt_dtof_zero:
        ret

rt_ftod:
        mov     dx,bx
        mov     ax,[si]
        mov     bp,dx                   ; the sign
        and     dh,7Fh
        mov     cx,dx
        shl     cx,1
        mov     cl,ch
        xor     ch,ch                   ; the exponent field
        cmp     cx,127
        jb      rt_ftod_zero
        cmp     cx,158
        ja      rt_ftod_err             ; 2^32 or more, infinite or NaN
        and     dx,7Fh
        or      dl,80h
        sub     cx,150
        jb      rt_ftod_right
        je      rt_ftod_3
rt_ftod_1:
        shl     ax,1
        rcl     dx,1
        loop    rt_ftod_1
        jmp     rt_ftod_3
rt_ftod_right:
        neg     cx
        cmp     cx,16
        jb      rt_ftod_2
        mov     ax,dx
        xor     dx,dx
        sub     cx,16
        je      rt_ftod_3
rt_ftod_2:
        shr     dx,1
        rcr     ax,1
        loop    rt_ftod_2
rt_ftod_3:
        test    dx,dx
        jns     rt_ftod_4
        test    bp,bp                   ; 2^31 or more: only -2^31 fits
        jns     rt_ftod_err
        cmp     dx,8000h
        jne     rt_ftod_err
        test    ax,ax
        jne     rt_ftod_err
        jmp     rt_fret
rt_ftod_4:
        test    bp,bp
        jns     rt_ftod_5
        neg     dx
        neg     ax
        sbb     dx,0
rt_ftod_5:
        jmp     rt_fret
rt_ftod_zero:
        xor     dx,dx
        xor     ax,ax
        jmp     rt_fret
rt_ftod_err:
        mov     bx,-11
        jmp     rt_throw
