; File/IO error message 03:FFAFh (FERRMSG): text for a BASIC error code, wait for CLS
; Far call 03:FFAFh (-> 03:CD1Bh), used by the TEXT-editor file menus.
; In: A = BASIC error code, C = screen row.  A = 0: returns at once (Z = 1).
; Otherwise the row shows a message chosen from A: 40h/41h ILLEGAL LINE NO.,
; 55h/60h MEMORY OVER, 82h " VERIFY ERROR", 80h/81h/83h-8Fh " I/O DEVICE
; ERROR", 94h FILE NOT FOUND, 95h ILLEGAL FILE NAME, 96h " FILE MODE ERROR",
; 97h FILE TOO MUCH, anything else " OTHER ERROR".  Then it waits (GETCHR,
; mode keys leave!) until CLS or SHIFT+CLS; the text stays on the screen.
; Destroys AF BC DE HL.  Here: 94h on row 2, 82h on row 3, then A = 0.
; 1F00h = A and Z after the A = 0 call.
; @keys 50 50
; @expect text 2 " FILE NOT FOUND"
; @expect text 3 " VERIFY ERROR"
; @expect mem 1F00 00 01
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        CLRSCR
        ld      a, 94h                  ; error 94h
        ld      c, 2                    ; row 2
        FAR     V_FERRMSG               ; waits for CLS
        ld      a, 82h
        ld      c, 3
        FAR     V_FERRMSG
        xor     a
        ld      c, 4
        FAR     V_FERRMSG               ; A = 0: returns at once, Z = 1
        ld      (1F00h), a
        ld      a, 0
        jr      nz, nz1
        inc     a
nz1:    ld      (1F01h), a
        ret
