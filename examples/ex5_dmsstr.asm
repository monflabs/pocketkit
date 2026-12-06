; DMS text of bank 12h: DMS$ (12:FFF7), VDEG (12:FFF4) and the DMS answer display (12:FFFA).
; 12:FFF7 (C04Dh) is the body of BASIC's DMS$: X = decimal degrees -> converted
; to d°m's" text in STRBUF + (STRPOS) (no terminator), X = string descriptor
; (7F14h = D0h, 7F15h = address, 7F17h = length). STRPOS is not advanced.
; 30.875 -> "30°52'30"" (° = DFh, ' = 27h, " = F8h). 12:FFF4 (C307h) is VDEG:
; X = string descriptor of DMS text -> X = decimal degrees (flag nibble 0);
; "12°30'15"" -> 12.5041666666; text that is not a number gives Cy = 1 and
; ERRCODE. 12:FFFA (C019h) shows X, which must ALREADY be in dd.mmss form (no
; conversion), as DMS text right-aligned like the RUN-mode calculator (SHOWANS
; BE68h, 79DAh bit 0 = print, on row (7923h) + 1); X is left as a descriptor.
; @expect mem 1F00 33 30 DF 35 32 27 33 30 F8
; @expect mem 1F10 D0 00 7E 09
; @expect mem 1F18 00 10 12 50 41 66 66 66
; @expect text 1 "               30¤52'30¤"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        CLRSCR                  ; clear the screen (CLS is the BASIC statement)
        xor     a
        ld      (STRPOS), a
        ld      hl, n1          ; 30.875
        call    ldx
        FAR     V_DMSSTR
        ld      hl, STRBUF
        ld      de, 1F00h
        ld      bc, 9
        ldir                    ; the text
        ld      hl, REG_X+4
        ld      de, 1F10h
        ld      bc, 4
        ldir                    ; the descriptor

        ld      hl, txt
        ld      de, STRBUF
        ld      bc, 9
        ldir
        ld      hl, d1          ; X = descriptor of "12°30'15""
        call    ldx
        FAR     V_VDEG
        ld      hl, REG_X
        ld      de, 1F18h
        ld      bc, 8
        ldir

        ld      hl, 79DAh
        set     0, (hl)         ; print the answer
        xor     a
        ld      (7923h), a      ; on row 0 + 1
        ld      hl, n2          ; 30.5230 (already dd.mmss)
        call    ldx
        FAR     V_DMSSHOW
        ld      hl, 79DAh
        res     0, (hl)
        ret

ldx:    ld      de, REG_X
        ld      bc, 8
        ldir
        ret

n1:     defb    00h, 10h, 30h, 87h, 50h, 00h, 00h, 00h  ; 30.875
n2:     defb    00h, 10h, 30h, 52h, 30h, 00h, 00h, 00h  ; 30.5230
d1:     defb    0, 0, 0, 0, 0D0h
        defw    STRBUF
        defb    9
txt:    defb    "12", 0DFh, "30'15", 0F8h
