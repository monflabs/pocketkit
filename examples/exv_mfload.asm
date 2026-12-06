; File browser with load 03:FFC4h (FILEBROWSE): B = 1 = "LOAD" list, RETURN loads
; Far call 03:FFC4h (-> 03:CC4Ch), the TEXT menu's File > Load (B = 1) and
; Files (B = 0).  B = 1 shows "LOAD" at row 0 column 0 and RETURN loads the
; selected file with FILELOADS (BDDBh): the BASIC area (TEXT area in TEXT
; mode) is replaced.  Arrows move, BREAK/CLS leave.  Out: A = 0, Cy = 0 when
; loaded or left; Cy = 1 and A from FILELOADS on a load error.
; Here: SAVE "PROG" (18h bytes), empty the program, browse, RETURN.
; 1F00h = A, Cy, then the program size (79E3h)-(79E1h) = 0018h again.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @keys 28
; @expect text 0 "LOAD ¤PROG    .BAS    27"
; @expect mem 1F00 00 00 18 00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, prog-1
        call    FILESAVE
        ret     c
        ld      hl, (79E1h)             ; empty the program
        inc     hl
        ld      (hl), 0FFh
        ld      (79E3h), hl
        ld      b, 1                    ; 1 = load with RETURN
        FAR     V_FILEBROWSE
        ld      (1F00h), a
        ld      a, 0
        rla
        ld      (1F01h), a
        ld      hl, (79E3h)
        ld      de, (79E1h)
        or      a
        sbc     hl, de
        ld      (1F02h), hl
        ret
prog:   defm    "\"PROG\""
        defb    0Dh
