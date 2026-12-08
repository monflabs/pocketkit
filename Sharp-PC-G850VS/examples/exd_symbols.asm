; Status symbols (annunciators). They live in LCD column 144, one byte per
; screen row. SYMREDRAW (BFE8h) draws them from the flag bytes 7901h-7904h;
; SYMDISP (BC7Ch) does the same from any 4-byte block at HL, so you can
; light any combination. Here: all symbols on (block FF FF FF FF), then the
; normal state plus the PRINT symbol (7904h bit 6).
; LDPSTR (BD00h) with E = 24 reads column 144 back (E is a text column, x6).
; @expect mem 0200 4A08A18452D5
; @expect mem 0208 020000045010
        include "g850.inc"
        org     0100h

        ld      hl, allon
        call    SYMDISP         ; HL -> 4 flag bytes like 7901h-7904h
        ld      hl, 0200h
        call    readsym

        ld      hl, 7904h
        set     6, (hl)         ; PRINT (= LPRINT) symbol
        call    SYMREDRAW       ; redraw from 7901h-7904h
        ld      hl, 0208h
        call    readsym
        ret

; readsym: copy column 144 of rows 0-5 to (HL)
readsym:
        ld      d, 0
rs1:    ld      e, 24           ; text column 24 = pixel column 144
        ld      b, 1
        push    de
        call    LDPSTR          ; B bytes from row D, column E*6 -> (HL)
        pop     de
        inc     hl
        inc     d
        ld      a, d
        cp      6
        jr      nz, rs1
        ret

allon:  defb    0FFh, 0FFh, 0FFh, 0FFh
