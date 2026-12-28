;! provides: rt_emit rt_xy rt_getxy
;! needs:
; The console of a DOS program (--target dos): characters through DOS (INT 21h), the cursor and
; the clear screen through the BIOS (INT 10h, on display page 0).

; EMIT: AL = character; 10 is a new line, 12 clears the screen. Keeps every register.
rt_emit:
        push    ax
        push    bx
        push    cx
        push    dx
        cmp     al,12
        je      rt_emit_page
        cmp     al,10
        jne     rt_emit_1
        mov     dl,13                   ; DOS wants CR LF
        mov     ah,2
        int     21h
        mov     al,10
rt_emit_1:
        mov     dl,al
        mov     ah,2                    ; write a character
        int     21h
rt_emit_3:
        pop     dx
        pop     cx
        pop     bx
        pop     ax
        ret
rt_emit_page:
        push    bp                      ; old BIOSes change it
        push    si
        push    di
        mov     ah,0Fh                  ; AL = the video mode
        int     10h
        mov     ah,0                    ; set it again, which clears the screen
        int     10h
        pop     di
        pop     si
        pop     bp
        jmp     rt_emit_3

; The cursor to column AL, row AH. Keeps every register.
rt_xy:
        push    ax
        push    bx
        push    dx
        push    bp
        push    si
        push    di
        mov     dx,ax                   ; DH row, DL column
        mov     bh,0
        mov     ah,2
        int     10h
        pop     di
        pop     si
        pop     bp
        pop     dx
        pop     bx
        pop     ax
        ret

; AL = the cursor's column, AH its row. Keeps the other registers.
rt_getxy:
        push    bx
        push    cx
        push    dx
        push    bp
        push    si
        push    di
        mov     bh,0
        mov     ah,3
        int     10h
        mov     ax,dx
        pop     di
        pop     si
        pop     bp
        pop     dx
        pop     cx
        pop     bx
        ret
