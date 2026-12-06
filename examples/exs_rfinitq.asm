; RFINITQ (BD69h): ask "ARE YOU SURE? (Y)", and on Y delete every file of one list.
; A = screen row (0-5) for the question; the row is cleared first.
; The list is selected by 77ABh bit 0 (0 TXT/BAS, 1 DAT), as for FILEALLDEL (BDC3h),
; which does the deleting. Any other key: A = 0, nothing deleted.
; Here: two DAT files, first call answered N, second Y: the DAT list is empty after.
; @keys 16 07
; @expect mem 1F00 FC FF
; @expect text 5 " ARE YOU SURE? (Y)"
; @expect text 2 " ARE YOU SURE? (Y)"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      ix, n1-1
        ld      bc, 10
        call    FINIT
        ld      ix, n2-1
        ld      bc, 10
        call    FINIT
        ld      hl, DATMODE
        set     0, (hl)                 ; the DAT list
        ld      a, 5
        call    RFINITQ                 ; row 5; N: kept
        call    first
        ld      (1F00h), a              ; FCh: a DAT header is still there
        ld      hl, DATMODE
        set     0, (hl)
        ld      a, 2
        call    RFINITQ                 ; row 2; Y: all DAT files deleted
        call    first
        ld      (1F01h), a              ; FFh: end of the files
        ret
first:  ld      hl, (FILETOP)           ; type byte of the first header
        ld      bc, VOLHDR
        add     hl, bc
        ld      a, (hl)
        ret
n1:     defm    "\"A.DAT\"", 0Dh
n2:     defm    "\"B.DAT\"", 0Dh
