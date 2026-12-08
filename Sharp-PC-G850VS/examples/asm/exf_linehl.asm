; LINEFNDHL (BF61h) and MEMCHK (BF49h) on the program
; 10 A=5 / 20 PRINT A / 30 GOTO 10 (lines at 201Ch, 2023h, 202Ah; the FFh
; end marker at (79E3h) = 2033h).
; LINEFNDHL: as LINEFIND, line number in (7F18h), but the search starts at
;   HL (a line's number high byte) instead of the program start. Found:
;   Cy = 0, HL = the line. A number below the start line is not found:
;   Cy = 1, 7F34h = 40h, HL = the start line.
; MEMCHK: IY = pointer -> flags of (79E3h) - IY: Cy = 1 if IY is past the
;   end marker, Z = 1 if IY is the end marker. DE = IY; HL and IY are kept.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @expect mem 7000 2A20 00 2320 01 40
; @expect mem 7010 00 00 00 01 01 00 3420 5555 3420
        include "g850.inc"
        org     0100h

        ld      hl, 30          ; line 30, searching from line 20
        ld      (7F18h), hl
        ld      hl, 2023h
        call    LINEFNDHL
        ld      (7000h), hl     ; 202Ah
        call    carry
        ld      (7002h), a      ; 0

        ld      hl, 10          ; line 10, searching from line 20
        ld      (7F18h), hl
        ld      hl, 2023h
        call    LINEFNDHL
        ld      (7003h), hl     ; 2023h: where the search started
        call    carry
        ld      (7005h), a      ; 1
        ld      a, (ERRCODE)
        ld      (7006h), a      ; 40h

        ld      hl, 5555h
        ld      iy, 2020h       ; inside the program: Cy = 0, Z = 0
        call    MEMCHK
        call    flags
        ld      (7010h), bc
        ld      iy, 2033h       ; the end marker: Cy = 0, Z = 1
        call    MEMCHK
        call    flags
        ld      (7012h), bc
        ld      iy, 2034h       ; past it: Cy = 1, Z = 0
        call    MEMCHK
        call    flags
        ld      (7014h), bc
        ld      (7016h), de     ; DE = IY = 2034h
        ld      (7018h), hl     ; HL kept
        ld      (701Ah), iy     ; IY kept
        ret

; carry: A = Cy (0/1)
carry:  ld      a, 0
        rla
        ret

; flags: C = Cy (0/1), B = Z (0/1), stored as "Cy Z"; keeps DE HL
flags:  push    af
        pop     bc              ; C = F
        ld      a, c
        and     1
        ld      b, a            ; B = Cy for now
        ld      a, c
        rlca
        rlca                    ; Z (bit 6) -> bit 0
        and     1
        ld      c, b            ; C = Cy
        ld      b, a            ; B = Z
        ret
