; CIRCLE two ways (bank 0Dh, through FARCALL).
; 1) 0D:FFCAh is the BASIC statement handler. Point IX at the byte BEFORE
;    the argument text (plain ASCII, ended by 0Dh); the arguments are those
;    of the BASIC statement: (x,y),r[,start,end,ratio[,S|R|X[,fill 0-6]]].
;    Cy = 1 and an error code in 7F34h if the text is wrong.
; 2) 0D:FFC4h takes a 32-byte block at HL (copied to 7C00h): x, y, r as
;    16-bit words, start angle, end angle and ratio as 8-byte BCD numbers,
;    then mode (0 R, 1 S, 2 X) and fill pattern (0 = none).
;    Also clear 7C6Dh/7C6Eh (the "negative angle = draw radius" flags).
; Both need 1440 free bytes after the BASIC program (error otherwise) and
; use 7C00h-7C6Fh as work space. IX and IY are changed.
; Result 0200h = Cy and 0201h = error code of a call with a missing radius.
; @expect pixel 40 8 1
; @expect pixel 40 23 0
; @expect pixel 25 23 1
; @expect pixel 100 23 1
; @expect pixel 101 23 0
; @expect pixel 100 33 1
; @expect mem 0200 0110
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR

        xor     a
        ld      (7C6Dh), a
        ld      (7C6Eh), a
        ld      hl, block
        call    circblk         ; circle at (40,23), r = 15

        ld      ix, args - 1
        call    circle          ; ellipse at (100,23) with fill pattern 2

        ld      ix, bad - 1
        call    circle          ; no radius: syntax error
        ld      a, 0
        rla
        ld      (0200h), a      ; Cy
        ld      a, (ERRCODE)
        ld      (0201h), a      ; BASIC error code (BCD)
        ret

circblk:
        FSTUB   V_CIRCBLK
circle: FSTUB   V_CIRCLE

block:  defw    40, 23, 15                      ; x, y, radius
        defb    00h, 00h, 00h, 00h, 00h, 00h, 00h, 00h  ; start angle 0
        defb    00h, 20h, 36h, 00h, 00h, 00h, 00h, 00h  ; end angle 360
        defb    00h, 00h, 10h, 00h, 00h, 00h, 00h, 00h  ; ratio 1
        defb    1                               ; mode S (set)
        defb    0                               ; no fill
args:   defm    "(100,23),20,,,0.5,,2"
        defb    0Dh
bad:    defm    "(10,10)"
        defb    0Dh
