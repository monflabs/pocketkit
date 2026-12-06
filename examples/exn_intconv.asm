; Number -> integer with a range check: FTOINTM (BF31h) uses the range mode
; in the low nibble of 7F32h. Bit 3 = zero allowed; bits 0-2 = class:
;   0 any 0..65535   1 line number 1..65279   2 signed (needs mode 0Ah)
;   4 0..255         6 0..80                  7 0..22
; Mode 0Ah = signed -32768..32767. The fraction is truncated toward zero.
; Result in DE and 7F18h; Cy=1 with 7F34h=33h if out of range.
; Also: MUL16 (BF4Fh) HL = (7F0Ah) * BC, Cy=1 on overflow, and BCDSHR (BF07h)
; shifts C bytes at DE right by one BCD digit.
; @expect mem 1F00 2EFB 60EA 01012345
; @expect mem 7F34 33
; @expect reg cy 1
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, 0Ah          ; signed, zero allowed
        ld      (FP_IMODE), a
        ld      hl, m1234
        call    LOADX
        call    FTOINTM         ; DE = -1234 = FB2Eh
        ld      (1F00h), de

        ld      hl, 300         ; MUL16: 300 * 200
        ld      (7F0Ah), hl
        ld      bc, 200
        call    MUL16           ; HL = 60000 = EA60h
        ld      (1F02h), hl

        ld      hl, digits      ; 10 12 34 56 -> 01 01 23 45 (the last 6 drops out)
        ld      de, 1F04h
        ld      bc, 4
        ldir
        ld      de, 1F04h
        ld      c, 4
        call    BCDSHR

        ld      a, 04h          ; 1..255, zero NOT allowed
        ld      (FP_IMODE), a
        ld      hl, zero
        call    LOADX
        jp      FTOINTM         ; 0 -> Cy=1, (7F34h) = 33h

m1234:  defb    00h, 38h, 12h, 34h, 70h, 00h, 00h, 00h    ; -1234.7
digits: defb    10h, 12h, 34h, 56h
zero:   defb    0, 0, 0, 0, 0, 0, 0, 0

        include "math.inc"
