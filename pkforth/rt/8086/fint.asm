;! provides: rt_ftrunc rt_floor rt_fround
;! needs: rt_fnan rt_fret
; FTRUNC FLOOR FROUND ( r1 -- r2 ): to an integer value toward zero, down, and to the
; nearest (ties to even). Infinities and zeros stay as they are; NaN gives NaN.
rt_ftrunc:
        mov     cx,0
        jmp     rt_fint
rt_floor:
        mov     cx,1
        jmp     rt_fint
rt_fround:
        mov     cx,2
rt_fint:
        mov     dx,bx                   ; DX:AX = a
        mov     ax,[si]
        mov     di,dx
        and     di,7FFFh
        cmp     di,7F80h
        jb      rt_fint_1
        ja      rt_fint_nan
        test    ax,ax
        jne     rt_fint_nan
rt_fint_ret:                            ; a itself (infinite, or an integer already)
        mov     bx,dx
        ret
rt_fint_nan:
        call    rt_fnan
        jmp     rt_fret
rt_fint_1:
        mov     bx,di
        shl     bx,1
        mov     bl,bh
        xor     bh,bh                   ; the exponent field
        cmp     bx,150
        jae     rt_fint_ret
        cmp     bx,127
        jae     rt_fint_frac
        or      di,ax                   ; |a| < 1
        je      rt_fint_ret             ; zero
        cmp     cx,1
        jb      rt_fint_zero
        jne     rt_fint_2
        test    dx,dx                   ; FLOOR: -1 when negative
        jns     rt_fint_zero
        jmp     rt_fint_one
rt_fint_2:
        cmp     bx,126
        jne     rt_fint_zero            ; FROUND: below 0.5
        mov     di,dx
        and     di,7Fh
        or      di,ax
        je      rt_fint_zero            ; 0.5 exactly: to 0, the even one
rt_fint_one:
        and     dx,8000h
        or      dx,3F80h
        xor     ax,ax
        jmp     rt_fret
rt_fint_zero:
        and     dx,8000h
        xor     ax,ax
        jmp     rt_fret
rt_fint_frac:
        mov     [rt_fint_mode],cx
        mov     cx,150
        sub     cx,bx                   ; the bits of the fraction: 1-23
        mov     di,1
        cmp     cl,16
        jb      rt_fint_3
        sub     cl,16
        shl     di,cl
        dec     di
        mov     bx,di
        mov     cx,-1
        jmp     rt_fint_4
rt_fint_3:
        shl     di,cl
        dec     di
        xor     bx,bx
        mov     cx,di
rt_fint_4:                              ; BX:CX = the mask of the fraction
        mov     di,dx
        and     di,bx
        mov     bp,ax
        and     bp,cx                   ; DI:BP = the fraction
        push    di
        or      di,bp
        pop     di
        je      rt_fint_ret
        cmp     word [rt_fint_mode],1
        jb      rt_fint_down
        jne     rt_fint_5
        test    dx,dx                   ; FLOOR: up in magnitude when negative
        js      rt_fint_up
        jmp     rt_fint_down
rt_fint_5:
        add     bp,bp                   ; twice the fraction, less the mask: 1 for a half
        adc     di,di
        sub     bp,cx
        sbb     di,bx
        js      rt_fint_down
        jne     rt_fint_up
        cmp     bp,1
        jb      rt_fint_down
        ja      rt_fint_up
        mov     di,cx                   ; half: to even
        mov     bp,bx
        add     di,1
        adc     bp,0                    ; the unit
        and     di,ax
        and     bp,dx
        or      di,bp
        je      rt_fint_down
rt_fint_up:
        or      ax,cx                   ; the fraction's bits set, plus 1
        or      dx,bx
        add     ax,1
        adc     dx,0
        jmp     rt_fret
rt_fint_down:
        not     cx
        not     bx
        and     ax,cx
        and     dx,bx
        jmp     rt_fret
rt_fint_mode: dw 0
