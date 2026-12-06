; Which characters may appear in a RAM-disk file name? ISFNCHR (BD60h):
; A = character -> Cy = 0 valid, Cy = 1 invalid.  A and all other
; registers are kept (only the flags change).
; This program tests all 256 codes and builds a bitmap at 1F00h-1F1Fh
; (bit n of byte k = code 8k+n, 1 = valid), then shows the valid ASCII
; characters on the screen.  Valid: 0-9 A-Z a-z # $ % & ' ( ) - @ ^ _ { }
; and the kana codes A1h-DFh.  Not valid: space ! " * + , . / : ; < = > ?
; [ \ ] ` | ~ and the other codes.  Note: lower case IS accepted here
; (60h "`" and 7Ch "|" are not, despite being near the accepted ranges).
; Byte 1F20h = A after the last call (FFh: kept).
; @expect mem 1F00 00000000F823FF03FFFFFFC7FEFFFF2F
; @expect mem 1F10 00000000FEFFFFFFFFFFFFFF00000000
; @expect mem 1F20 FF
; @expect text 0 "#$%&'()-0123456789@ABCDE"
; @expect text 1 "FGHIJKLMNOPQRSTUVWXYZ^_a"
; @expect text 2 "bcdefghijklmnopqrstuvwxy"
; @expect text 3 "z{}"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        CLRSCR
        ld      hl, 1F00h               ; clear the bitmap
        ld      b, 32
clr:    ld      (hl), 0
        inc     hl
        djnz    clr

        ld      de, 0000h               ; screen position
        xor     a                       ; code 0..255
loop:   call    ISFNCHR
        jr      c, next                 ; invalid
        push    af
        call    setbit
        pop     af
        cp      80h
        jr      nc, next                ; print ASCII only
        push    af
        push    de
        call    PUTCHR
        pop     de
        pop     af
        inc     e                       ; next column,
        bit     3, e
        jr      z, next
        bit     4, e
        jr      z, next                 ; E < 24
        ld      e, 0                    ; wrap to the next row
        inc     d
next:   ld      (1F20h), a              ; A kept by ISFNCHR
        inc     a
        jr      nz, loop
        ret

; setbit: set bit (A AND 7) of byte 1F00h + A/8
setbit: push    de
        ld      e, a
        rrca
        rrca
        rrca
        and     1Fh
        ld      l, a
        ld      h, 1Fh                  ; HL = 1F00h + A/8
        ld      a, e
        and     7
        ld      b, a
        ld      a, 1
        jr      z, have
shift:  add     a, a
        djnz    shift
have:   or      (hl)
        ld      (hl), a
        pop     de
        ret
