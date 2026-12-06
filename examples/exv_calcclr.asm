; Clear the calculator memory M (01:FF70) and the CONST constant (01:FF85).
; RUN-mode manual calculation keeps M at 7998h and the CONST value at 7990h
; (8-byte BCD), the CONST operator at 796Dh. R.CM pressed twice calls FF70:
; zero 7998h-799Fh, clear SYSFLAGS bit 2 (M symbol), redraw the symbols.
; CA (SHIFT+CLS) calls FF85: zero 7990h-7997h and 796Ch-796Dh, clear 796Eh
; bits 3-4 and SYSFLAGS bit 3 (CONST symbol), redraw the symbols.
; @setup w 7998 0000150000000000
; @setup w 7990 0000200000000000
; @setup w 796C 2B2B
; @expect mem 7990 0000000000000000 0000000000000000
; @expect mem 796C 0000
; @expect mem 1F00 00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      hl, SYSFLAGS
        set     2, (hl)                 ; M symbol on
        set     3, (hl)                 ; CONST symbol on
        FAR     V_MEMCLR
        FAR     V_CONSTCLR
        ld      a, (SYSFLAGS)
        and     0Ch
        ld      (1F00h), a              ; both symbol bits cleared
        ret
