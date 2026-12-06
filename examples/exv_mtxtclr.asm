; Empty the TEXT area: 03:FF9Ah (TXTCLR), the work of the TEXT menu's Del
; Far call 03:FF9Ah (-> 03:C9DDh).  No inputs, no question asked.  Resets the
; TEXT editor state block (17 bytes at 7763h, via 13:FFF4h with A = 3), then
; MEMDELs (7973h)+1 ... (7975h)-1, so the TEXT area is just FF FF and the
; BASIC program and free memory move down; 7975h, 79E1h, 79E3h follow.
; Destroys AF BC DE HL.  Here: TEXT line 5 "OLD" at 2019h, empty program.
; @setup w 2019 FF 0005 04 4F4C440D FF FF FF
; @setup w 7973 19202120
; @setup w 79E1 22202320
; @setup w 7763 5555555555555555555555555555555555
; @expect mem 2019 FF FF FF FF
; @expect mem 7973 19201A20
; @expect mem 79E1 1B201C20
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        FAR     V_TXTCLR
        ret
