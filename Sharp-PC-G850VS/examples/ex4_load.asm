; LOAD statement handler 04:FFEE (LOADST): load a BAS file by name into the BASIC area
; Far call 04:FFEEh (-> 04:C575h), the handler of LOAD (token 18h).
; IX = argument text - 1: a quoted name ("NAME" or "NAME.BAS"), then 0Dh.
; Replaces the BASIC program (the TEXT area in TEXT mode, 7902h bit 3).
; Out: Cy = 0 when loaded; Cy = 1 on error (94h = not found, 10h syntax).
; A = (ERRCODE) in both cases: on success it is the OLD value (cleared here
; first), so test Cy, not A. Keeps BC DE HL. After a BASIC load: password
; flag (79D9h bit 4) cleared, IORESET, CLRRUNFL.
; Here: SAVE "P1" (3 lines, 18h bytes), empty the program, LOAD "P1"
; (size back to 18h), then LOAD "XX" (missing file).
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @expect mem 1F00 00 00 18 00
; @expect mem 1F04 01
; @expect mem 1F05 94
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, p1-1
        call    FILESAVE                ; P1.BAS = the 3-line program
        ret     c
        ld      hl, (BASSTART)          ; empty the program
        inc     hl
        ld      (hl), 0FFh
        ld      (BASEND), hl
        xor     a
        ld      (ERRCODE), a
        ld      ix, p1-1
        FAR     V_LOADST                ; LOAD "P1"
        ld      (1F00h), a
        ld      a, 0
        rla
        ld      (1F01h), a
        ld      hl, (BASEND)
        ld      de, (BASSTART)
        or      a
        sbc     hl, de
        ld      (1F02h), hl
        ld      ix, xx-1
        FAR     V_LOADST                ; LOAD "XX": no such file
        ld      (1F05h), a
        ld      a, 0
        rla
        ld      (1F04h), a
        ret
p1:     defm    "\"P1\"", 0Dh
xx:     defm    "\"XX\"", 0Dh
