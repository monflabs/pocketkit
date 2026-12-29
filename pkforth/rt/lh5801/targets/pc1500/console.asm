;! provides: rt_emit rt_pc_init rt_pc_done
;! needs:
; EMIT for the PC-1500, through its ROM. The addresses, and the registers each routine
; changes, are those of Jeff Birt's disassembly of the PC-1500's ROM
; (https://github.com/Jeff-Birt/Sharp_PC-1500_ROM_Disassembly):
;   CHAR_OUT  ED4Dh  the character in A at the next column of the display; CURSOR_PTR, the
;                    column, goes up by 6 (6 columns a character, 26 characters a line), and
;                    back to 0 after the 26th character: rt_emit makes that 156, a full line
;   LCD_CLR   EE71h  clears the display; changes U and A (CURSOR_PTR is left as it is)
;   WAIT_4_KB E243h  waits for a key, its code in A
;   CURSOR_PTR 7875h
; The display is one line. A character past its end, or CR, waits for a key and then clears
; it; PAGE clears it. rt_emit keeps X, Y and U. Tested with the PC-1500's ROM (tests/pc1500.py)
; and with stand-ins for these routines (lh5801sim --pc1500), not on a PC-1500.
CHAR_OUT   .equ 0ED4Dh
LCD_CLR    .equ 0EE71h
WAIT_4_KB  .equ 0E243h
CURSOR_PTR .equ 7875h

rt_emit:
        PSH     X
        PSH     Y
        PSH     U
        CPI     A,10
        BZS     rt_emit_cr
        CPI     A,12
        BZS     rt_emit_page
        PSH     A
        LDA     (CURSOR_PTR)
        CPI     A,156                   ; 26 characters of 6 columns
        BCR     rt_emit_1
        SJP     rt_pc_wait
rt_emit_1:
        POP     A
        SJP     CHAR_OUT
        LDA     (CURSOR_PTR)
        BZR     rt_emit_2
        LDI     A,156
        STA     (CURSOR_PTR)
        BCH     rt_emit_2
rt_emit_cr:
        SJP     rt_pc_wait
        BCH     rt_emit_2
rt_emit_page:
        SJP     rt_pc_init
rt_emit_2:
        POP     U
        POP     Y
        POP     X
        RTN

; wait for a key, then clear the display
rt_pc_wait:
        SJP     WAIT_4_KB
; clear the display, the cursor at its first column
rt_pc_init:
        SJP     LCD_CLR
        LDI     A,0
        STA     (CURSOR_PTR)
        RTN

; at the end: when the display shows something, wait for a key
rt_pc_done:
        LDA     (CURSOR_PTR)
        BZS     rt_pc_done_1
        SJP     WAIT_4_KB
rt_pc_done_1:
        RTN
