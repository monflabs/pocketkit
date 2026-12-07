;! provides: rt_dtos
;! needs: rt_throw
; D>S: HL = high cell, DE = low cell -> HL = low cell when the double fits
; (-32768 .. 65535), else THROW -11, as in Forth850.
rt_dtos:
        ld      a, h
        or      l
        jr      z, rt_dtos_ok           ; 0 .. 65535
        ld      a, h
        and     l
        inc     a
        jr      nz, rt_dtos_err         ; high cell is not -1
        bit     7, d
        jr      z, rt_dtos_err          ; -65536 .. -32769
rt_dtos_ok:
        ex      de, hl
        ret
rt_dtos_err:
        ld      hl, -11
        jp      rt_throw
