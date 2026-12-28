;! provides: rt_nadd rt_nsub rt_nmuls rt_nmuladd rt_nmulsub rt_nshl rt_nshr rt_ncmp rt_ndivs rt_clz
;! needs:
; --float f64's inner arithmetic (lib/float/f64.fs): the primitives (N+) (N-) (N*S) (N*+) (N*-)
; (NSHL) (NSHR) (NCMP) (N/S) (CLZ) of src/ir/prims.h, whose meaning src/front/eval.c gives. A
; number is n limbs of 16 bits, the lowest first, each a cell. BX = the TOS, [si] the cell
; under it, [si+2] the next...; the result in BX. LOOP, INC, DEC and the moves keep the carry
; that ADC and SBB pass from limb to limb.

; (N+) ( a b n -- c ): a := a + b, the carry out
rt_nadd:
        mov     cx,bx
        mov     di,[si+2]               ; a
        mov     bp,si
        mov     si,[si]                 ; b
        xor     bx,bx                   ; (and the carry)
rt_nadd_1:
        lodsw
        adc     [di],ax
        inc     di
        inc     di
        loop    rt_nadd_1
        adc     bx,bx
        lea     si,[bp+4]
        ret

; (N-) ( a b n -- c ): a := a - b, 1 if it borrowed
rt_nsub:
        mov     cx,bx
        mov     di,[si+2]               ; a
        mov     bp,si
        mov     si,[si]                 ; b
        xor     bx,bx
rt_nsub_1:
        lodsw
        sbb     [di],ax
        inc     di
        inc     di
        loop    rt_nsub_1
        adc     bx,bx
        lea     si,[bp+4]
        ret

; (N*S) ( a u c n -- c' ): a := a * u + c, the limb out
rt_nmuls:
        mov     cx,bx
        mov     bx,[si]                 ; c
        mov     bp,[si+2]               ; u
        mov     di,[si+4]               ; a
        add     si,6
rt_nmuls_1:
        mov     ax,[di]
        mul     bp
        add     ax,bx
        adc     dx,0
        mov     [di],ax
        mov     bx,dx
        inc     di
        inc     di
        loop    rt_nmuls_1
        ret

; (N*+) ( a b u n -- c ): a := a + b * u, the limb out
rt_nmuladd:
        mov     cx,bx
        mov     bp,[si]                 ; u
        mov     di,[si+4]               ; a
        push    si
        mov     si,[si+2]               ; b
        xor     bx,bx
rt_nmuladd_1:
        lodsw
        mul     bp
        add     ax,bx
        adc     dx,0
        add     [di],ax
        adc     dx,0
        mov     bx,dx
        inc     di
        inc     di
        loop    rt_nmuladd_1
        pop     si
        add     si,6
        ret

; (N*-) ( a b u n -- c ): a[0..n] := a[0..n] - b * u (n + 1 limbs of a), 1 if it went below 0
rt_nmulsub:
        mov     cx,bx
        mov     bp,[si]                 ; u
        mov     di,[si+4]               ; a
        push    si
        mov     si,[si+2]               ; b
        xor     bx,bx                   ; the limb carried by the product, with the borrow
rt_nmulsub_1:
        lodsw
        mul     bp
        add     ax,bx
        adc     dx,0
        sub     [di],ax
        adc     dx,0
        mov     bx,dx
        inc     di
        inc     di
        loop    rt_nmulsub_1
        pop     si
        add     si,6
        sub     [di],bx
        mov     bx,0
        adc     bx,bx
        ret

; (NSHL) ( a k n -- out ): a := a shifted left by k bits, 0 <= k < 16; out: the k bits out
rt_nshl:
        lodsw
        mov     cl,al                   ; CL = k, CH = 16 - k
        mov     ch,16
        sub     ch,cl
        lodsw
        mov     di,ax                   ; a
        xor     bp,bp
rt_nshl_1:
        mov     ax,[di]
        mov     dx,ax
        shl     ax,cl
        or      ax,bp
        mov     [di],ax
        xchg    cl,ch
        shr     dx,cl
        xchg    cl,ch
        mov     bp,dx
        inc     di
        inc     di
        dec     bx
        jne     rt_nshl_1
        mov     bx,bp
        ret

; (NSHR) ( a k n -- out ): a := a shifted right by k bits, 0 <= k < 16; out: the k bits out,
; at the top of a limb
rt_nshr:
        lodsw
        mov     cl,al
        mov     ch,16
        sub     ch,cl
        lodsw
        mov     di,ax                   ; a
        add     di,bx
        add     di,bx                   ; past the top limb
        xor     bp,bp
rt_nshr_1:
        dec     di
        dec     di
        mov     ax,[di]
        mov     dx,ax
        shr     ax,cl
        or      ax,bp
        mov     [di],ax
        xchg    cl,ch
        shl     dx,cl
        xchg    cl,ch
        mov     bp,dx
        dec     bx
        jne     rt_nshr_1
        mov     bx,bp
        ret

; (NCMP) ( a b n -- -1|0|1 ): a against b, unsigned
rt_ncmp:
        mov     cx,bx
        lodsw
        mov     bp,ax                   ; b
        lodsw
        mov     di,ax                   ; a
        shl     bx,1
        add     di,bx
        add     bp,bx
rt_ncmp_1:
        dec     di
        dec     di
        dec     bp
        dec     bp
        mov     ax,[di]
        cmp     ax,[bp]
        jne     rt_ncmp_2
        loop    rt_ncmp_1
        xor     bx,bx
        ret
rt_ncmp_2:
        sbb     bx,bx                   ; -1 if below, else 0
        add     bx,bx
        inc     bx                      ; -1 or 1
        ret

; (N/S) ( a u n -- r ): a := a / u (u not 0), the remainder
rt_ndivs:
        mov     cx,bx
        lodsw
        mov     bp,ax                   ; u
        lodsw
        mov     di,ax                   ; a
        add     di,bx
        add     di,bx                   ; past the top limb
        xor     dx,dx                   ; the remainder
rt_ndivs_1:
        dec     di
        dec     di
        mov     ax,[di]
        div     bp                      ; the remainder is below u: the quotient fits
        mov     [di],ax
        loop    rt_ndivs_1
        mov     bx,dx
        ret

; (CLZ) ( x -- n ): the zeros above the top bit of the limb x, 16 for 0
rt_clz:
        mov     ax,16
        test    bx,bx
        je      rt_clz_2
        mov     ax,-1
rt_clz_1:
        inc     ax
        add     bx,bx
        jnc     rt_clz_1
rt_clz_2:
        mov     bx,ax
        ret
