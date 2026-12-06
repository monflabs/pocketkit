; RETARRAY: return whole arrays to BASIC, created (DIM) by the routine.
; Typed in RUN mode (none of the arrays exists before):
;   CALL 259,R(),M(),Q$()   creates R(4) = 0,1,4,9,16; M(1,2) with
;                           M(1,2) = 7; Q$(1)*3 = "AB","CDE"
;   PRINT M(1,2) / PRINT Q$(1)    -> 7 / CDE
;   CALL 259,R(),M(),Q$()   again: the arrays exist and are returned as
;                           they are (no DIM error)
;   PRINT R(3)              -> 9
; 1F00 B C A E D for M()   1F08 B C A E D for Q$()   1F0F number of calls
; 1F10 B C A E D for R() on the second call
; @jump
; @keys 13 09 29 29 1E 2D 35 3E 18 05 46 40 18 17 46 40 18 02 85 46 40 28 39 05 31 16 06 1E 17 46 2C 18 2D 40 28 39 05 31 16 06 1E 02 85 46 2C 40 28 13 09 29 29 1E 2D 35 3E 18 05 46 40 18 17 46 40 18 02 85 46 40 28 39 05 31 16 06 1E 05 46 2E 40 28
; @expect halt
; @expect text 0 "PRINT Q$(1)"
; @expect text 1 "CDE"
; @expect text 2 "CALL 259,R(),M(),Q$()"
; @expect text 3 "PRINT R(3)"
; @expect text 4 "                      9."
; @expect mem 1F00 0102080600 000000 0100030200 0000 02
; @expect mem 1F10 0400080500
        include "g850.inc"
        include "g850mac.inc"
        org     0100h
        jp      main

; ---- CALL 259,numarray(),matrix(),strarray()   (0103h)
handler:
        ld      hl, 1F0Fh
        inc     (hl)            ; count the calls
        call    getr
        ret     c
        push    af
        ld      a, (1F0Fh)
        cp      1
        jr      nz, second
        pop     af
        ld      de, squares     ; fill R(0..4) on the first call only
        ex      de, hl
        ld      bc, 5 * 8
        ldir
        jr      mat
second: pop     af
        ld      ix, 1F10h
        call    report
        ld      ix, (CALLIX)    ; continue after R()
mat:    ld      b, 1            ; M(1,2), numeric
        ld      c, 2
        xor     a
        call    getarr
        ret     c
        ld      ix, 1F00h
        call    report
        ld      de, 5 * 8       ; element (1,2) = 1*3+2 = 5
        add     hl, de
        ex      de, hl
        ld      hl, seven
        ld      bc, 8
        ldir
        ld      ix, (CALLIX)
        ld      b, 1            ; Q$(1)*3
        ld      c, 0
        ld      a, 3
        call    getarr
        ret     c
        ld      ix, 1F08h
        call    report
        ex      de, hl
        ld      hl, texts
        ld      bc, 6           ; "AB",0 and "CDE"
        ldir
        ret

getr:   ld      b, 4            ; R(4), numeric
        ld      c, 0
        xor     a
getarr: RETARRAY                ; once, as a subroutine (313 bytes)
        ret

; store B, C, A, DE at IX (keeps HL)
report: ld      (ix+0), b
        ld      (ix+1), c
        ld      (ix+2), a
        ld      (ix+3), e
        ld      (ix+4), d
        ret

squares: defb   00h, 00h, 00h, 00h, 00h, 00h, 00h, 00h  ; 0
        defb    00h, 00h, 10h, 00h, 00h, 00h, 00h, 00h  ; 1
        defb    00h, 00h, 40h, 00h, 00h, 00h, 00h, 00h  ; 4
        defb    00h, 00h, 90h, 00h, 00h, 00h, 00h, 00h  ; 9
        defb    00h, 10h, 16h, 00h, 00h, 00h, 00h, 00h  ; 16
seven:  defb    00h, 00h, 70h, 00h, 00h, 00h, 00h, 00h  ; 7
texts:  defm    "AB"
        defb    0
        defm    "CDE"

main:   ld      hl, 1F00h
        ld      de, 1F01h
        ld      bc, 1Fh
        ld      (hl), 0
        ldir
        TOBASIC
