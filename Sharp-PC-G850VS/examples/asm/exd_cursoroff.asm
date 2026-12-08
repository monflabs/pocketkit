; CURSOROFF (BFE5h) removes the cursor at PRTCOL/PRTROW (7920h/7921h), but
; only while the editor waits for input: (79DAh XOR 20h) AND 23h must be 0,
; i.e. 79DAh bit 5 set and bits 0-1 clear. Then:
;   7965h bit 2 = 0: it prints a space;
;   7965h bit 2 = 1 and bit 4 = 1 (cursor shown): it prints the saved
;   character (79E8h);
;   7965h bit 2 = 1 and bit 4 = 0: nothing.
; Here an 'X' stands in for the cursor in columns 0, 2, 4 and 6 of row 0;
; the four calls use the three cases and, last, 79DAh = 0 (nothing).
; @expect text 0 " _B_X_X_"
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR
        ld      hl, row
        ld      b, 8
        ld      de, 0000h
        call    PUTSTR          ; "X_X_X_X_"

        ld      a, 'B'
        ld      (79E8h), a      ; character under the cursor
        ld      a, (79DAh)
        push    af
        ld      a, (7965h)
        push    af

        ld      a, 20h
        ld      (79DAh), a      ; editor waiting for input
        ld      bc, 0000h       ; column 0: bit 2 = 0 -> space
        call    remove
        ld      bc, 1402h       ; column 2: bits 2 and 4 -> 'B'
        call    remove
        ld      bc, 0404h       ; column 4: bit 2 only -> unchanged
        call    remove
        xor     a
        ld      (79DAh), a      ; not in the editor
        ld      bc, 0006h       ; column 6 -> unchanged
        call    remove

        pop     af
        ld      (7965h), a
        pop     af
        ld      (79DAh), a
        ret

; remove: B = 7965h value, C = column (row 0)
remove: ld      a, b
        ld      (7965h), a
        ld      a, c
        ld      (PRTCOL), a
        xor     a
        ld      (PRTROW), a
        jp      CURSOROFF

row:    defm    "X_X_X_X_"
