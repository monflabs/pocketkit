; BGOSUB: run a BASIC subroutine from machine code and come back.
; Typed in PRO mode, then RUN in RUN mode:
;   10 A=5:CALL 259:PRINT A;B:END
;   100 A=A*2:RETURN
;   200 *DBL:B=B+1:GOSUB 100:RETURN
; The routine at 259 (0103h) runs BGOSUB "100" twice (A = 10, then 20) and
; BGOSUB "*DBL" once (a label; that subroutine does its own GOSUB: B = 1,
; A = 40). It records A after each call; BASIC then goes on with PRINT A;B
; and END.
; 1F00/1F08/1F18 A after each call, 1F10 = 55h (came back), 1F11/1F13 = SP
; before / after (equal), 1F20 = B.
; @jump
; @keys 19 2C 24 1E 09 26 35 AA 13 09 29 29 1E 2D 35 3E AA 39 05 31 16 06 1E 09 2A 15 AA 04 16 0B 28 2C 24 24 1E 09 26 09 37 2D AA 05 04 06 08 05 16 28 2D 24 24 1E 37 0B 15 29 AA 15 26 15 27 2C AA 0D 32 0A 08 15 1E 2C 24 24 AA 05 04 06 08 05 16 28 19 05 08 16 28
; @expect halt
; @expect mem 1F00 0010100000000000 0010200000000000 55 F87F F87F
; @expect mem 1F18 0010400000000000 0000100000000000
; @expect text 2 "40.1."
        include "g850.inc"
        include "g850mac.inc"
        org     0100h
        jp      main

; ---- CALL 259 from line 10
handler:
        ld      (1F11h), sp
        BGOSUB  "100"           ; A = A * 2
        ld      hl, 78C8h       ; variable A
        ld      de, 1F00h
        ld      bc, 8
        ldir
        BGOSUB  "100"           ; again
        ld      hl, 78C8h
        ld      de, 1F08h
        ld      bc, 8
        ldir
        BGOSUB  "*DBL"          ; by label; it does GOSUB 100 itself
        ld      hl, 78C8h
        ld      de, 1F18h
        ld      bc, 8
        ldir
        ld      hl, 78C0h       ; variable B
        ld      de, 1F20h
        ld      bc, 8
        ldir
        ld      a, 55h
        ld      (1F10h), a
        ld      (1F13h), sp
        ret

main:   ld      hl, 1F00h
        ld      de, 1F01h
        ld      bc, 1Fh
        ld      (hl), 0
        ldir
        TOBASIC
