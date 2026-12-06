; Line-number and line-body detokenisers of LISTLINE: 01:FF88 and 01:FF97.
; FF88: IX = address of the byte before a binary line number (hi, lo), IY = output - 1.
;       Writes the number in decimal ASCII (no leading zeros, no terminator);
;       IY ends on the last digit, IX on the byte after lo.
; FF97: IX = tokenised text - 1 (ends with 0Dh), IY = output - 1 in a page whose
;       rest may be overwritten: the text is listed (FEh xx -> keyword) and the
;       0Dh is copied up to the end of the page (xxFFh). A = output low byte that
;       matches the source low byte given in (79EAh), 0 if never reached.
; Here: line 12345 + body "SQR 2*A" -> INBUF = "12345 SQR 2*A" 0Dh 0Dh ...
; @expect mem 7C00 3132333435 20 53515220322A41 0D 0D
; @expect mem 7CFF 0D
; @expect mem 1F00 04 7C 0A 0D 7C
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, line-1
        ld      iy, INBUF-1
        FAR     V_LNUM2ASC
        ld      (1F00h), iy             ; IY = 7C04h, the last digit
        ld      a, ' '
        inc     iy
        ld      (iy+0), a
        ld      a, (body+2) & 0FFh
        ld      (79EAh), a              ; where does the source '2' land?
        ld      ix, body-1
        FAR     V_DETOKBODY
        ld      (1F02h), a              ; 0Ah: INBUF+0Ah holds the '2'
        ld      (1F03h), iy             ; IY = 7C0Dh, on the 0Dh
        ret

line:   defb    30h, 39h, 7         ; 12345 = 3039h, then the length byte
body:   defb    0FEh, 94h, 32h, 2Ah, 41h, 0Dh
