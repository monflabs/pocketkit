;! provides: rt_emit rt_xy rt_getxy rt_rom
;! needs: rt_vx_ie
; The screen of Casio's FX-870P and VX-4 (--target fx870p, vx4), through the ROM's own routines.
; It is 32 x 8 characters, of which the display shows 4 rows; the ROM moves that window with the
; cursor. 1101h is the cursor's place, row * 32 + column.

; Call the ROM's routine at $12. The ROM runs with UA = 54h (its code in bank 0, the data and the
; stacks in bank 1), a program with 55h; its RTN comes to 5324h, which is PST UA,&H55 : RTN. An
; interrupt between the change of UA and the jump after it would come back to the wrong bank: the
; keyboard's are off until the routine has returned. Changes $12, $14 and $15, and what the
; routine changes.
rt_rom:
        CAL     rt_rom_1
        JP      rt_vx_ie
rt_rom_1:
        LDW     $14,&H5323
        PHSW    $15
        GST     IE,$14
        AN      $14,&HE7
        PST     IE,$14
        PST     UA,&H54
        JP      $12

; EMIT: $0 = character; 10 is a new line, 13 the start of the line, 12 clears the screen, 8 erases
; the character on the left. Changes $0, $1, $12 to $15, IX and IZ.
rt_emit:
        SBC     $0,8
        JR      NZ,rt_emit_0
        LD      $0,29                   ; the ROM's own 8 draws the whole display again, in 0.1 second
        CAL     rt_emit_0
        LD      $0,32
        CAL     rt_emit_0
        LD      $0,29
rt_emit_0:
        PHSM    $19,4
        PHSM    $11,8
        PHSW    $3
        SBC     $0,13
        JR      Z,rt_emit_cr
        SBC     $0,10
        JR      NZ,rt_emit_1
        LD      $0,13                   ; the ROM's new line
rt_emit_1:
        LD      $16,$0
        LDW     $12,&H2AF1              ; write the character $16
rt_emit_2:
        CAL     rt_rom
        PPSW    $2
        PPSM    $4,8
        PPSM    $16,4
        RTN
rt_emit_cr:
        LDW     $12,&H1101
        LD      $0,($12)
        AN      $0,&HE0
rt_emit_3:
        LDW     $12,&H95B7              ; put the cursor at $0
        JR      rt_emit_2

; The cursor to column $2, row $0. Changes the same registers.
rt_xy:
        PHSM    $19,4
        PHSM    $11,8
        PHSW    $3
        AN      $2,31
        DIU     $0                      ; the row * 32
        BIU     $0
        OR      $0,$2
        JR      rt_emit_3

; $2 = the cursor's column, $0 its row
rt_getxy:
        LDW     $2,&H1101
        LD      $2,($2)
        LD      $3,$31
        LDW     $0,$2
        AN      $2,31
        DID     $0
        BID     $0                      ; / 32
        RTN
