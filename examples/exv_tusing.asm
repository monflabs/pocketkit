; USING statement handler (0F:FFF4h) and the USING save/clear vector (0F:FFF7h).
; Bank 0Fh holds the USING statement (token 2Fh). Like the graphics handlers
; (chapter 3.9) it takes IX = the byte before an ASCII argument text ended by
; 0Dh. The argument is a string expression (a quoted literal is fine); the
; handler EVALs it, checks it is a string (Cy = 1, ERRCODE = 10h if not), parses the
; format (0F:FFFAh, IOCS BEA7h) and stores it in 79F8h-79FAh
; (flags, # before the point, decimals + 1). Without an argument the handler
; runs 0F:FFF7h (IOCS BF8Bh): copy 79F8h-79FBh to 79D2h-79D5h, then USINGCLR.
; Results: 1F00 = format after USING "###.##", 1F03 = after USING "##.##^",
; 1F06 = after a plain USING, 1F09 = the copy at 79D2h, 1F0C = error of USING 5 (10h).
; @expect mem 1F00 000303
; @expect mem 1F03 080203
; @expect mem 1F06 000000
; @expect mem 1F09 080203
; @expect mem 1F0C 10
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, arg1 - 1
        FAR     V_USINGST
        ret     c
        ld      hl, USING_FLG
        ld      de, 1F00h
        ld      bc, 3
        ldir

        ld      ix, arg2 - 1
        FAR     V_USINGST
        ret     c
        ld      hl, USING_FLG
        ld      de, 1F03h
        ld      bc, 3
        ldir

        ld      ix, arg3 - 1    ; USING alone: save + clear
        FAR     V_USINGST
        ret     c
        ld      hl, USING_FLG
        ld      de, 1F06h
        ld      bc, 3
        ldir
        ld      hl, 79D2h
        ld      de, 1F09h
        ld      bc, 3
        ldir

        xor     a
        ld      (ERRCODE), a
        ld      ix, arg4 - 1    ; a number
        FAR     V_USINGST
        ld      a, (ERRCODE)
        ld      (1F0Ch), a
        ret

arg1:   defb    '"', "###.##", '"', 0Dh
arg2:   defb    '"', "##.##^", '"', 0Dh
arg3:   defb    0Dh
arg4:   defb    "5", 0Dh
