; MAPBANK / UNMAPBANK: copy the font pattern of 'A' from ROM bank 04h, then draw it with GPF.
; @expect text 0 "A"
; @expect mem 1F05 01
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        CLRSCR
        MAPBANK 04h             ; bank 04 at C000h, interrupts off
        ld      hl, (0FFD4h)    ; font base (bank 04 pointer)
        ld      de, ('A' - 10h) * 5
        add     hl, de          ; 5 bytes per character from code 10h
        ld      de, 1F00h
        ld      bc, 5
        ldir                    ; copy while the bank is mapped
        UNMAPBANK               ; previous bank back, interrupts on
        ld      a, (BANKSHADOW)
        ld      (1F05h), a      ; 01h again

        ld      hl, 1F00h
        ld      b, 5
        ld      de, 0000h       ; row 0, column 0
        call    GPF             ; raw columns -> the letter A
        ret
