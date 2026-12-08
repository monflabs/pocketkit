; The "... DELETE OK? (Y)" questions: CLRBAS (BCF1h) and CLRTXT (BCF7h).
; In: A = screen row 0-5.  The row is cleared, "BASIC DELETE OK? (Y)" or
; "TEXT DELETE OK? (Y)" is printed at its column 0, and the routine waits
; for a key (the question stays on the screen).  Out: A = the character;
; Y -> Cy = 1 and Z = 1; any other key -> Cy = 0, Z = 0 (BREAK gives A = 05h,
; RETURN 0Dh).  Nothing is deleted: the caller does that (TXT2BAS and BAS2TXT
; ask on row 5 when memory runs out).  AF, BC, DE, HL are destroyed.
; Pitfall: the BASIC and TEXT mode keys are acted on, as in the ROM's
; menus: they leave your program for that mode.
; Here: CLRBAS on row 2 answered with Y (key 07h), then CLRTXT on row 3
; answered with J (key 0Fh).  1F00h = A, Cy, Z for each call.
; The program set up by @setup is still there afterwards.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @keys 07 0F
; @expect text 2 "BASIC DELETE OK? (Y)"
; @expect text 3 "TEXT DELETE OK? (Y)"
; @expect mem 1F00 59 01 01  4A 00 00
; @expect mem 79E3 3320
; @expect mem 201C 000A04
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        CLRSCR
        ld      a, 2                    ; row 2
        call    CLRBAS
        ld      hl, 1F00h
        call    flags
        ld      a, 3                    ; row 3
        call    CLRTXT
        ld      hl, 1F03h
        ; fall through

; flags: (HL) = A, (HL+1) = Cy, (HL+2) = Z
flags:  ld      (hl), a
        inc     hl
        push    af
        ld      a, 0
        adc     a, a                    ; A = Cy (ld keeps the flags)
        ld      (hl), a
        inc     hl
        pop     af
        ld      (hl), 0
        ret     nz
        inc     (hl)
        ret
