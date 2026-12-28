;! provides: rt_emit rt_xy rt_getxy
;! needs:
; The screen of Casio's Z-1 family (--target fx890p, z1gr), through the ROM's own routines:
; INT 41h, AH = the function. It is 32 x 8 characters, of which the display shows 4 rows; the ROM
; moves that window with the cursor.

; EMIT: AL = character; 10 is a new line, 13 the start of the line, 12 clears the screen, 8 erases
; the character on the left. Keeps every register.
rt_emit:
        pusha
        mov     dl,al
        cmp     al,10
        jne     rt_emit_1
        mov     dl,13                   ; the ROM's new line
        jmp     rt_emit_2
rt_emit_1:
        cmp     al,13
        jne     rt_emit_2
        mov     bx,[1776h]              ; the cursor: BL column, BH row
        mov     bl,0
        mov     ah,0Fh                  ; put it there
        jmp     rt_emit_3
rt_emit_2:
        mov     ah,1                    ; write a character
rt_emit_3:
        int     41h
        popa
        ret

; The cursor to column AL, row AH. Keeps every register.
rt_xy:
        pusha
        mov     bx,ax
        mov     ah,0Fh
        int     41h
        popa
        ret

; AL = the cursor's column, AH its row
rt_getxy:
        mov     ax,[1776h]
        ret
