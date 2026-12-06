; Copy an integer literal into a token buffer: 01:FFE8 (DB36h), no caller.
; A tokeniser helper (its siblings 01:DB45h and 01:DB4Fh copy &H and decimal
; literals for TOKENIZE). HL = source text, DE = output. It sets 7F33h bit 1
; and parses with NUMLIT (BE4Dh), which then reads digits only (spaces
; between digits are skipped, '.' and 'E' stop it); the value is left in X
; (7F10h). The characters it read are copied to (DE) without the spaces,
; letters upper-cased. Out: HL = next source character, DE = next output
; byte, A = last character copied, Cy = 0. Nothing parsed: nothing copied
; (a '.' at HL is copied alone). If E wraps to 00h (output reached the end of its
; 256-byte page) it stops with Cy = 1, A = 0.
; "1 2.5" -> "12", X = 12, HL on the '.'; "X" -> nothing.
; @expect mem 1F10 31 32 00
; @expect mem 1F00 2E 12 1F 00 58 12 1F 00 10 12
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      hl, src1
        ld      de, 1F10h
        FAR     V_NUMCOPY
        ld      a, (hl)
        ld      (1F00h), a              ; '.'
        ld      (1F01h), de             ; 1F12h
        sbc     a, a
        ld      (1F03h), a              ; 00: Cy = 0
        ld      de, (7F11h)             ; X = 12 (7F10h = 00 10 12 ...)
        ld      (1F08h), de
        ld      de, 1F12h
        ld      hl, src2
        FAR     V_NUMCOPY
        ld      a, (hl)
        ld      (1F04h), a              ; 'X': not moved
        ld      (1F05h), de             ; 1F12h: nothing copied
        xor     a
        ld      (1F07h), a
        ret

src1:   defm    "1 2.5"
        defb    0Dh
src2:   defm    "X"
        defb    0Dh
