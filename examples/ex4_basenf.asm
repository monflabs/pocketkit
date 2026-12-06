; BASENLOAD 04:FFD1: "BASIC DELETE OK?" refused -> Cy = 1; a RAM file BASE_N.BAS replaces the built-in program
; Far call 04:FFD1h (-> 04:C743h), see ex4_basen. With a program present it
; clears the screen and asks "BASIC DELETE OK? (Y)" on row 3 (CLRBAS):
; any key but Y returns Cy = 1 with the program kept. With Y, or with no
; program, it first tries LOAD "BASE_N": if the file exists it is loaded
; instead of the built-in program.
; Here: 3-line program, key N -> Cy = 1 (size still 18h); SAVE "BASE_N",
; key Y -> BASE_N.BAS loaded (size 18h, not 0AEBh), Cy = 0.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @keys 16 07
; @expect text 3 "BASIC DELETE OK? (Y)"
; @expect mem 1F00 01 18 00 00 18 00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        FAR     V_BASENLOAD             ; key N: refused
        ld      ix, 1F00h
        call    result
        ld      ix, name-1
        call    FILESAVE                ; BASE_N.BAS = the 3-line program
        ret     c
        FAR     V_BASENLOAD             ; key Y: loads BASE_N.BAS
        ld      ix, 1F03h
result: ld      a, 0
        rla
        ld      (ix+0), a               ; Cy
        ld      hl, (BASEND)
        ld      de, (BASSTART)
        or      a
        sbc     hl, de
        ld      (ix+1), l               ; program size
        ld      (ix+2), h
        ret
name:   defm    "\"BASE_N\"", 0Dh
