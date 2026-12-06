; Save the BASIC program as a RAM-disk file: FILESAVE (BDCFh), like
; SAVE "PROG" in BASIC.  In: IX = name-1 (BASIC form, extension defaults to
; .BAS; in TEXT mode the TEXT area is saved as .TXT and HL holds the name).
; The file gets a TXT/BAS header (type FBh) at the end of the TXT/BAS list,
; i.e. at (77B9h), in front of the DAT files, and (77B9h) moves up.  The
; body is FF 00 03 01 followed by the program lines, without the FFh end
; marker (the size word at +11h gives the end).
; An existing file is overwritten without a question outside TEXT mode
; (TEXT mode asks "FILE OVERWRITE OK? (Y)").
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @expect mem 2019 FB 50524F4720202020424153 0000000000 3D00
; @expect mem 203B FF000301 000A04413D350D
; @expect mem 2054 0A 0D FF
; @expect mem 77B9 5620
; @expect reg cy 0
        include "g850.inc"
        org     0100h

        ld      ix, name-1
        call    FILESAVE
        ret     c
        ld      ix, name-1              ; save again: replaced, not duplicated
        jp      FILESAVE

name:   defm    "\"PROG\""
        defb    0Dh
