; Create a RAM-disk data file and write to it.
; FINIT  (BC07h): IX = name-1 (BASIC form "NAME.EXT" + 0Dh), BC = capacity
;        -> new DAT file (type FCh) at the end of the DAT files, data = 1Ah.
;        If the file exists it asks "FILE INITIALIZE OK? (Y)".
; FOPEN  (BC13h): HL = 11-byte name (8 + 3, space padded, no dot),
;        B = file number 2 or 3, C = mode 1 input / 2 output / 3 append.
; FPUTC  (BC1Fh): A = byte, B = file number.  Cy=1, A=0Ch when full.
; FCLOSE (BC25h): B = file number; writes the 1Ah end mark and the size.
; A file of capacity N holds N-1 data bytes plus the 1Ah mark.
; Header (34 bytes): +0 FCh, +1 name, +9 extension, +11h word = 22h+N
; (distance to the next header), +16h word = bytes used incl. 1Ah,
; +19h = open mode while open.  Data starts at +22h.
; @expect mem 2019 FC 44415441202020204441 54 0000000000 3200 000000 0800 00 00
; @expect mem 203B 48 45 4C 4C 4F 0D 0A 1A
; @expect mem 78E5 00
; @expect reg cy 0
        include "g850.inc"
        org     0100h

        ld      ix, init-1              ; INIT "DATA.DAT",16
        ld      bc, 16
        call    FINIT
        ret     c
        ld      hl, name                ; OPEN "DATA.DAT" FOR OUTPUT AS #2
        ld      b, 2
        ld      c, F_OUT
        call    FOPEN
        ret     c
        ld      hl, text
loop:   ld      a, (hl)
        or      a
        jr      z, close
        push    hl
        ld      b, 2
        call    FPUTC                   ; PRINT #2 byte by byte
        pop     hl
        ret     c
        inc     hl
        jr      loop
close:  ld      b, 2
        jp      FCLOSE

init:   defm    "\"DATA.DAT\""
        defb    0Dh
name:   defm    "DATA    DAT"
text:   defm    "HELLO", 0Dh, 0Ah, 0
