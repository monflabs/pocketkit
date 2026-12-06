; Round trip through a RAM-disk file: create it, write, close, append,
; close, reopen for input and read everything back into RAM at 7000h.
; Mode 3 (append) positions the file on its 1Ah mark, so new bytes follow
; the old ones.  Uses file number #3 (control block 77D0h).
; @expect mem 7000 41 42 43 44 00
; @expect mem 7005 04
; @expect mem 2019 FC 4C4F4720202020204441 54
; @expect mem 202F 0500
; @expect mem 203B 41 42 43 44 1A
; @expect reg cy 0
        include "g850.inc"
        org     0100h

        ld      ix, init-1              ; INIT "LOG.DAT",32
        ld      bc, 32
        call    FINIT
        ret     c
        ld      c, F_OUT                ; OPEN ... FOR OUTPUT AS #3: "AB"
        ld      de, ab
        call    write
        ret     c
        ld      c, F_APPEND             ; OPEN ... FOR APPEND AS #3: "CD"
        ld      de, cd
        call    write
        ret     c

        ld      hl, name                ; OPEN ... FOR INPUT AS #3
        ld      bc, 0300h + F_IN
        call    FOPEN
        ret     c
        ld      de, 7000h
read:   push    de
        ld      b, 3
        call    FGETC                   ; A = byte, 1Ah at the end
        pop     de
        ret     c
        cp      EOFCHAR
        jr      z, eof
        ld      (de), a
        inc     de
        jr      read
eof:    xor     a
        ld      (de), a                 ; terminate the copy
        ld      a, e
        ld      (7005h), a              ; number of bytes read
        ld      b, 3
        jp      FCLOSE

; write: open #3 in mode C, write the 2 bytes at DE, close
write:  ld      hl, name
        ld      b, 3
        push    de
        call    FOPEN
        pop     hl
        ret     c
        ld      b, 2
wloop:  push    bc
        push    hl
        ld      a, (hl)
        ld      b, 3
        call    FPUTC                   ; destroys BC, DE, HL
        pop     hl
        pop     bc
        ret     c
        inc     hl
        djnz    wloop
        ld      b, 3
        jp      FCLOSE

init:   defm    "\"LOG.DAT\""
        defb    0Dh
name:   defm    "LOG     DAT"
ab:     defm    "AB"
cd:     defm    "CD"
