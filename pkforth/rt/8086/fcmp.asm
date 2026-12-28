;! provides: rt_fcmp rt_fcmpd rt_fscmp
;! needs: rt_fargs2
; f32's comparison, IEEE 754: (FCMP) ( r1 r2 -- n ) and (FSCMP) ( a -- n ), n = -1, 0 or 1 as r1
; is below, equal to or above r2, 2 if one is a NaN (-0 equals 0).
; rt_fcmp: DX:AX = r1, BX:CX = r2 -> BX = n. Changes DI.
; rt_fcmpd: (FCMP) on the data stack.
; rt_fscmp: (FSCMP), BX = a, the cell that points at the float stack's top: r2 there, r1
; under it, both left in place.
rt_fcmpd:
        call    rt_fargs2
        inc     si
        inc     si
        jmp     rt_fcmp
rt_fscmp:
        mov     di,[bx]
        mov     bx,[di]
        mov     cx,[di+2]               ; r2
        mov     dx,[di+4]
        mov     ax,[di+6]               ; r1
rt_fcmp:
        mov     di,dx
        and     di,7FFFh
        cmp     di,7F80h
        jb      rt_fcmp_1
        ja      rt_fcmp_un
        test    ax,ax
        jne     rt_fcmp_un
rt_fcmp_1:
        mov     di,bx
        and     di,7FFFh
        cmp     di,7F80h
        jb      rt_fcmp_2
        ja      rt_fcmp_un
        test    cx,cx
        jne     rt_fcmp_un
rt_fcmp_2:
        mov     di,dx                   ; 0 = -0
        or      di,bx
        shl     di,1
        or      di,ax
        or      di,cx
        je      rt_fcmp_eq
        mov     di,dx
        xor     di,bx
        js      rt_fcmp_sign            ; of different signs
        cmp     dx,bx
        jne     rt_fcmp_3
        cmp     ax,cx
        je      rt_fcmp_eq
rt_fcmp_3:
        sbb     bx,bx                   ; -1 if |r1| < |r2|, else 0
        add     bx,bx
        inc     bx                      ; -1 or 1
        test    dx,dx
        jns     rt_fcmp_ret
        neg     bx                      ; both negative
rt_fcmp_ret:
        ret
rt_fcmp_sign:
        mov     bx,1
        test    dx,dx
        jns     rt_fcmp_ret
        neg     bx
        ret
rt_fcmp_eq:
        xor     bx,bx
        ret
rt_fcmp_un:
        mov     bx,2
        ret
