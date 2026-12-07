; The helper macros of g850mac.inc from FAR to EVALSTR (except GPOINT) in one program.
; The others have their own exm_*.asm examples (TOBASIC: exm_exit.asm).
; Results are stored at 1F00h, past the end of the program.
; @expect text 0 "MACROS!"
; @expect text 1 "5           3"
; @expect text 2 "1.414213562"
; @expect mem 1F00 0000500000000000
; @expect mem 1F08 0000141421356237
; @expect mem 1F10 D7E001
; @expect pixel 143 47 1
; @expect pixel 100 24 1
; @expect pixel 80 40 1
; @expect pixel 90 34 1
; @expect pixel 103 34 0
; @expect pixel 110 34 1
; @expect pixel 130 31 1
; @expect pixel 130 36 0
; @expect reg cy 0
; @expect beeps
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        CLRSCR
        PRINTAT 0, 0, "MACROS"
        PUTCAT  0, 6, '!'

        EVALSTR "SQR 16+1"      ; X = 5
        ret     c
        STX     1F00h           ; save it
        ld      de, 0100h
        call    PRINTX          ; row 1

        LDX     two
        FAR     V_SQR           ; inline far call: X = SQR 2
        STX     1F08h
        ld      de, 0200h
        call    PRINTX          ; row 2

        LDX     nine
        call    sqr             ; through a stub: X = 3
        ld      de, 010Ch
        call    PRINTX          ; row 1, column 12

        MAPBANK 04h             ; read the font pointer in bank 04
        ld      hl, (0FFD4h)
        ld      (1F10h), hl
        UNMAPBANK
        ld      a, (BANKSHADOW)
        ld      (1F12h), a

        GINIT   GM_SET
        GPSET   143, 47
        GLINE   80, 24, 140, 24
        GBOX    80, 28, 100, 40
        GPAINT  90, 34, 6       ; fill the box
        GBOXF   106, 28, 116, 40
        GSTMT   V_CIRCLE, "(130,36),5"
        ret     c

        SOUND   20, 50, 1
        ret

sqr:    FSTUB   V_SQR
two:    defb    00h, 00h, 20h, 00h, 00h, 00h, 00h, 00h
nine:   defb    00h, 00h, 90h, 00h, 00h, 00h, 00h, 00h

        include "math.inc"
