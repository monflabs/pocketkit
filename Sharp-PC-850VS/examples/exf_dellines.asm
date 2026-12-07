; DELLINES (BB3Eh) deletes a range of BASIC lines.
; In: (7F0Ah) = address of the first line to delete (its number high byte),
;     HL = address of the LENGTH byte of the last line to delete.
; It moves the rest of the program down, stores the new end in (79E3h) with
; an FFh marker, then resets the run flags (BE26h) and the I/O streams
; (IORESET BD51h: open files #2/#3 are closed).
; Here: delete line 20 of  10 A=5 / 20 PRINT A / 30 GOTO 10.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @expect mem 201C 000A04413D350D 001E06FE2B1F000A0D FF
; @expect mem 79E3 2C20
        include "g850.inc"
        org     0100h

        ld      hl, 20
        ld      (7F18h), hl
        call    LINEFIND                ; HL = line 20
        ret     c
        ld      (DELFROM), hl           ; first byte to delete
        inc     hl
        inc     hl                      ; its length byte: last line = same line
        jp      DELLINES
