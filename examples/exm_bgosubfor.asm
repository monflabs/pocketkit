; BGOSUB with FOR loops on both sides. Typed in PRO mode, then RUN:
;   10 S=0:FOR J=1 TO 3:CALL 259:NEXT J:PRINT S;I;J:END
;   100 FOR I=1 TO 4
;   110 S=S+I:NEXT I:RETURN
; Each pass of the J loop CALLs 259 (0103h), which runs BGOSUB "100": the
; subroutine's own FOR loop (over two lines) adds 1+2+3+4 to S. So S is
; 10, 20, 30 after the three calls, and the J loop still works afterwards:
; BASIC prints 30, 5 (I after its loop) and 4 (J after its loop).
; 1F00/1F08/1F10 = S after call 1/2/3, 1F19-1F1B = 55h per call that came
; back, 1F18 = number of calls, 1F20/1F22 = SP before / after (call 3).
; @jump
; @keys 19 2C 24 1E 0A 26 24 AA 0C 32 05 1E 0F 26 2C 1E 06 32 1E 2E AA 13 09 29 29 1E 2D 35 3E AA 16 04 12 06 1E 0F AA 39 05 31 16 06 1E 0A 2A 31 2A 0F AA 04 16 0B 28 2C 24 24 1E 0C 32 05 1E 31 26 2C 1E 06 32 1E 34 28 2C 2C 24 1E 0A 26 0A 27 31 AA 16 04 12 06 1E 31 AA 05 04 06 08 05 16 28 19 05 08 16 28
; @expect halt
; @expect mem 1F00 0010100000000000 0010200000000000 0010300000000000
; @expect mem 1F18 03 55 55 55
; @expect mem 1F20 F87F F87F
; @expect mem 79F4 50
; @expect text 2 "30.5.4."
        include "g850.inc"
        include "g850mac.inc"
        org     0100h
        jp      main

VAR_S   equ     78C8h - 8 * ('S' - 'A')

; ---- CALL 259 from the J loop in line 10
handler:
        ld      (1F20h), sp
        BGOSUB  "100"           ; FOR I=1 TO 4: S=S+I: NEXT I: RETURN
        ld      (1F22h), sp
        ret     c
        ld      hl, 1F18h
        inc     (hl)
        ld      a, (hl)         ; call number 1..3
        add     a, 18h
        ld      e, a
        ld      d, 1Fh
        ld      a, 55h
        ld      (de), a         ; 1F18h + n = 55h
        ld      a, (hl)
        dec     a
        add     a, a
        add     a, a
        add     a, a            ; 8 * (n - 1)
        ld      e, a
        ld      hl, VAR_S
        ld      bc, 8
        ldir                    ; S -> 1F00h + 8 * (n - 1)
        ret

main:   ld      hl, 1F00h
        ld      de, 1F01h
        ld      bc, 2Fh
        ld      (hl), 0
        ldir
        TOBASIC
