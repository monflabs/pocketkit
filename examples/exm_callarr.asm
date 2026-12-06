; ARGARRAY: pass a whole BASIC array to a CALL routine: CALL 259,M(),K
; Typed in RUN mode:
;   DIM M(1,2)  then  M(1,0)=5  M(0,1)=6  M(1,2)=9  (one per line)
;   CALL 259,M(),K     ARGARRAY -> HL = M(0,0), B = 1, C = 2, A = 8, DE = 6;
;                      the routine copies the 6 elements to 1F10h and returns
;                      the last one, M(1,2), in K (RETNUM)
;   PRINT K            -> 9
;   DIM C(3)  then  CALL 262,C()   1-D: B = 3, C = 0, A = 8, DE = 4 -> 1F0A
;   CALL 259,Q()       Q not DIMed: Cy=1, Z=0, A=31h; BASIC then ERROR 10
; Element order in memory: (0,0) (0,1) (0,2) (1,0) (1,1) (1,2): the last
; index varies fastest, so M(0,1) is element 1, M(1,0) element 3.
; 1F00 B C A E D   1F08 A,F&41h of the failing call   1F0A B C A E D (C())
; 1F10 elements
; @jump
; @keys 0B 31 17 1E 17 46 2C 18 2D 40 28 17 46 2C 18 24 40 26 35 28 17 46 24 18 2C 40 26 36 28 17 46 2C 18 2D 40 26 3E 28 13 09 29 29 1E 2D 35 3E 18 17 46 40 18 10 28 39 05 31 16 06 1E 10 28 0B 31 17 1E 13 46 2E 40 28 13 09 29 29 1E 2D 36 2D 18 13 46 40 28 13 09 29 29 1E 2D 35 3E 18 02 46 40 28
; @expect halt
; @expect mem 1F00 0102080600 000000 3101 0300080400
; @expect mem 1F10 0000000000000000 0000600000000000 0000000000000000
; @expect mem 1F28 0000500000000000 0000000000000000 0000900000000000
; @expect text 1 "                      9."
; @expect text 3 "CALL 262,C()"
; @expect text 5 "ERROR 10"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h
        jp      main
        jp      handler         ; 0103h = CALL 259
        jp      handler2        ; 0106h = CALL 262

; ---- CALL 259,array(),var
handler:
        ARGARRAY
        jp      c, fail
        ld      (1F02h), a      ; element size
        ld      a, b
        ld      (1F00h), a      ; first dimension
        ld      a, c
        ld      (1F01h), a      ; second dimension
        ld      (1F03h), de     ; element count
        push    hl
        push    de
        ld      de, 1F10h       ; copy the 6 elements (6 x 8 bytes)
        ld      bc, 48
        ldir
        pop     hl              ; HL = count
        dec     hl
        add     hl, hl
        add     hl, hl
        add     hl, hl          ; (count - 1) * 8
        pop     de
        add     hl, de          ; address of the last element
        ld      de, REG_X
        ld      bc, 8
        ldir                    ; X = last element
        RETNUM                  ; -> K
        ret
fail:   ld      (1F08h), a
        push    af
        pop     bc
        ld      a, c
        and     41h
        ld      (1F09h), a
        ret

; ---- CALL 262,array(): store what ARGARRAY returns
handler2:
        ARGARRAY
        ret     c
        ld      (1F0Ch), a
        ld      (1F0Dh), de
        ld      a, b
        ld      (1F0Ah), a
        ld      a, c
        ld      (1F0Bh), a
        ret

main:   ld      hl, 1F00h
        ld      de, 1F01h
        ld      bc, 3Fh
        ld      (hl), 0
        ldir
        TOBASIC
