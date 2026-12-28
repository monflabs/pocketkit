;! provides: rt_z1_init rt_z1_done rt_break rt_pad rt_tib
;! needs: rt_emit rt_exit rt_throw
; Starting and leaving a program on Casio's Z-1 family. The program is in the assembler area,
; from 2000h to the address that the ROM keeps at 1A52h (measured with CLEAR, on the ROMs of the
; FX-890P and of the Z-1GR). PAD and the TIB follow the program; the return stack takes the last
; 1024 bytes of the area, and the data stack grows down below it.

rt_pad: equ     forth_end               ; 256 bytes
rt_tib: equ     forth_end+256           ; 128 bytes

; At the start, on the ROM's stack, with interrupts off: checks that the area is large enough
; for the program and what it needs after itself (room in src/platform.c, 1664 bytes: PAD, the
; TIB, the return stack and 256 bytes for the data stack), and has the BRK key come to rt_z1_brk, also while the ROM waits for a key.
rt_z1_init:
        mov     ax,[16C2h]              ; the ROM's own BRK routine: offset, segment
        mov     [rt_z1_old],ax
        mov     ax,[16C4h]
        mov     [rt_z1_old+2],ax
        mov     word [16C2h],rt_z1_brk
        mov     [16C4h],cs
        mov     si,[1A52h]
        cmp     si,forth_end+1664
        jae     rt_z1_init_2
        mov     di,rt_z1_small
        mov     ah,20h                  ; write the text at DI
        int     41h
        jmp     rt_exit
rt_z1_init_2:
        and     byte [178Bh],7Fh        ; no BRK yet
        ret
rt_z1_small: db "ASM AREA TOO SMALL: SEE CLEAR",13,0
rt_z1_old: dw   0,0

; At the end: the ROM's BRK routine back
rt_z1_done:
        mov     ax,[rt_z1_old]
        mov     [16C2h],ax
        mov     ax,[rt_z1_old+2]
        mov     [16C4h],ax
        ret

; BRK pressed: seen in a loop (src/platform.c), or by the ROM, which jumps to rt_z1_brk from its
; own routines. THROW -28.
rt_z1_brk:
        xor     ax,ax
        mov     ds,ax
        cld
        sti
rt_break:
        and     byte [178Bh],7Fh        ; seen
        mov     bx,-28
        jmp     rt_throw
