; The line editor's up and down actions (bank 0Dh vectors FFFAh and FFFDh,
; keys 1Eh and 1Fh in EDKEY). They move the cursor one screen row inside a
; logical line longer than one row, and are clamped to the start / end.
; Here a 30-character line (A, B, C, ...) is typed with EDKEY; the first
; character replaces the prompt, and the line wraps: 24 + 6 on rows
; 0-1 (cursor at index 30 = row 1, column 6). Then:
;   up    -> index 6, row 0, column 6
;   up    -> clamped to the start: index 0
;   down  -> index 24, row 1, column 0
;   down  -> clamped to the end: index 30
; 1F00h-1F03h = cursor index (7924h) after each move; 1F04h = PRTCOL,
; PRTROW (the cursor cell) after the first move.
; @expect mem 1F00 06 00 18 1E 06 00
; @expect text 0 "ABCDEFGHIJKLMNOPQRSTUVWX"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        CLRSCR
        ld      a, 0FFh
        ld      (LASTROW), a    ; the line starts on row 0
        call    INPROMPT
        ld      b, 30
        ld      c, 'A'
type:   push    bc
        ld      a, c
        ld      (EDKEYCHR), a
        xor     a
        ld      (EDKEYCHR+1), a ; plain character
        call    EDKEY
        pop     bc
        inc     c
        djnz    type

        FAR     V_EDUP
        ld      a, (EDCURIX)
        ld      (1F00h), a
        ld      hl, (PRTCOL)
        ld      (1F04h), hl
        FAR     V_EDUP
        ld      a, (EDCURIX)
        ld      (1F01h), a
        FAR     V_EDDOWN
        ld      a, (EDCURIX)
        ld      (1F02h), a
        FAR     V_EDDOWN
        ld      a, (EDCURIX)
        ld      (1F03h), a
        ret
