; Add a line to the BASIC program from machine code.
; 1. TOKENIZE (BEE3h): IX = text-1, IY = buffer-1 -> tokens at IY+1 ...
;    up to the 0Dh, which IY points at on return.  Keywords become FEh xx;
;    the buffer must not cross a 256-byte page.  A line number after GOTO
;    becomes 1Fh hi lo when ':' or the end of the line follows it.
; 2. LINEFIND the new number: Cy=1 (not there) leaves (7F3Ah) on the next
;    higher line or on the end marker - exactly where the line must go.
; 3. MEMINS the 3-byte header + tokens there and fill the gap.
; Then list the whole program with LISTLINE.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @expect text 0 "10:A=5"
; @expect text 1 "15:PRINT A*2"
; @expect text 2 "20:PRINT A"
; @expect text 3 "30:GOTO 10"
; @expect mem 2023 000F 06 FE 60 41 2A 32 0D
; @expect mem 79E3 3C20
        include "g850.inc"
        org     0100h

NEWLINE equ     15

        ld      ix, text-1
        ld      iy, 7CFFh               ; tokens go to 7D00h
        call    TOKENIZE
        ret     c
        push    iy
        pop     hl
        ld      de, 7CFFh
        or      a
        sbc     hl, de                  ; L = token bytes including the 0Dh
        ld      a, l
        ld      (tlen), a

        ld      hl, NEWLINE
        ld      (7F18h), hl
        call    LINEFIND
        ret     nc                      ; already exists: not handled here
        ld      hl, (LINEPTR)           ; insert in front of the next line
        ld      a, (tlen)
        add     a, 3
        ld      c, a
        ld      b, 0
        call    MEMINS                  ; HL is kept
        ret     c
        ld      (hl), NEWLINE / 256     ; line number, big-endian
        inc     hl
        ld      (hl), NEWLINE % 256
        inc     hl
        ld      a, (tlen)
        ld      (hl), a                 ; length byte
        inc     hl
        ex      de, hl
        ld      hl, 7D00h
        ld      c, a
        ld      b, 0
        ldir                            ; the tokens

        ld      a, ' '                  ; list the program
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR
        ld      hl, (BASSTART)
        inc     hl
        ld      (LINEPTR), hl
        ld      d, 0
list:   push    de
        call    LISTLINE
        ld      hl, LINEBUF
        ld      b, 0
cnt:    ld      a, (hl)
        cp      0Dh
        jr      z, prt
        inc     hl
        inc     b
        jr      cnt
prt:    pop     de
        push    de
        ld      e, 0
        ld      hl, LINEBUF
        call    PUTSTR
        call    NEXTLINE
        pop     de
        inc     d
        jr      nc, list
        ret

text:   defm    "PRINT A*2"
        defb    0Dh
tlen:   defb    0
