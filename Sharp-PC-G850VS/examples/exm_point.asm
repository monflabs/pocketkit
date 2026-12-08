; GPOINT / GPOINTHL: read dots like BASIC POINT (A = 1 set, 0 clear, FFh off screen).
; @expect mem 1F00 0100FFFF01
; @expect reg cy 0
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        CLRSCR
        GINIT   GM_SET
        GPSET   100, 5
        GPOINT  100, 5          ; set
        ld      (1F00h), a
        GPOINT  101, 5          ; clear
        ld      (1F01h), a
        GPOINT  144, 0          ; x off screen
        ld      (1F02h), a
        GPOINT  -1, 0           ; negative
        ld      (1F03h), a

        ld      hl, 99          ; computed coordinates: x in HL, y in DE
        inc     hl
        ld      de, 5
        GPOINTHL                ; (100,5) -> 1
        ld      (1F04h), a
        ret
