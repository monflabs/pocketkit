; Grow and shrink the machine-code (USER) area from a program, the same way
; the monitor USER command does it (bank 03:EFDC): the USER area ends at
; (7FFEh)-1, so moving its end means inserting (MEMINS) or deleting (MEMDEL)
; bytes at the start of the file area.  Files, TEXT and BASIC move with it
; and every area pointer is fixed up.  Do not do this while a BASIC program
; is running (its execution pointer would not be moved).
; Here: create a DAT file, grow USER from 0100-1FFF to 0100-2FFF, check the
; file moved and can still be opened, then shrink back to 0100-1FFF.
; @expect mem 7000 0030 1930 FC 4B 45 45 50
; @expect mem 7009 00
; @expect mem 7010 0020 1920
; @expect mem 2019 FC 4B 45 45 50 20 20 20 20 44 41 54
; @expect reg cy 0
        include "g850.inc"
        org     0100h

        ld      ix, fname-1             ; INIT "KEEP.DAT",4
        ld      bc, 4
        call    FINIT
        ret     c

        ld      hl, (FILETOP)           ; USER end 1FFFh -> 2FFFh:
        ld      bc, 1000h               ; insert 4 KB at the old file-area start
        call    MEMINS
        ret     c
        ld      hl, (FILETOP)           ; 7000: new file top, DAT start, header
        ld      (7000h), hl
        ld      hl, (DATSTART)
        ld      (7002h), hl
        ld      de, 7004h
        ld      bc, 5                   ; HL = DAT start: type byte + "KEEP"
        ldir

        ld      hl, kname               ; the file is still found at its new place
        ld      b, 2
        ld      c, F_IN
        call    FOPEN
        ld      a, 0
        rla
        ld      (7009h), a              ; 0 = open succeeded
        ld      b, 2
        call    FCLOSE

        ld      hl, 2000h               ; USER end back to 1FFFh:
        ld      bc, 1000h               ; delete 4 KB at the new USER end + 1
        call    MEMDEL
        ret     c
        ld      hl, (FILETOP)
        ld      (7010h), hl
        ld      hl, (DATSTART)
        ld      (7012h), hl
        ret

fname:  defm    "\"KEEP.DAT\""          ; FINIT takes a BASIC-style name at IX+1
        defb    0Dh
kname:  defm    "KEEP    DAT"           ; FOPEN takes the 11-byte directory form
