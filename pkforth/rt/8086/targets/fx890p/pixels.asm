;! provides: rt_g_point
;! needs:
; POINT ( x y -- flag ): is the dot on? From the ROM's copy of the screen at 0630h: 8 rows of
; 32 characters, 8 bytes each, a byte for each line of 6 dots, bit 5 on the left. CX = x, BX = y.
rt_g_point:
        cmp     cx,192
        jae     rt_g_point_0
        cmp     bx,64
        jae     rt_g_point_0
        mov     ax,cx
        mov     cl,6
        div     cl                      ; AL = the character's column, AH = the dot in it
        mov     cl,ah
        mov     ah,0
        shl     ax,3
        mov     di,ax
        mov     al,bl
        and     bx,7
        add     di,bx                   ; DI = column * 8 + line
        and     ax,38h
        shl     ax,5                    ; the character's row * 256
        add     di,ax
        mov     al,20h
        shr     al,cl
        and     al,[di+630h]
        neg     al
        sbb     bx,bx
        ret
rt_g_point_0:
        xor     bx,bx
        ret
