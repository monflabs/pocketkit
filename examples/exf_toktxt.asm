; TOKTXT (BEE9h): keyword text of a BASIC token.  In: B = token code (the
; byte after FEh).  Out: DE = text, B = length; Z=1 if the code is unused.
; DE points into ROM bank 01h (table at 01:D03Bh), and the far call has
; switched back to the caller's bank on return, so map bank 01h yourself
; before reading the text (here as in ex_bankread.asm).
; @expect text 0 "PRINT"
; @expect text 1 "GOTO"
; @expect text 2 "INKEY$"
; @expect mem 7000 01
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR
        ld      bc, 6000h               ; B = PRINT token, C = row 0
        call    show
        ld      bc, 2B01h               ; GOTO on row 1
        call    show
        ld      bc, 0E902h              ; INKEY$ on row 2
        call    show
        ld      b, 01h                  ; unused code: Z=1
        call    TOKTXT
        ld      a, 0
        jr      nz, $+3
        inc     a
        ld      (7000h), a
        ret

; show: print keyword B on row C
show:   push    bc
        call    TOKTXT
        ld      c, b                    ; length
        ld      b, 0
        di
        ld      a, (7900h)              ; map bank 01h to read the text
        push    af
        ld      a, 01h
        ld      (7900h), a
        call    SETBANK
        ex      de, hl
        ld      de, 7000h+10h           ; copy it to RAM
        push    bc
        ldir
        pop     bc
        pop     af
        ld      (7900h), a
        call    SETBANK
        ei
        ld      b, c
        pop     de                      ; D = old B, E = row
        ld      d, e
        ld      e, 0
        ld      hl, 7000h+10h
        jp      PUTSTR
