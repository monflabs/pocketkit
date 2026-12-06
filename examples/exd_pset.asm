; Plot single points with the ROM's graphics primitive in bank 0Dh
; (vector 0D:FFD0h). HL = x, DE = y, both signed 16-bit; points off the
; screen are ignored. GMODE (777Fh) selects 0 = reset, 1 = set, 2 = XOR.
; The point is drawn only if bit 15 of GPATTERN (777Dh) is 1; the pattern
; is rotated left on every call, so set it to FFFFh for plain points.
; HL and DE are preserved.
; @expect pixel 0 0 1
; @expect pixel 143 47 1
; @expect pixel 70 20 0
; @expect pixel 71 20 1
; @expect pixel 72 20 0
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR

        ld      hl, 0FFFFh
        ld      (GPATTERN), hl  ; solid
        ld      a, 1
        ld      (GMODE), a      ; set

        ld      hl, 0
        ld      de, 0
        call    pset            ; top-left corner
        ld      hl, 143
        ld      de, 47
        call    pset            ; bottom-right corner
        ld      hl, -5
        call    pset            ; off screen: ignored

        ld      de, 20          ; three points at y = 20 ...
        ld      hl, 70
        call    pset
        inc     hl
        call    pset
        inc     hl
        call    pset
        ld      a, 2
        ld      (GMODE), a      ; ... then XOR the first one away
        ld      hl, 70
        call    pset
        xor     a
        ld      (GMODE), a      ; and reset the third one
        ld      hl, 72
        call    pset
        ret

pset:   FSTUB   V_PSET
