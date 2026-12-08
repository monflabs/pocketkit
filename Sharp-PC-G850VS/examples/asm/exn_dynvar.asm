; Create, write and find named BASIC variables (AB, AB$, ...).
; CLRVARS (BE95h) = BASIC CLEAR: zeroes A-Z and empties the variable table
; (79FCh = 7700h). VARADDRP (BEA1h) parses a name at IX+1 (IX = text - 1)
; and returns IY = HL = address of the value - 1. If 7F33h bit 1 is set it
; creates a missing variable (numeric: 8 bytes, string: 16 bytes of 00h);
; otherwise a missing name leaves IY unchanged. VARFIND (BF13h) looks up a name
; already in 7F0Ah/7F0Bh (as VARNAME BF19h leaves it): Cy=1 if absent, else
; IX = HL = entry + 1, value at IX+6.
; Table entry (grows down from 7700h): name1, name2 (+40h for a string,
; +80h for an array), length to next entry (big-endian), dim1, dim2, size.
; @expect text 0 "AB=12.5"
; @expect text 1 "AB$=XYZ"
; @expect mem 79FC DA76
; @expect mem 76F1 4142000B000008 0010125000000000
; @expect mem 76DA 4182001300001058595A00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0
        call    RPTCHR
        call    CLRVARS         ; CLEAR

        ld      ix, nameab - 1  ; AB = 12.5
        call    create
        ret     c
        ld      hl, n125
        ld      bc, 8
        ldir
        ld      ix, nameabs - 1 ; AB$ = "XYZ"
        call    create
        ret     c
        ld      hl, xyz
        ld      bc, 3
        ldir

        ld      ix, nameab - 1  ; find AB again and print it
        call    VARNAME         ; 7F0Ah/7F0Bh = "A","B"
        call    VARFIND
        ret     c
        ld      de, 6
        add     ix, de
        push    ix
        pop     hl
        call    LOADX
        ld      de, 0003h
        call    PRINTX
        ld      hl, nameab
        ld      de, 0000h
        ld      b, 3
        call    PUTSTR

        ld      ix, nameabs - 1 ; find AB$ with VARADDRP (no create)
        ld      hl, 7F33h
        res     1, (hl)
        call    VARADDRP
        inc     iy              ; IY -> 16-byte text, 00h padded
        push    iy
        pop     hl
        ld      b, 0            ; count the characters
cnt:    ld      a, (hl)
        or      a
        jr      z, got
        inc     hl
        inc     b
        jr      cnt
got:    push    iy
        pop     hl
        ld      de, 0104h
        call    PUTSTR
        ld      hl, nameabs
        ld      de, 0100h
        ld      b, 4
        jp      PUTSTR

; create: IX = name - 1 -> DE = address of the value, Cy=1 on error
create: ld      hl, 7F33h
        set     1, (hl)         ; create if missing
        call    VARADDRP
        ret     c
        inc     iy
        push    iy
        pop     de
        ret

nameab:  defm   "AB="
nameabs: defm   "AB$="
n125:   defb    00h, 10h, 12h, 50h, 00h, 00h, 00h, 00h
xyz:    defm    "XYZ"

        include "math.inc"
