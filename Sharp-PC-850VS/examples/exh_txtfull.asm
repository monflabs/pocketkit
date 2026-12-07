; TXT2BAS (BD9Fh) when memory is short: it converts lines until the next
; one does not fit, then asks "TEXT DELETE OK? (Y)" on row 5 (CLRTXT).
;  - other key: stops.  The program holds the lines converted so far, the
;    TEXT area is untouched.  Cy = 0, Z = 0, A = the key's character.
;  - Y: clears row 5, deletes the TEXT lines already converted (which
;    frees their memory) and goes on; it does not ask again.  At the end
;    the whole TEXT area is deleted.  Cy = 0, Z = 1, A = 0.
; BAS2TXT (BDA5h) does the same with "BASIC DELETE OK? (Y)".
; Here (79FCh), the bottom of the variables, is lowered to 2045h so that
; only 11 bytes are free.  TEXT = 10 A=5 / 20 PRINT A / 30 GOTO 10.
; First call answered with J (key 0Fh): only line 10 converted (1F00h:
; A, Cy, Z, then the program end (79E3h)).  Second call answered with Y:
; all three lines are in the program, the TEXT area is empty (FF FF).
; @setup w 2019 FF 000A04413D350D 0014085052494E5420410D 001E08474F544F2031300D FF FF FF
; @setup w 7973 19203720
; @setup w 79E1 38203920
; @setup w 79FC 4520
; @keys 0F 07
; @expect mem 1F00 4A 00 00 4020
; @expect mem 1F05 00 00 01
; @expect mem 7973 19201A20
; @expect mem 79E1 1B203320
; @expect mem 2019 FFFF FF 000A04413D350D 001404FE60410D 001E06FE2B1F000A0D FF
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        CLRSCR
        call    TXT2BAS                 ; answered with J
        ld      hl, 1F00h
        call    flags
        ld      de, (BASEND)
        ld      (hl), e
        inc     hl
        ld      (hl), d
        call    TXT2BAS                 ; answered with Y
        ld      hl, 1F05h

; flags: (HL) = A, (HL+1) = Cy, (HL+2) = Z; HL += 3
flags:  ld      (hl), a
        inc     hl
        push    af
        ld      a, 0
        adc     a, a
        ld      (hl), a
        inc     hl
        pop     af
        ld      (hl), 0
        jr      nz, nz1
        inc     (hl)
nz1:    inc     hl
        ret
