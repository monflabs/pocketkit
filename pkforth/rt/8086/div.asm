;! provides: rt_umslmod rt_smrem rt_fmmod rt_slmod rt_slash rt_mod rt_starslmod rt_starslash rt_sdivmod
;! needs:
; Division, 32 by 16 bits, by the processor's DIV. DIV and IDIV interrupt the program (INT 0)
; when the divisor is 0 or the quotient does not fit in 16 bits: these routines test for it
; first, and give a quotient of -1 (the result is undefined in Forth).
; rt_sdivmod: DX:AX / BX signed, rounded toward zero -> AX = quotient, DX = remainder. It
;   divides the magnitudes, so that the quotient -32768 is right. Changes CX and DI.
; The others are the Forth words on the data stack (TOS in BX, the rest at SI):
;   UM/MOD SM/REM FM/MOD ( d n -- rem quot ), /MOD ( n m -- rem quot ), / MOD,
;   */MOD ( n1 n2 n3 -- rem quot ), */.
rt_umslmod:
        lodsw
        mov     dx,ax                   ; the high cell
        mov     ax,[si]
        cmp     dx,bx
        jae     rt_umslmod_1            ; the quotient does not fit
        div     bx
        mov     [si],dx
        mov     bx,ax
        ret
rt_umslmod_1:
        mov     bx,-1
        ret
rt_sdivmod:
        mov     di,dx                   ; the sign of the remainder
        mov     cx,dx
        xor     cx,bx                   ; the sign of the quotient
        test    dx,dx
        jns     rt_sdivmod_1
        neg     dx
        neg     ax
        sbb     dx,0
rt_sdivmod_1:
        test    bx,bx
        jns     rt_sdivmod_2
        neg     bx
rt_sdivmod_2:
        cmp     dx,bx
        jae     rt_sdivmod_5            ; the quotient does not fit
        div     bx
        test    di,di
        jns     rt_sdivmod_3
        neg     dx
rt_sdivmod_3:
        test    cx,cx
        jns     rt_sdivmod_4
        neg     ax
rt_sdivmod_4:
        ret
rt_sdivmod_5:
        mov     ax,-1
        ret
rt_smrem:
        lodsw
        mov     dx,ax
        mov     ax,[si]
        call    rt_sdivmod
        mov     [si],dx
        mov     bx,ax
        ret
; FM/MOD: floored. After SM/REM, when the remainder is not zero and its sign differs from
; the divisor's: remainder + divisor, quotient - 1.
rt_fmmod:
        push    bx
        call    rt_smrem
        pop     cx
        mov     ax,[si]
        test    ax,ax
        je      rt_fmmod_1
        xor     ax,cx
        jns     rt_fmmod_1
        add     [si],cx
        dec     bx
rt_fmmod_1:
        ret
rt_slmod:
        mov     ax,[si]
        cwd
        call    rt_sdivmod
        mov     [si],dx
        mov     bx,ax
        ret
rt_slash:
        lodsw
        cwd
        call    rt_sdivmod
        mov     bx,ax
        ret
rt_mod:
        lodsw
        cwd
        call    rt_sdivmod
        mov     bx,dx
        ret
rt_starslmod:
        lodsw                           ; n2
        imul    word [si]
        call    rt_sdivmod
        mov     [si],dx
        mov     bx,ax
        ret
rt_starslash:
        call    rt_starslmod
        inc     si
        inc     si
        ret
