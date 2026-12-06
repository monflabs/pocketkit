; Find program lines by label or number: PARSELREF, FINDLINE, GOTOLINE, LN2BUF.
; PARSELREF (BF73h): IX = text - 1 -> a line reference: *label or "label"
;   gives a string in X (A = FFh), digits give a number in X (A = FFh), a
;   1Fh hi lo token gives (7F18h) = the number (A = 0, Z = 1).
; FINDLINE (BE6Eh): X = line number or label string -> (7F3Ah) = IX = HL =
;   the line, (7F3Ch) = its number. A label matches a line that starts with
;   *label or "label". Not found: Cy = 1, 7F34h = 40h.
; GOTOLINE (BF67h): the same, but (7F3Ah) = line + 2 (the length byte, the
;   interpreter's "byte before the first statement") and IX is preserved.
; LN2BUF (BBC8h): line at (7F3Ah) -> 7C00h as "number space text", 0Dh.
; Program: 10 A=5 / 20 PRINT A / 30 GOTO 10 / 40 *AB:PRINT 1 / 50 "XY":PRINT 2
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0D0028082A41423AFE60310D00320922585922
; @setup w 2045 3AFE60320DFF
; @setup w 79E3 4A20
; @expect text 0 "40 *AB:PRINT 1"
; @expect text 1 "30 GOTO 10"
; @expect mem 1F00 4020 40
        include "g850.inc"
        include "g850mac.inc"

        org     0100h
        CLRSCR

        ld      ix, ref1 - 1    ; *AB
        call    PARSELREF       ; X = "AB"
        ret     c
        call    FINDLINE        ; (7F3Ah) = line 40
        ret     c
        call    LN2BUF
        ld      d, 0
        call    show

        ld      ix, ref2 - 1    ; "XY"
        call    PARSELREF
        ret     c
        call    GOTOLINE        ; (7F3Ah) = line 50 + 2
        ret     c
        ld      hl, (LINEPTR)
        ld      (1F00h), hl     ; 2040h

        ld      ix, ref3 - 1    ; *QQ: no such label
        call    PARSELREF
        ret     c
        call    FINDLINE        ; Cy = 1
        ld      a, (ERRCODE)
        ld      (1F02h), a      ; 40h

        ld      ix, ref4 - 1    ; 1Fh 00h 1Eh, as stored after GOTO
        call    PARSELREF       ; A = 0: (7F18h) = 30
        ret     c
        call    LINEFIND        ; a number: LINEFIND searches from the start
        ret     c
        call    LN2BUF
        ld      d, 1
        ; fall through
; show: print the 0Dh-terminated text at 7C00h on row D
show:   ld      hl, INBUF
        ld      b, 0
len:    ld      a, (hl)
        cp      0Dh
        jr      z, put
        inc     hl
        inc     b
        jr      len
put:    ld      hl, INBUF
        ld      e, 0
        jp      PUTSTR

ref1:   defm    "*AB:"
        defb    0Dh
ref2:   defb    22h, "XY", 22h, 0Dh
ref3:   defm    "*QQ"
        defb    0Dh
ref4:   defb    1Fh, 00h, 1Eh, 0Dh
