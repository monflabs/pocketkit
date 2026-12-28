;! provides: rt_vx_init rt_break rt_vx_break rt_vx_ie
;! needs: rt_emit rt_type rt_exit rt_throw
; Starting a program on Casio's FX-870P and VX-4, and its BRK key. The program is at 1CD0h, in the
; area that ends where BASIC's memory starts, the address at 1895h (the BASIC loader that pkforth
; writes moves it), or at 0000h to 0FFFh, which the FX-870P does not use. The return stack is the
; end of the area. The data stack is the ROM's user stack, 1BD7h to 1CCFh, which MODE110 leaves
; empty; PAD and the TIB are the ROM's buffers for CALC and for BASIC's input, 18D3h and 19D5h.

; At the start, on the ROM's stack: SP = the end of the area in $0, if at least 256 bytes (room in
; src/platform.c) follow the program. MODE110 gives IE back after the program.
rt_vx_init:
        CAL     rt_vx_ie
        LDW     $2,forth_end+256
        LDW     $0,&H1000               ; a program at 0000h
        SBCW    $0,$2
        RTN     NC
        PRE     IX,&H1895
        LDW     $0,(IX+$31)
        SBCW    $0,$2
        RTN     NC
        LDW     $2,rt_vx_small
        LDW     $0,18
        CAL     rt_type
        JP      rt_exit
rt_vx_small: DB "NOT ENOUGH MEMORY",10

; The interrupts that read the keyboard on, as while the ROM waits for a key (0171h). Changes $12.
rt_vx_ie:
        GST     IE,$12
        OR      $12,&H18
        PST     IE,$12
        RTN

; The BRK test of loops (src/platform.c): THROW -28 if the key is down, when it is up again. The
; ROM's interrupt keeps the line of the last key at 1116h; line 1 is BRK's. Changes $12 to $15.
rt_break:
        LDW     $12,&H1116
        LD      $12,($12)
        SBC     $12,&H41
        RTN     NZ
        CAL     rt_vx_line
        RTN     Z
rt_vx_break:
        LD      $12,200
rt_vx_break_1:
        CAL     rt_vx_line
        JR      NZ,rt_vx_break
        SB      $12,$30                 ; up for 20 ms: the contact has settled
        JR      NZ,rt_vx_break_1
        PRE     IX,&H111B               ; forget the keys pressed before it
        ST      $31,(IX+$31)
        STW     $31,(IX+$30)
        LDW     $0,-28
        JP      rt_throw
rt_vx_line:                             ; NZ: it is down
        PST     IA,&H41
        ADBCM   $14,$14,2               ; time for the line, as the ROM gives it
        ADBCM   $14,$14,2
        GRE     KY,$14
        GST     IA,$13
        SBC     $13,&H41                ; an interrupt came, and changed the line: again
        JR      NZ,rt_vx_line
        PST     IA,&H40
        ANC     $14,&H80
        RTN
