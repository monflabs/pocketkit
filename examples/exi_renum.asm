; Renumber the BASIC program from machine code: RENUM (BB98h).
; IX = text - 1 of the RENUM arguments, "[new][,[old][,step]]" ending with
; 0Dh, exactly as typed after the keyword (defaults 10,first line,10).
; GOTO/GOSUB targets stored as 1Fh hi lo are updated too.
; Errors (Cy = 1, 7F34h): 41h a number would pass 65279, 43h the new start
; is not above the line before "old", 40h "old" does not exist. On error
; the program is unchanged. Afterwards CLRRUNFL (BE26h) has reset the run
; state. An "old" line number is looked up with FINDLINE: set 7F36h bit 1
; (direct mode) first so the search starts at the beginning of the program.
; Program: 10 A=5 / 20 PRINT A / 30 GOTO 10.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @expect mem 1F00 41
; @expect text 0 "100 A=5"
; @expect text 1 "105 PRINT A"
; @expect text 2 "110 GOTO 100"
        include "g850.inc"
        include "g850mac.inc"

        org     0100h
        CLRSCR

        ld      ix, bad - 1     ; 65000,,1000: line numbers would overflow
        call    RENUM
        ld      a, (ERRCODE)
        ld      (1F00h), a      ; 41h, program unchanged

        ld      ix, args - 1    ; 100,,5
        call    RENUM
        ret     c

        ld      hl, (BASSTART)  ; list the program with LN2BUF + NEXTLINE
        inc     hl
        ld      (LINEPTR), hl
        ld      d, 0
loop:   push    de
        call    LN2BUF          ; "number text" at 7C00h
        pop     de
        ld      hl, INBUF
        ld      b, 0
len:    ld      a, (hl)
        cp      0Dh
        jr      z, put
        inc     hl
        inc     b
        jr      len
put:    ld      hl, INBUF
        ld      e, 0
        push    de
        call    PUTSTR
        call    NEXTLINE
        pop     de
        ret     c               ; no more lines
        inc     d
        jr      loop

args:   defm    "100,,5"
        defb    0Dh
bad:    defm    "65000,,1000"
        defb    0Dh
