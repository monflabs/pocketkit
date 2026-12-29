;! provides: rt_dtos
;! needs: rt_throw
; D>S: the double (D high, ,U low) must fit in a cell, signed or unsigned
; (-32768 .. 65535), else THROW -11, as in Forth850.
rt_dtos:
        pulu    x
        subd    #0
        beq     rt_dtos_ok              ; 0 .. 65535
        addd    #1
        bne     rt_dtos_err             ; the high cell is not -1
        cmpx    #0
        bpl     rt_dtos_err
rt_dtos_ok:
        tfr     x,d
        rts
rt_dtos_err:
        ldd     #-11
        bra     rt_throw
