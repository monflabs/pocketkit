; RAM-disk file list browser 03:FFEEh (FILESLIST, IOCS BDF9h; BASIC's FILES)
; Far call 03:FFEEh (-> 03:CC4Ah, = 03:FFC4h with B = 0).  Clears the screen,
; lists the files (name, extension, size) from the first one, marker 13h at
; column 5 of the selected row; down/up arrows move (scrolling), BREAK, CLS
; or SHIFT+CLS leave with A = 0, Cy = 0.  The LOAD keyword key (SHIFT+M,
; FEh 18h) loads the selected file (FILELOADS).  No file: returns at once.
; In TEXT mode (7902h bit 3) the TXT list is shown, else the BAS list.
; Here: two BAS files PROG and TWO; keys down, down, up, CLS -> marker on PROG.
; 1F00h = A on return.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @keys 1F 1F 20 50
; @expect text 1 "      TWO     .BAS    27"
; @expect mem 1F00 00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, prog-1
        call    FILESAVE
        ret     c
        ld      ix, prog2-1
        call    FILESAVE
        ret     c
        FAR     V_FILESLIST
        ld      (1F00h), a
        ret
prog:   defm    "\"PROG\""
        defb    0Dh
prog2:  defm    "\"TWO.BAS\""
        defb    0Dh
