; Look ahead in a RAM-disk file with FPEEKC (BB5Fh).
; FPEEKC: B = file number (2 or 3, open for input) -> A = the next byte,
; which is NOT consumed: the next FGETC returns the same byte. At the end
; of the data it returns 1Ah. Errors: Cy = 1, A = driver code (as FGETC).
; It keeps IX and IY and destroys BC, DE, HL.
; The file DATA.DAT holds "AB" + 1Ah, built by hand as in exf_fread.asm.
; @setup w 2019 FC4441544120202020444154000000000032000000000300000000000000000000
; @setup w 203B 41421A00000000000000000000000000 FFFFFFFF
; @setup w 7973 4B204C20
; @setup w 79E1 4D204E20
; @expect mem 7000 41 41 41 42 42 1A 1A 00 3412 7856
        include "g850.inc"
        org     0100h

        ld      hl, name                ; OPEN "DATA.DAT" FOR INPUT AS #2
        ld      b, 2
        ld      c, F_IN
        call    FOPEN
        ret     c
        ld      ix, 1234h
        ld      iy, 5678h
        ld      b, 2
        call    FPEEKC                  ; 'A', not consumed
        ld      (7000h), a
        ld      b, 2
        call    FPEEKC                  ; 'A' again
        ld      (7001h), a
        ld      b, 2
        call    FGETC                   ; 'A', now consumed
        ld      (7002h), a
        ld      b, 2
        call    FPEEKC                  ; 'B'
        ld      (7003h), a
        ld      b, 2
        call    FGETC                   ; 'B'
        ld      (7004h), a
        ld      b, 2
        call    FPEEKC                  ; end: 1Ah
        ld      (7005h), a
        ld      b, 2
        call    FGETC                   ; 1Ah too
        ld      (7006h), a
        ld      a, 0
        rla
        ld      (7007h), a              ; Cy = 0
        ld      (7008h), ix
        ld      (700Ah), iy
        ld      b, 2
        jp      FCLOSE

name:   defm    "DATA    DAT"
