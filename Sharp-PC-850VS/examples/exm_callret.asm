; RETNUM / RETSTR / STXVAR: return values from a CALL routine to BASIC.
; The program goes to the BASIC prompt; then this is typed in RUN mode (A = 7):
;   CALL 259,A*3,R,S$,AB$   X = A*3 -> R (RETNUM) and Z (STXVAR 'Z');
;                           "HELLO WORLD" -> S$ (7 chars) and AB$ (created)
;   PRINT Z / PRINT S$ / PRINT R+1 / PRINT AB$   BASIC sees the values
;   CALL 259,1,S$           RETNUM into a string variable: Cy=1 Z=0 A=90h;
;                           BASIC then stops with ERROR 10 on ",S$"
; 1F00 = A and F&41h of the failing call.
; @jump
; @setup w 78C8 0000700000000000
; @keys 13 09 29 29 1E 2D 35 3E 18 09 37 2E 18 05 18 0A 85 18 09 15 85 28 39 05 31 16 06 1E 11 28 39 05 31 16 06 1E 0A 85 28 39 05 31 16 06 1E 05 27 2C 28 39 05 31 16 06 1E 09 15 85 28 13 09 29 29 1E 2D 35 3E 18 2C 18 0A 85 28
; @expect halt
; @expect mem 1F00 9001
; @expect mem 7840 0010210000000000
; @expect mem 7800 0010210000000000
; @expect mem 7838 F548454C4C4F2057
; @expect text 0 "PRINT R+1"
; @expect text 1 "                     22."
; @expect text 2 "PRINT AB$"
; @expect text 3 "HELLO WORLD"
; @expect text 4 "CALL 259,1,S$"
; @expect text 5 "ERROR 10"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h
        jp      main

; ---- CALL 259,x,numvar,strvar,strvar  (0103h)
handler:
        ARGNUM                  ; X = x
        ret     c
        RETNUM                  ; X -> numeric variable
        jp      c, fail
        STXVAR  'Z'             ; and into Z, no argument needed
        ld      hl, text
        ld      b, textlen
        RETSTR                  ; text -> string variable
        jp      c, fail
        ld      hl, text
        ld      b, textlen
        RETSTR
        jp      c, fail
        ret
fail:   ld      (1F00h), a
        push    af
        pop     bc
        ld      a, c
        and     41h             ; Z and Cy
        ld      (1F01h), a
        ret

text:   defm    "HELLO WORLD"
textlen equ     $ - text

main:   xor     a
        ld      (1F00h), a
        ld      (1F01h), a
        TOBASIC
