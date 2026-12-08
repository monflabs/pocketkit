; RETARRAY error paths: no argument, not enough memory, size overflow.
; Typed in RUN mode (CLS clears each error message):
;   CALL 259        no argument: Cy=1, Z=1, A=0               -> 1F00
;   CALL 262,X()    X(255,15) = 32 KB: Cy=1, Z=0, A=60h       -> 1F02
;   CALL 265,Y()    Y(255,255) = 512 KB: also 60h (the size
;                   overflow is caught)                         -> 1F04
;   PRINT 5         BASIC still works after the errors
; 1F0x = A, F&41h. 1F10 = (79FCh) before, 1F12/1F14 = (79FCh) after each
; failing call: unchanged, nothing was half-created.
; @jump
; @keys 13 09 29 29 1E 2D 35 3E 28 13 09 29 29 1E 2D 36 2D 18 12 46 40 28 50 13 09 29 29 1E 2D 36 35 18 07 46 40 28 50 39 05 31 16 06 1E 35 28
; @expect halt
; @expect mem 1F00 0041 6001 6001
; @expect mem 1F0F 02 0077 0077 0077
; @expect text 0 "PRINT 5"
; @expect text 1 "                      5."
        include "g850.inc"
        include "g850mac.inc"
        org     0100h
        jp      main
        jp      h1              ; 0103h = CALL 259
        jp      h2              ; 0106h = CALL 262
        jp      h3              ; 0109h = CALL 265

h1:     ld      b, 4
        ld      c, 0
        ld      hl, 1F00h
        jr      try
h2:     ld      b, 255
        ld      c, 15
        ld      hl, 1F02h
        jr      try
h3:     ld      b, 255
        ld      c, 255
        ld      hl, 1F04h
try:    push    hl
        xor     a
        call    getarr
        pop     hl
        push    af
        ld      (hl), a
        inc     hl
        pop     bc              ; C = F
        ld      a, c
        and     41h
        ld      (hl), a
        ld      hl, (79FCh)     ; variable table start after the call
        ld      a, (1F0Fh)
        inc     a
        ld      (1F0Fh), a
        cp      2
        jr      c, first
        ld      (1F14h), hl
        ret
first:  ld      (1F12h), hl
        ret

getarr: RETARRAY
        ret

main:   ld      hl, 1F00h
        ld      de, 1F01h
        ld      bc, 1Fh
        ld      (hl), 0
        ldir
        ld      hl, (79FCh)
        ld      (1F10h), hl
        ld      a, 0FFh         ; 1F0F counts calls; CALL 259 makes it 0
        ld      (1F0Fh), a
        TOBASIC
