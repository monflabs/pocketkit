; Read a RAM-disk data file back.
; The @setup lines build the file by hand, which also documents the layout:
; header at 2019h (first DAT file = (77B9h)), capacity 16, 12 bytes used
; ("HELLO WORLD" + 1Ah), then the TEXT/BASIC markers moved up behind it.
; FOPEN mode 1 (input); FLOF (BC31h) -> HL = free bytes (input: capacity -
; used; output: room left); FEOF (BC2Bh) -> A = FFh at the end, else 0;
; FGETC (BC19h) -> A = next byte (1Ah at the end, not consumed).
; The file control block of #2 is at 77BBh: +0 name, +0Bh mode,
; +0Ch header address, +0Fh last byte address, +12h current position.
; @setup w 2019 FC4441544120202020444154000000000032000000000C0000000000000000000000
; @setup w 203B 48454C4C4F20574F524C441A00000000 FFFFFFFF
; @setup w 7973 4B204C20
; @setup w 79E1 4D204E20
; @expect text 0 "HELLO WORLD"
; @expect mem 7000 0400 1A 01
; @expect mem 7010 4441544120202020444154 01 1920 00 4A20 00 3B20
; @expect mem 7030 00 00
; @expect reg cy 0
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR
        ld      hl, name                ; OPEN "DATA.DAT" FOR INPUT AS #2
        ld      b, 2
        ld      c, F_IN
        call    FOPEN
        ret     c
        ld      hl, FCB2                ; keep a copy of the control block
        ld      de, 7010h
        ld      bc, 20
        ldir
        ld      b, 2
        call    FLOF
        ld      (7000h), hl
        ld      de, 0000h               ; row 0, column 0
next:   push    de
        ld      b, 2
        call    FEOF
        pop     de
        or      a
        jr      nz, done                ; A = FFh: end of file
        push    de
        ld      b, 2
        call    FGETC
        pop     de
        ret     c
        push    de
        call    PUTCHR
        pop     de
        inc     e
        jr      next
done:   push    de
        ld      b, 2
        call    FGETC                   ; at the end FGETC returns 1Ah
        ld      (7002h), a
        ld      a, (IOFLAGS)            ; bit 6 = #2 open
        rlca
        rlca
        and     1
        ld      (7003h), a
        ld      b, 2
        call    FCLOSE
        pop     de
        ret     c
        ld      a, (IOFLAGS)
        ld      (7030h), a
        ld      a, (2019h+F_OPEN)       ; open mode in the header: cleared
        ld      (7031h), a
        ret

name:   defm    "DATA    DAT"
