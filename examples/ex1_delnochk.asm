; DELETE without the mode and password checks: 01:FF2C (E3F9h), no caller.
; It is the DELETE statement (01:FFB5) entered after its PRO-mode (12h) and
; password tests, so it works in RUN mode and on a protected program. It
; still returns Cy = 0 doing nothing when the program is empty.
; IX = argument - 1: n, n-, -m or n-m (as DELETE); set RUNFLAGS bit 1 so the
; line search starts at the program start. Errors 40h, 44h, 10h.
; Program: 10 A=5 / 20 PRINT A / 30 GOTO 10; DELETE 20- in RUN mode.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @expect mem 201C 00 0A 04 41 3D 35 0D FF
; @expect mem 79E3 23 20
; @expect mem 1F00 00 44
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      hl, RUNFLAGS
        set     1, (hl)
        ld      ix, bad-1               ; 30-10: m < n
        FAR     V_DELLNRANGE
        ld      a, (ERRCODE)
        ld      (1F01h), a              ; 44h
        ld      ix, args-1              ; 20-
        FAR     V_DELLNRANGE
        sbc     a, a
        ld      (1F00h), a              ; 00
        ld      hl, RUNFLAGS
        res     1, (hl)
        ret

args:   defm    "20-"
        defb    0Dh
bad:    defm    "30-10"
        defb    0Dh
