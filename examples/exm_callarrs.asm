; ARGARRAY with string arrays: element size 16 or the DIM *len, text in place.
; Typed in RUN mode (one statement per line):
;   DIM N$(2)   N$(1)="AB"   DIM P$(1)*5   P$(1)="XYZ"
;   CALL 259,N$()   B = 2, C = 0, A = 16, DE = 3; copies the 48 bytes to
;                   1F10h and writes "QQ" into N$(2) in place
;   CALL 262,P$()   B = 1, C = 0, A = 5, DE = 2; copies the 10 bytes to 1F40h
;   PRINT N$(2)     -> QQ: BASIC sees the change
; 1F00 B C A E D (N$)   1F08 B C A E D (P$)
; @jump
; @keys 0B 31 17 1E 16 85 46 2D 40 28 16 85 46 2C 40 26 83 09 15 83 28 0B 31 17 1E 39 85 46 2C 40 37 35 28 39 85 46 2C 40 26 83 12 07 11 83 28 13 09 29 29 1E 2D 35 3E 18 16 85 46 40 28 13 09 29 29 1E 2D 36 2D 18 39 85 46 40 28 39 05 31 16 06 1E 16 85 46 2D 40 28
; @expect halt
; @expect mem 1F00 0200100300 000000 0100050200
; @expect mem 1F10 00000000000000000000000000000000
; @expect mem 1F20 41420000000000000000000000000000
; @expect mem 1F30 00000000000000000000000000000000
; @expect mem 1F40 0000000000 58595A0000
; @expect text 3 "PRINT N$(2)"
; @expect text 4 "QQ"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h
        jp      main
        jp      handler1        ; 0103h = CALL 259
        jp      handler2        ; 0106h = CALL 262

; ---- CALL 259,N$(): report, copy, and write "QQ" into element 2
handler1:
        ARGARRAY
        ret     c
        ld      ix, 1F00h
        call    report
        push    hl
        ld      de, 1F10h
        ld      bc, 48          ; 3 elements x 16
        ldir
        pop     hl
        ld      de, 2 * 16      ; element 2
        add     hl, de
        ld      (hl), 'Q'
        inc     hl
        ld      (hl), 'Q'       ; the rest of the element is already 00h
        ret

; ---- CALL 262,P$(): report and copy
handler2:
        ARGARRAY
        ret     c
        ld      ix, 1F08h
        call    report
        ld      de, 1F40h
        ld      bc, 10          ; 2 elements x 5
        ldir
        ret

; store B, C, A, DE at IX (keeps HL)
report: ld      (ix+0), b
        ld      (ix+1), c
        ld      (ix+2), a
        ld      (ix+3), e
        ld      (ix+4), d
        ret

main:   ld      hl, 1F00h
        ld      de, 1F01h
        ld      bc, 4Fh
        ld      (hl), 0
        ldir
        TOBASIC
