; Load a DAT (text) file into the TEXT area: FLOADTXT (BC01h).
; In: (790Eh) = number of the file in the DAT list, 1 = first.  The ROM's
; file menus keep that selection there; custom code just writes it.
; The file's data are read as text lines ended by 0Dh, 0Ah or 0D 0A (empty
; lines are skipped), up to the 1Ah mark or the used size, and become
; TEXT lines numbered 10, 20, ... (step = word at 78E3h, 10 after a cold
; start).  The old TEXT area is REPLACED; the file is kept.
; Out: Cy = 0; (7911h) = header address, 7E00h = "NAME    .EXT".
; Errors (Cy = 1, A = 7F34h): (790Eh) = 0 -> 00h; file open -> 86h; less
; than 11h bytes free or TEXT area full -> 60h; a line of 255 characters
; or more -> 55h; line number past 65535 -> 41h (read from code).
; Pitfall: a number past the end of the list is NOT reported (Cy = 0,
; 7F34h = 94h, data taken from the stale (7911h)).  Check it yourself.
; Also clears bit 0 of 77ABh (DAT list selector) and closes open files.
; Here the file DATA.DAT holds  "AB" CR LF "CD" LF  and the end mark.
; 1F00h = Cy and 7F34h of the first call, made with (790Eh) = 0.
; @setup w 2019 FC4441544120202020444154000000000032000000000800000000000000000000
; @setup w 203B 41420D0A43440A1A0000000000000000 FFFFFFFF
; @setup w 7973 4B204C20
; @setup w 79E1 4D204E20
; @expect mem 1F00 01 00
; @expect mem 204B FF 000A03 41420D 001403 43440D FF FF FF
; @expect mem 7973 4B205820
; @expect mem 79E1 59205A20
; @expect mem 7911 1920
; @expect mem 7E00 44415441202020202E444154
; @expect reg cy 0
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      a, 0FFh
        ld      (ERRCODE), a            ; to see that 00h is written
        xor     a
        ld      (SELFILE), a            ; no file selected
        call    FLOADTXT                ; -> Cy = 1, 7F34h = 00h
        ld      a, 0
        adc     a, a
        ld      (1F00h), a
        ld      a, (ERRCODE)
        ld      (1F01h), a

        ld      a, 1                    ; first DAT file
        ld      (SELFILE), a
        jp      FLOADTXT
