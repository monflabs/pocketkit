; FILESMENU (BDF9h): the BASIC FILES browser; SHIFT+M (LOAD) loads the selected BAS file.
; Clears the screen and lists the files of the current list (77ABh bit 0: 0 TXT/BAS,
; 1 DAT) with DIRFIRST, then loops on GETCHR: up/down move the selection (DIRPREV /
; DIRNEXT, marker at column 5); BREAK or CLS returns A = 0, Cy = 0; the LOAD key
; (SHIFT+M = keyword token 18h) calls FILELOADS for the selected file and returns
; (Cy = 0, A = 0 on success; Cy = 1 and A = error otherwise). RETURN is ignored.
; No files: returns at once with A = 0. Clear bit 0 of 7911h first (see DIRFIRST).
; Here: P1.BAS = 3 lines, P2.BAS = 1 line, program emptied; down, SHIFT+M loads P2.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @keys 1F 97
; @expect text 0 "      P1      .BAS    27"
; @expect text 1 "     ¤P2      .BAS    11"
; @expect mem 1F00 00 00 08
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      ix, p1-1
        call    FILESAVE                ; P1: the 3-line program
        ld      hl, (BASSTART)
        ld      bc, 8
        add     hl, bc
        ld      (hl), 0FFh              ; keep only line 10
        ld      (BASEND), hl
        ld      ix, p2-1
        call    FILESAVE                ; P2: 1 line
        ld      hl, (BASSTART)
        inc     hl
        ld      (hl), 0FFh              ; empty program
        ld      (BASEND), hl

        ld      hl, 0
        ld      (SELHDR), hl            ; start the list at the first file
        call    FILESMENU               ; keys: down, SHIFT+M
        ld      (1F00h), a              ; 0
        ld      a, 0
        rla
        ld      (1F01h), a              ; Cy = 0
        ld      hl, (BASEND)
        ld      de, (BASSTART)
        or      a
        sbc     hl, de
        ld      a, l
        ld      (1F02h), a              ; 8 = BASSTART marker + line 10 (P2)
        ret
p1:     defm    "\"P1\"", 0Dh
p2:     defm    "\"P2\"", 0Dh
