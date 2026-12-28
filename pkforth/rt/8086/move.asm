;! provides: rt_move rt_cmove rt_cmoveup rt_fill rt_movel
;! needs:
; MOVE CMOVE CMOVE> ( src dst u -- ), FILL ( addr u char -- ), with the string instructions:
; ES is the data's segment for them. MOVE copies words when the parts do not overlap.
rt_move:
        mov     cx,bx
        mov     di,[si]
        mov     ax,[si+2]
        mov     dx,di
        sub     dx,ax                   ; dst - src, below u: the copy must start from the end
        cmp     dx,cx
        jb      rt_cmoveup
        mov     bx,ds
        mov     es,bx
        lea     dx,[si+4]
        mov     si,ax
        shr     cx,1
        rep movsw
        adc     cx,cx                   ; an odd byte
        rep movsb
        mov     si,dx
        lodsw
        mov     bx,ax
        ret
rt_cmove:
        mov     cx,bx
        mov     ax,ds
        mov     es,ax
        mov     di,[si]
        lea     dx,[si+4]
        mov     si,[si+2]
        rep movsb
        mov     si,dx
        lodsw
        mov     bx,ax
        ret
rt_cmoveup:
        mov     cx,bx
        mov     ax,ds
        mov     es,ax
        mov     di,[si]
        lea     dx,[si+4]
        mov     si,[si+2]
        add     si,cx
        dec     si
        add     di,cx
        dec     di
        std
        rep movsb
        cld
        mov     si,dx
        lodsw
        mov     bx,ax
        ret
rt_fill:
        mov     ax,ds
        mov     es,ax
        lodsw
        mov     cx,ax
        lodsw
        mov     di,ax
        mov     al,bl
        rep stosb
        lodsw
        mov     bx,ax
        ret
; MOVEL ( seg1 off1 seg2 off2 u -- ): u bytes from one long address to another, from the first
; to the last (as CMOVE); an offset that passes the end of its segment starts again at 0.
rt_movel:
        mov     cx,bx
        mov     di,[si]
        mov     es,[si+2]
        mov     bx,[si+6]
        lea     dx,[si+8]
        mov     si,[si+4]
        mov     ax,ds
        mov     ds,bx
        rep movsb
        mov     ds,ax
        mov     si,dx
        lodsw
        mov     bx,ax
        ret
