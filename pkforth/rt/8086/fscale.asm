;! provides: rt_fscale
;! needs:
; F.SCALE ( r n -- ud flag ), for REPRESENT: |r| * 10^n rounded to the nearest, ties to even,
; and true if it was rounded up; 2^32 or more gives 2^32-1 and false. The steps of
; f32_scale10() in src/fmath.c, on 18 words (rt_fsb, the lowest first) and with the point at
; 2^160 (word 10 the integer's low word): m * 2^(e2+n+160), times or divided by 5^6 then by the
; 5s left, which give the same integer, as DIV and MUL take 16 bits.
; BX = n, [si] r's high cell, [si+2] its low cell. ud replaces r, and BX = the flag.
rt_fscale:
        mov     ax,ds
        mov     es,ax
        mov     di,rt_fsb               ; B := 0, the sticky word too
        mov     cx,19
        xor     ax,ax
        rep stosw
        cmp     bx,64                   ; BX = n, kept between -64 and 64
        jle     rt_fscale_1
        mov     bx,64
rt_fscale_1:
        cmp     bx,-64
        jge     rt_fscale_2
        mov     bx,-64
rt_fscale_2:
        mov     dx,[si]
        mov     ax,[si+2]
        mov     cx,dx
        shl     cx,1
        mov     cl,ch
        xor     ch,ch                   ; the exponent field
        and     dx,7Fh
        jcxz    rt_fscale_sub
        or      dl,80h
        jmp     rt_fscale_3
rt_fscale_sub:
        mov     di,dx
        or      di,ax
        je      rt_fscale_zero
        inc     cx
rt_fscale_3:
        add     cx,bx
        sub     cx,150                  ; t = e2 + n
        test    bx,bx
        js      rt_fscale_4
        cmp     cx,32                   ; n >= 0 and t >= 32: 2^32 or more
        jl      rt_fscale_4
rt_fscale_sat:
        mov     ax,-1
        mov     dx,ax
        jmp     rt_fscale_down
rt_fscale_zero:
        xor     ax,ax
        xor     dx,dx
rt_fscale_down:
        xor     bx,bx
rt_fscale_out:
        mov     [si],dx
        mov     [si+2],ax
        ret
rt_fscale_4:
        add     cx,160                  ; s = t + 160
        js      rt_fscale_zero          ; less than 1/2
        mov     di,cx
        shr     di,1
        shr     di,1
        shr     di,1
        and     di,-2                   ; the offset of word s / 16, that of m's low bits
        and     cx,15
        mov     bp,ax                   ; DX:AX << (s mod 16), in three words
        shl     ax,cl
        mov     [di+rt_fsb],ax
        mov     ax,dx
        shl     dx,cl
        neg     cl
        add     cl,16
        shr     bp,cl
        or      dx,bp
        mov     [di+rt_fsb+2],dx
        shr     ax,cl
        test    ax,ax
        je      rt_fscale_5
        mov     [di+rt_fsb+4],ax        ; (only below word 16)
rt_fscale_5:
        mov     cx,bx                   ; CX = |n|, the factors of 5 still to do
        test    cx,cx
        jns     rt_fscale_pass
        neg     cx
rt_fscale_pass:
        jcxz    rt_fscale_done
        mov     bp,15625                ; BP = 5^6, or 5^CX
        sub     cx,6
        jae     rt_fscale_6
        add     cx,6
        mov     di,cx
        shl     di,1
        mov     bp,[di+rt_fsp5]
        xor     cx,cx
rt_fscale_6:
        push    cx
        test    bx,bx
        js      rt_fscale_div
        mov     di,rt_fsb               ; B := B * BP, from the lowest word: CX the carry
        xor     cx,cx
rt_fscale_m:
        mov     ax,[di]
        mul     bp
        add     ax,cx
        adc     dx,0
        mov     [di],ax
        mov     cx,dx
        inc     di
        inc     di
        cmp     di,rt_fsb+36
        jne     rt_fscale_m
        pop     cx
        call    rt_fscale_over
        je      rt_fscale_pass
        jmp     rt_fscale_sat           ; 2^192 or more: 2^32 or more
rt_fscale_div:
        mov     di,rt_fsb+34            ; B := B / BP, from the highest word: DX the remainder
        xor     dx,dx
rt_fscale_d:
        mov     ax,[di]
        div     bp                      ; the quotient < 2^16: the remainder < BP
        mov     [di],ax
        dec     di
        dec     di
        cmp     di,rt_fsb-2
        jne     rt_fscale_d
        pop     cx
        or      [rt_fsb+36],dx
        jmp     rt_fscale_pass
rt_fscale_over:                         ; Z: the words above the integer are 0
        mov     ax,[rt_fsb+24]
        or      ax,[rt_fsb+26]
        or      ax,[rt_fsb+28]
        or      ax,[rt_fsb+30]
        or      ax,[rt_fsb+32]
        or      ax,[rt_fsb+34]
        ret
rt_fscale_done:
        call    rt_fscale_over
        jne     rt_fscale_sat
        mov     bx,[rt_fsb+18]          ; word 9: the half, then the rest
        mov     cx,bx
        and     cx,7FFFh
        or      cx,[rt_fsb+36]
        xor     di,di
rt_fscale_r:
        or      cx,[di+rt_fsb]
        inc     di
        inc     di
        cmp     di,18
        jne     rt_fscale_r
        mov     ax,[rt_fsb+20]          ; the integer
        mov     dx,[rt_fsb+22]
        test    bx,bx
        jns     rt_fscale_down
        test    cx,cx
        jne     rt_fscale_up
        test    al,1
        je      rt_fscale_down          ; a half, and the integer even
rt_fscale_up:
        add     ax,1
        adc     dx,0
        jc      rt_fscale_sat           ; it was 2^32-1
        mov     bx,-1
        jmp     rt_fscale_out
rt_fsp5: dw     1,5,25,125,625,3125
rt_fsb: resw    19                      ; the 18 words, and the sticky one
