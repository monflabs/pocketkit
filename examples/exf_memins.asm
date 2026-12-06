; MEMINS (BD3Ch) opens a gap of BC bytes at HL inside the file/TEXT/BASIC
; areas; MEMDEL (BDC9h) removes BC bytes at HL.  Both move everything up to
; the BASIC end marker (79E3h) and add/subtract BC to every area pointer that
; is >= HL: 7FFEh, 7973h, 7975h, 79E1h, 79E3h and 77B9h.  They close files
; #2/#3 first.  MEMINS fails (Cy=1, (7F34h)=60h) if (79E3h)+BC would reach
; the variables at (79FCh).
; Here: open a 16-byte gap in front of the BASIC area, fill it, check the
; pointers, try an oversized insert, then delete the gap again.
; @expect mem 7000 1920 1A20 2B20 2C20
; @expect mem 7008 01 60
; @expect mem 700C AA FF FF
; @expect mem 7010 1920 1A20 1B20 1C20
; @expect mem 201B FFFF
; @expect reg cy 0
        include "g850.inc"
        org     0100h

        ld      hl, (BASSTART)          ; 201Bh: insert in front of the BASIC area
        ld      bc, 16
        call    MEMINS
        ret     c
        ld      d, h                    ; HL is preserved: fill the gap
        ld      e, l
        inc     de
        ld      (hl), 0AAh
        ld      bc, 15
        ldir
        ld      de, 7000h
        call    savep                   ; 7000: TEXT start/end, BASIC start/end
        ld      hl, 202Ah               ; last gap byte + the moved BASIC markers
        ld      de, 700Ch
        ld      bc, 3
        ldir

        ld      hl, (BASSTART)          ; ask for far too much: refused
        ld      bc, 6000h
        call    MEMINS
        ld      a, 0
        rla                             ; A = carry
        ld      (7008h), a
        ld      a, (7F34h)              ; BASIC error code
        ld      (7009h), a

        ld      hl, 201Bh               ; remove the gap again
        ld      bc, 16
        call    MEMDEL
        ld      de, 7010h
        jr      savep                   ; returns with Cy from LDIR = 0

; copy the four TEXT/BASIC pointers (8 bytes at 7973h and 79E1h) to DE
savep:  ld      hl, TEXTSTART
        ld      bc, 4
        ldir
        ld      hl, BASSTART
        ld      bc, 4
        ldir
        ret
