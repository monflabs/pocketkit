;! provides: rt_fslash
;! needs: rt_fargs2 rt_fret rt_fpack rt_funpk rt_fnan
; F/ ( r1 r2 -- r3 ), IEEE 754 binary32.
rt_fslash:
        call    rt_fargs2
        mov     di,dx
        xor     di,bx
        push    di                      ; the sign of the result
        and     dh,7Fh
        and     bh,7Fh
        cmp     dx,7F80h
        jb      rt_fslash_1
        ja      rt_fslash_nan
        test    ax,ax
        jne     rt_fslash_nan
rt_fslash_1:
        cmp     bx,7F80h
        jb      rt_fslash_2
        ja      rt_fslash_nan
        test    cx,cx
        jne     rt_fslash_nan
        cmp     dx,7F80h
        je      rt_fslash_nan           ; inf / inf
rt_fslash_zero:
        xor     dx,dx                   ; finite / inf
        xor     ax,ax
rt_fslash_sign:
        pop     di
        and     di,8000h
        or      dx,di
        jmp     rt_fret
rt_fslash_nan:
        pop     di
        call    rt_fnan
        jmp     rt_fret
rt_fslash_2:
        cmp     dx,7F80h
        je      rt_fslash_inf           ; inf / finite
        mov     di,dx
        or      di,ax                   ; Z: a is zero
        mov     di,bx
        jne     rt_fslash_3
        or      di,cx
        je      rt_fslash_nan           ; 0 / 0
        jmp     rt_fslash_zero
rt_fslash_3:
        or      di,cx
        jne     rt_fslash_4
rt_fslash_inf:
        mov     dx,7F80h
        xor     ax,ax
        jmp     rt_fslash_sign
rt_fslash_4:
        push    bx
        push    cx
        call    rt_funpk
        mov     dh,dl                   ; A = ma << 7
        mov     dl,ah
        mov     ah,al
        xor     al,al
        shr     dx,1
        rcr     ax,1
        pop     cx
        pop     bx
        push    di
        push    ax
        push    dx
        mov     dx,bx
        mov     ax,cx
        call    rt_funpk
        mov     bh,dl                   ; BX:CX = B = mb << 8: its top bit is 1, and A < B
        mov     bl,ah
        mov     ch,al
        xor     cl,cl
        pop     dx
        pop     ax
        pop     bp
        sub     bp,di
        push    bp                      ; ea - eb
        call    rt_fslash_q             ; the quotient, 32 bits: A / B * 2^32
        push    di
        call    rt_fslash_q
        or      dx,ax                   ; the remainder
        pop     dx
        mov     ax,di
        je      rt_fslash_5             ; (pop and mov keep the flags)
        or      al,1                    ; sticky
rt_fslash_5:
        pop     di
        add     di,127
        pop     bp
        call    rt_fpack
        jmp     rt_fret
; DX:AX = R, below BX:CX = B, its top bit 1 -> DI = R * 2^16 / B, DX:AX = the remainder.
; The digit is found from B's high word, then corrected (at most twice). Changes BP.
rt_fslash_q:
        cmp     dx,bx
        jae     rt_fslash_q3
        div     bx
        call    rt_fslash_q2
        jnc     rt_fslash_q1
rt_fslash_q0:
        dec     di
        add     ax,cx
        adc     dx,bx
        jnc     rt_fslash_q0
rt_fslash_q1:
        ret
rt_fslash_q2:                           ; DX:AX = (DX * 2^16) - AX * CX, DI = AX; C: below 0
        mov     di,ax
        mov     bp,dx
        mul     cx
        neg     ax
        sbb     bp,dx
        mov     dx,bp
        ret
rt_fslash_q3:                           ; the high words are equal: the digit FFFFh at most
        mov     dx,ax
        mov     ax,-1
        add     dx,bx
        jc      rt_fslash_q2            ; its remainder is large enough: no correction
        call    rt_fslash_q2
        jc      rt_fslash_q0
        ret
