; Line-editor row table: 01:FF91 builds it, 01:FF94 locates the cursor in it.
; FF91: C = width of the continuation rows (24 = 18h, or 22 = 16h when they
;       are indented), (7925h) = end index of the line in INBUF.
;       7913h = 0, then the start index of each further row (24, 24+C, ...)
;       while it is <= (7925h); the rest of the 12 entries (7914h-791Fh) = FFh.
; FF94: (7924h) = cursor index -> 792Ah = row, 7929h = column in that row.
; A 50-character line with the cursor at index 30: rows start at 0, 24, 48;
; the cursor is in row 1, column 6.
; @setup w 7925 32
; @setup w 7924 1E
; @expect mem 7913 00 18 30 FF FF FF FF FF FF FF FF FF FF
; @expect mem 7929 06 01
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      c, 24
        FAR     V_EDROWTAB
        FAR     V_EDCURROW
        ret
