; Three small bank-0 helpers that reset or swap work areas.
;  CLRTOKBUF (BE41h): fills the tokenised-line buffer 7D00h-7DFFh with 0Dh.
;                     Out: HL = 7DFFh, DE = 7E00h, BC = 0.  7E00h untouched.
;  USINGCLR  (BD66h): writes 0 to 79F8h-79FBh, i.e. cancels a PRINT USING
;                     format (79F8h flags, 79F9h '#' count, 79FAh decimals+1)
;                     and 79FBh.  Out: HL = 0.  A and the flags are kept.
;  XSWAPM    (BDE7h): exchanges X (7F10h-7F17h) with the 8 bytes at
;                     79C8h-79CFh, a ROM save slot for a number.
;                     Out: HL = 79D0h, DE = 7F18h, BC = 0; Cy kept.
; Here: 7D00h-7DFFh and 7E00h hold 55h; a "#####.##" format is set;
; X = 1.5 and 79C8h = 2.25 before the swap.
; @expect mem 7D00 0D0D0D
; @expect mem 7DFD 0D0D0D 55
; @expect mem 79F8 00000000
; @expect mem 7F10 0000225000000000
; @expect mem 79C8 0000150000000000
; @expect reg hl 79D0
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      hl, TOKBUF              ; 7D00h-7E00h = 55h
        ld      (hl), 55h
        ld      de, TOKBUF+1
        ld      bc, 100h
        ldir
        call    CLRTOKBUF               ; 7D00h-7DFFh = 0Dh

        ld      a, 6                    ; USING "#####.##"
        ld      (USING_INT), a
        ld      a, 3
        ld      (USING_DEC), a
        call    USINGCLR                ; format gone

        LDX     onehalf                 ; X = 1.5
        ld      hl, twoq                ; 79C8h = 2.25
        ld      de, 79C8h
        ld      bc, 8
        ldir
        jp      XSWAPM                  ; X <-> 79C8h

onehalf: defb   00h, 00h, 15h, 00h, 00h, 00h, 00h, 00h      ; 1.5
twoq:   defb    00h, 00h, 22h, 50h, 00h, 00h, 00h, 00h      ; 2.25
