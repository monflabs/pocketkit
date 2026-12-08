; Simple BASIC statements callable from machine code: DEGREE RADIAN GRAD WAIT RESTORE.
; Statement handlers take IX = argument text - 1 (tokenised), return Cy +
; ERRCODE, and leave IX on the last character used.
; 02:FF40 DEGREE / FF43 RADIAN / FF46 GRAD: ANGLE (7903h) bits 4-6 = 60h /
;   10h / 30h, other bits kept, then SYMREDRAW (BFE8h) updates the symbols.
; 02:FF49 WAIT: with an argument n (0-65535): GWAIT (79E5h) = n and 79D8h
;   bit 2 cleared; with no argument (":" or 0Dh next): 79D8h bit 2 set
;   (PRINT waits for a key).
; 02:FF82 RESTORE: no argument: DATAPTR (79FEh) = (BASSTART) + 3 (the
;   length byte of the first line); with a line reference: that line (40h if missing). Sets 79D8h bit 1.
; Here: RADIAN, GRAD, DEGREE -> 10h 30h 60h; WAIT 300 -> 2Ch 01h; WAIT -> bit 2; RESTORE.
; @expect mem 1F00 10 30 60 2C 01 01 04
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        FAR     V_RADIANST
        call    angle
        ld      (1F00h), a
        FAR     V_GRADST
        call    angle
        ld      (1F01h), a
        FAR     V_DEGREEST      ; back to the boot default
        call    angle
        ld      (1F02h), a
        ld      ix, w300 - 1
        FAR     V_WAITST
        ret     c
        ld      hl, (GWAIT)
        ld      (1F03h), hl
        ld      ix, none - 1
        FAR     V_WAITST        ; plain WAIT
        ld      hl, 79D8h
        ld      a, (hl)
        and     04h
        ld      (1F06h), a      ; 04h: bit 2 set
        res     2, (hl)         ; undo: no key wait, WAIT 0
        ld      hl, 0
        ld      (GWAIT), hl
        ld      ix, none - 1
        FAR     V_RESTOREST
        ld      hl, (BASSTART)
        inc     hl
        inc     hl
        inc     hl
        ld      de, (DATAPTR)
        or      a
        sbc     hl, de
        ld      a, 1
        jr      z, same
        xor     a
same:   ld      (1F05h), a      ; 1 = DATAPTR is BASSTART + 3
        ret

angle:  ld      a, (ANGLE)
        and     70h
        ret

w300:   defm    "300"
none:   defb    0Dh
