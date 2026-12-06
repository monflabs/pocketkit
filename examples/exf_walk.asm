; Walk the BASIC program and print each line number.
; A line is  [number hi][number lo][len][len bytes of tokens ending 0Dh];
; the program sits between the FFh markers at (79E1h) and (79E3h).
; NEXTLINE (BD7Bh) moves the line pointer (7F3Ah), which holds the address
; of the line-number high byte, to the next line; Cy=1 when there is none.
; The @setup lines store this program (as the ROM itself tokenises it):
;   10 A=5 / 20 PRINT A / 30 GOTO 10
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @expect text 0 "10"
; @expect text 1 "20"
; @expect text 2 "30"
; @expect text 3 ""
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR                  ; clear the screen
        ld      hl, (BASSTART)
        inc     hl                      ; first line
        ld      a, (hl)
        inc     a
        ret     z                       ; FFh: empty program
        ld      (LINEPTR), hl
        ld      de, 0000h               ; row 0, column 0
line:   ld      hl, (LINEPTR)
        ld      a, (hl)                 ; line number, big-endian
        inc     hl
        ld      l, (hl)
        ld      h, a
        push    de
        call    putdec
        pop     de
        inc     d                       ; next row
        push    de
        call    NEXTLINE                ; (7F3Ah) -> next line; destroys DE
        pop     de
        jr      nc, line
        ret

; putdec: print HL (0-65535) in decimal at row D, column E, no leading zeros.
putdec: ld      bc, -10000
        call    digit
        ld      bc, -1000
        call    digit
        ld      bc, -100
        call    digit
        ld      bc, -10
        call    digit
        ld      a, l
        jr      out                     ; units: always printed
digit:  ld      a, -1
dloop:  inc     a                       ; A = HL / 10^n by repeated subtraction
        add     hl, bc
        jr      c, dloop
        sbc     hl, bc                  ; undo the last step (Cy=0 here)
        or      a
        jr      nz, out                 ; non-zero digit: print it
        bit     7, e                    ; E bit 7 = "a digit was printed"
        ret     z                       ; leading zero: skip
out:    set     7, e
        add     a, '0'
        push    hl
        push    de
        res     7, e
        call    PUTCHR
        pop     de
        pop     hl
        inc     e
        ret
