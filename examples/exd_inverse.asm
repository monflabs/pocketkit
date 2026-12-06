; Inverse video for part of the screen. The ROM has no character attributes,
; so read the cells back with LDPSTR (BD00h), complement the bytes, and write
; them again with GPF (BFD0h). Both take D = row and E = text column and
; move through B pixel columns of one row.
; @expect text 1 "NORMAL INVERSE NORMAL"
; @expect pixel 41 8 0
; @expect pixel 42 8 1
; @expect pixel 47 8 1
; @expect pixel 47 15 1
; @expect pixel 89 15 1
; @expect pixel 90 15 0
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR
        ld      hl, text
        ld      b, textlen
        ld      de, 0100h
        call    PUTSTR

        ld      de, 0107h       ; row 1, text columns 7..14 ("INVERSE ")
        ld      b, 8 * 6        ; 8 cells x 6 pixel columns
        call    invert
        ret

; invert: complement B pixel columns (B <= 144 - E*6) starting at cell DE
invert: push    bc
        push    de
        ld      hl, buf
        call    LDPSTR          ; read B bytes
        pop     de
        pop     bc
        push    bc
        ld      hl, buf
inv1:   ld      a, (hl)
        cpl
        ld      (hl), a
        inc     hl
        djnz    inv1
        pop     bc
        ld      hl, buf
        jp      GPF             ; write them back

text:   defm    "NORMAL INVERSE NORMAL"
textlen equ     $ - text
buf:    defs    144
