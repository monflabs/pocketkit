; OPENGAP (BF97h) turns all free memory into a work buffer between the TEXT
; area and the BASIC program: it calls MEMINS at (79E1h) with
; BC = (79FCh)-(79E3h)-1.  The buffer is then (7975h)+1 .. (79E1h)-1.
; CLOSEGAP (BF9Dh) deletes exactly that range again with MEMDEL.
; The editor and the assembler use this pair; custom code can too, as long
; as it calls CLOSEGAP before returning to BASIC.
; Here: open the gap, save its bounds, fill its first bytes, close it.
; @expect mem 7000 1B20 FD76 FE76 FF76
; @expect mem 7008 1B20 1C20
; @expect mem 201B FF FF
; @expect reg cy 0
        include "g850.inc"
        org     0100h

        call    OPENGAP
        ret     c
        ld      hl, (TEXTEND)           ; buffer start = (7975h)+1
        inc     hl
        ld      (7000h), hl
        ld      (hl), 55h               ; use it
        ld      hl, (BASSTART)          ; buffer end = (79E1h)-1
        dec     hl
        ld      (7002h), hl
        ld      hl, (BASSTART)
        ld      (7004h), hl
        ld      hl, (BASEND)            ; now (79FCh)-1: no free memory left
        ld      (7006h), hl

        call    CLOSEGAP
        ret     c
        ld      hl, (BASSTART)
        ld      (7008h), hl
        ld      hl, (BASEND)
        ld      (700Ah), hl
        ret
