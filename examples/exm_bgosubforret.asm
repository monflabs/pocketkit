; BGOSUB with a subroutine that RETURNs from inside its FOR loop, 30 times.
; Typed in PRO mode, then RUN:
;   10 S=0:FOR J=1 TO 30:CALL 259:NEXT J:PRINT S;I;J:END
;   100 FOR I=1 TO 4
;   110 S=S+I:IF I=2 THEN RETURN
;   120 NEXT I:RETURN
; Each call runs BGOSUB "100", which leaves at I = 2 with its loop unfinished
; (S grows by 3). With a plain GOSUB 100 in line 10, BASIC gives the same
; result (90, 2, 31): the unfinished loop is dropped as usual, nothing piles
; up after 30 calls, and the J loop goes on normally.
; 1F00 = S at the end, 1F08 = number of calls that came back,
; 1F0A/1F0C = SP before / after (last call).
; @jump
; @keys 19 2C 24 1E 0A 26 24 AA 0C 32 05 1E 0F 26 2C 1E 06 32 1E 2E 24 AA 13 09 29 29 1E 2D 35 3E AA 16 04 12 06 1E 0F AA 39 05 31 16 06 1E 0A 2A 31 2A 0F AA 04 16 0B 28 2C 24 24 1E 0C 32 05 1E 31 26 2C 1E 06 32 1E 34 28 2C 2C 24 1E 0A 26 0A 27 31 AA 31 0C 1E 31 26 2D 1E 06 0E 04 16 1E 05 04 06 08 05 16 28 2C 2D 24 1E 16 04 12 06 1E 31 AA 05 04 06 08 05 16 28 19 05 08 16 28
; @expect halt
; @expect mem 1F00 0010900000000000 1E00 F87F F87F
; @expect mem 79F4 50
; @expect text 2 "90.2.31."
        include "g850.inc"
        include "g850mac.inc"
        org     0100h
        jp      main

VAR_S   equ     78C8h - 8 * ('S' - 'A')

; ---- CALL 259 from the J loop in line 10
handler:
        ld      (1F0Ah), sp
        BGOSUB  "100"           ; leaves its FOR loop with RETURN
        ld      (1F0Ch), sp
        ret     c
        ld      hl, 1F08h
        inc     (hl)            ; one more call came back
        ld      hl, VAR_S
        ld      de, 1F00h
        ld      bc, 8
        ldir                    ; S -> 1F00h
        ret

main:   ld      hl, 1F00h
        ld      de, 1F01h
        ld      bc, 0Fh
        ld      (hl), 0
        ldir
        TOBASIC
