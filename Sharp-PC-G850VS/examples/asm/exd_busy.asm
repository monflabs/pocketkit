; The BUSY symbol. SYM0ON (BFCAh) sets 7901h bit 0 and SYM0OFF (BE44h)
; clears it; each redraws only the symbol byte of screen row 5 (LCD column
; 144), where BUSY is bit 6 (40h). HDCOPY uses them while it prints.
; LDPSTR with E = 24 reads the symbol column.
; 0200h = row-5 symbol byte after SYM0ON, 0201h = 7901h then,
; 0202h = the byte after SYM0OFF, 0203h = 7901h then.
; @expect mem 0200 40 01 00 00
        include "g850.inc"
        org     0100h

        ld      hl, LOCKFLAGS
        ld      (hl), 0         ; no CAPS, kana or 2ndF
        call    SYM0ON
        ld      hl, 0200h
        call    readsym
        ld      a, (LOCKFLAGS)
        ld      (0201h), a
        call    SYM0OFF
        ld      hl, 0202h
        call    readsym
        ld      a, (LOCKFLAGS)
        ld      (0203h), a
        ret

readsym:
        ld      b, 1
        ld      de, 0518h       ; row 5, text column 24 = pixel column 144
        jp      LDPSTR
