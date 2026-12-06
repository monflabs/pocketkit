; BGOSUB failure cases. Typed (PRO mode, then RUN mode; CLS clears messages):
;   10 CALL 259:C=C+1:END
;   100 A=1/0:RETURN
;   200 END
;   400 STOP:RETURN
;   RUN        1st call: BGOSUB "300", no such line: the macro returns
;              Cy = 1, A = 40h without running anything; the program goes on
;   CALL 259   2nd call, direct mode: BGOSUB "100" returns Cy = 1, A = 12h
;   RUN        3rd call: BGOSUB "200", END inside: the program ends quietly
;              and the code after the macro is not reached
;   RUN        4th call: BGOSUB "100", division by zero inside: BASIC shows
;              ERROR 21 IN 100 and the code after the macro is not reached
;   RUN        5th call: BGOSUB "400", STOP inside: BASIC shows BREAK IN 400
;              and the code after the macro is not reached
;   CONT       the subroutine's RETURN comes back to the macro's text, whose
;              CALL finds the frame given up: the macro returns to BASIC,
;              which goes on after CALL 259 in line 10 (C=C+1), and the code
;              after the macro still does not run
;   PRINT C    2: C=C+1 ran after call 1 and after CONT (RUN keeps A-Z)
; 1F04/1F05 = A, FFh if Cy (call 1)   1F02/1F03 = A, FFh if Cy (call 2)
; 1F10 + n = 55h if the code after the macro ran in call n: 1, 2 yes; 3-5 no
; 1F0F = number of calls
; @jump
; @keys 19 2C 24 1E 13 09 29 29 1E 2D 35 3E AA 13 26 13 27 2C AA 04 16 0B 28 2C 24 24 1E 09 26 2C 3F 24 AA 05 04 06 08 05 16 28 2D 24 24 1E 04 16 0B 28 34 24 24 1E 0A 06 32 39 AA 05 04 06 08 05 16 28 19 05 08 16 28 50 13 09 29 29 1E 2D 35 3E 28 50 05 08 16 28 05 08 16 28 50 05 08 16 28 50 13 32 16 06 28 39 05 31 16 06 1E 13 28
; @expect halt
; @expect mem 1F02 12FF 40FF
; @expect mem 1F0F 05 00 55 55 00 00 00
; @expect mem 79F4 50
; @expect text 0 "CONT"
; @expect text 1 "PRINT C"
; @expect text 2 "                      2."
; @expect text 3 ">"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h
        jp      main

handler:
        ld      hl, 1F0Fh
        inc     (hl)
        ld      a, (hl)
        cp      1
        jp      z, first
        cp      3
        jp      z, third
        cp      5
        jp      z, fifth
        BGOSUB  "100"           ; 2nd: direct mode; 4th: error inside
        ld      (1F02h), a
        sbc     a, a            ; FFh if Cy
        ld      (1F03h), a
        jp      mark
fifth:  BGOSUB  "400"           ; STOP inside: never comes back
        jp      mark
third:  BGOSUB  "200"           ; END inside: never comes back
        jp      mark
first:  BGOSUB  "300"           ; no such line: Cy = 1, A = 40h, nothing run
        ld      (1F04h), a
        sbc     a, a
        ld      (1F05h), a
mark:   ld      a, (1F0Fh)      ; 1F10 + call number = 55h: came back
        add     a, 10h
        ld      l, a
        ld      h, 1Fh
        ld      (hl), 55h
        ret

main:   ld      hl, 1F00h
        ld      de, 1F01h
        ld      bc, 1Fh
        ld      (hl), 0
        ldir
        TOBASIC
