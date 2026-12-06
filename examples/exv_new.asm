; NEW statement handler (01:FFA3) called from machine code.
; IX = argument text - 1; NEW takes no argument (anything but 0Dh -> error 10h).
; It works only in PRO mode (7902h bit 5), else Cy = 1, ERRCODE = 12h. With a
; password set (79D9h bit 4) it returns Cy = 0 and deletes nothing.
; Otherwise: (BASSTART) = FF FF, BASEND = BASSTART + 1, 79FEh = BASEND + 2,
; variables cleared (CLRVARS), CLRRUNFL, IORESET.
; Setup: a one-line program "10 A" at 201Ch (BASSTART = 201Bh in user.ram).
; @setup w 201C 000A02410DFF
; @setup w 79E3 2120
; @expect mem 1F00 12
; @expect mem 201B FF FF
; @expect mem 79E3 1C20
; @expect reg cy 0
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, args-1
        FAR     V_NEWST                 ; RUN mode: error 12h
        ld      a, (ERRCODE)
        ld      (1F00h), a
        ld      hl, MODEFLAGS
        ld      a, (hl)
        push    af
        ld      (hl), 20h               ; pretend PRO mode
        ld      ix, args-1
        FAR     V_NEWST
        pop     de
        ld      a, d
        ld      (MODEFLAGS), a             ; back to RUN mode
        ret

args:   defb    0Dh
