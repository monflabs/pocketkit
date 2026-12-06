; PIC mode entry 15:FFEE (C258h): the "*** PIC ASSEMBLER ***" menu, here with key A.
; This is what the assembler menu (ASMMENU BCACh, bank 05h) runs for key P. It
; never returns: it calls 15:FFF1 (PIC state init: 7734h = 0100h, 7732h =
; 7736h = 0), resets SP to 7FFEh, draws the menu and waits for A (assembler,
; 14:FFFD) or L (loader, 14:FFFA). The result code they return in A selects a
; message on row 5 (0 "Complete!", 2 "File not exist!", 3 "No USER AREA!",
; 4 "Not PIC data!", 6 "Syntax error!" ... 15h "Low battery!"); then it waits
; for CLS / SHIFT+CLS and shows the menu again. With an empty TEXT area the
; assembler returns 2. A mode key leaves.
; @keys 09
; @jump
; @expect halt
; @expect text 0 " *** PIC ASSEMBLER ***"
; @expect text 2 "¤Assembler   Loader"
; @expect text 5 "File not exist!"
; @expect mem 7732 00 00 00 01 00 00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        FAR     V_PICMODE
