; BASIC string functions called from machine code.
; A string value is a descriptor in X: byte 4 = D0h, bytes 5/6 = address,
; byte 7 = length. Results are descriptors too; new text goes into the
; string buffer 7E00h at offset (79F7h), which the call advances.
; LEFT$/RIGHT$/MID$ take the string from the evaluator stack, the last
; number in X, and the argument count in 79F2h. RIGHT$ and MID$ MOVE the
; result to the start of the source text (BASIC's source is always a
; temporary copy in 7E00h), so give them a copy, never your original.
; @expect text 0 "LEN=12"
; @expect text 1 "WORLD"
; @expect text 2 "HELLO!"
; @expect text 3 "ASC=87"
; @expect mem 7E00 574F524C44
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0
        call    RPTCHR
        ld      a, 10h
        ld      (EV_SP), a

        call    copy            ; LEN "HELLO, WORLD"
        call    FN_LEN
        ld      de, 0004h
        call    PRINTX
        ld      hl, tlen
        ld      de, 0000h
        ld      b, 4
        call    PUTSTR

        call    copy            ; MID$(s, 8, 5)
        call    PUSHX
        ld      hl, n8
        call    LOADX
        call    PUSHX
        ld      hl, n5
        call    LOADX
        ld      a, 3
        ld      (EV_ARGC), a
        call    FN_MID          ; X -> "WORLD" at 7E00h
        ld      de, 0100h
        call    PRINTS

        call    copy            ; LEFT$(s, 5) + CHR$ 33
        call    PUSHX
        ld      hl, n5
        call    LOADX
        ld      a, 2
        ld      (EV_ARGC), a
        call    FN_LEFT         ; "HELLO" (7E00h, 5); 79F7h = 5
        ld      de, 0200h
        call    PRINTS
        ld      hl, n33
        call    LOADX
        call    FN_CHR          ; "!" written at 7E05h
        ld      de, 0205h
        call    PRINTS

        call    copy            ; ASC "WORLD" (the copy at 7E07h)
        ld      hl, STRBUF + 7
        ld      a, 5
        call    STRX
        call    FN_ASC          ; 87 = "W"
        ld      de, 0304h
        call    PRINTX
        ld      hl, tasc
        ld      de, 0300h
        ld      b, 4
        call    PUTSTR

        call    copy            ; leave "WORLD" in 7E00h for the check
        call    PUSHX
        ld      hl, n5
        call    LOADX
        ld      a, 2
        ld      (EV_ARGC), a
        jp      FN_RIGHT

; copy: put a fresh copy of the text at 7E00h, X = its descriptor
copy:   ld      hl, text
        ld      de, STRBUF
        ld      bc, textlen
        ldir
        ld      a, textlen
        ld      (STRPOS), a     ; buffer used up to here
        ld      hl, STRBUF
        jp      STRX

text:   defm    "HELLO, WORLD"
textlen equ     $ - text
tlen:   defm    "LEN="
tasc:   defm    "ASC="
n8:     defb    00h, 00h, 80h, 00h, 00h, 00h, 00h, 00h
n5:     defb    00h, 00h, 50h, 00h, 00h, 00h, 00h, 00h
n33:    defb    00h, 10h, 33h, 00h, 00h, 00h, 00h, 00h

        include "math.inc"
