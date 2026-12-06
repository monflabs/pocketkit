; Delete a RAM-disk file by name with FILEKILL (BDBDh).
; In: IX = name-1, BASIC form ("NAME.EXT" + 0Dh; '*' wildcards allowed).
; FILEKILL searches the TXT/BAS list (type FBh) unless bit 0 of 77ABh is
; set, which selects the DAT list (type FCh) - the TEXT-mode file menu sets
; that bit around its calls (bank 03:FF24h), so do the same for DAT files.
; Out: Cy=1 and A = (7F34h) = 94h if not found.  The space is freed with
; MEMDEL; it also resets the I/O streams.  In TEXT mode it reads the name at
; HL and asks "FILE DELETE OK? (Y)" first.
; Here: create A.DAT and B.DAT, delete A.DAT, then try again (not found).
; @expect mem 2019 FC 42202020202020204441 54
; @expect mem 203F FF FF FF FF
; @expect mem 7973 3F20
; @expect mem 7000 0194
; @expect mem 77AB 00
        include "g850.inc"
        org     0100h


        ld      ix, aname-1
        ld      bc, 4
        call    FINIT
        ret     c
        ld      ix, bname-1
        ld      bc, 4
        call    FINIT
        ret     c
        call    kill                    ; KILL "A.DAT"
        ret     c
        call    kill                    ; again: not found
        ld      (7001h), a
        ld      a, 0
        rla
        ld      (7000h), a
        ret

kill:   ld      hl, DATMODE
        set     0, (hl)                 ; search the DAT files
        ld      ix, aname-1
        call    FILEKILL
        ld      hl, DATMODE
        res     0, (hl)                 ; keeps the flags
        ret

aname:  defm    "\"A.DAT\""
        defb    0Dh
bname:  defm    "\"B.DAT\""
        defb    0Dh
