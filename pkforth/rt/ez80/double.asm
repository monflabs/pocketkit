;! provides: rt_dnegate rt_dtos rt_mplus rt_deq rt_dlt rt_dult rt_d2slash
;! needs: rt_dneg_hlde rt_throw
; Doubles on the data stack: the high cell on top (HL), the low cell at (IX+0).
rt_dnegate:
        ld      de, (ix+0)
        call    rt_dneg_hlde
        ld      (ix+0), de
        ret
; D>S: the double must fit in a cell, signed or unsigned (-8388608 .. 16777215), else
; THROW -11, as in Forth850.
rt_dtos:
        ld      de, (ix+0)
        lea     ix, ix+3
        ld      bc, 0
        or      a
        adc     hl, bc
        jr      z, rt_dtos_ok           ; 0 .. 16777215
        inc     hl
        or      a
        adc     hl, bc
        jr      nz, rt_dtos_err         ; the high cell is not -1
        ex      de, hl
        push    hl
        add     hl, hl
        pop     hl
        ret     c                       ; -8388608 .. -1
        jr      rt_dtos_err
rt_dtos_ok:
        ex      de, hl
        ret
rt_dtos_err:
        ld      hl, -11
        jp      rt_throw
; M+ ( d n -- d )
rt_mplus:
        ex      de, hl
        push    de
        ex      de, hl
        add     hl, hl
        sbc     hl, hl                  ; the high cell of n
        ex      (sp), hl                ; HL = n
        ld      de, (ix+3)
        add     hl, de
        ld      (ix+3), hl
        pop     de
        ld      hl, (ix+0)
        adc     hl, de
        lea     ix, ix+3
        ret
; D= DU< D< ( d1 d2 -- flag ): HL = hi2, (IX+0) = lo2, (IX+3) = hi1, (IX+6) = lo1
rt_deq:
        ld      de, (ix+3)
        or      a
        sbc     hl, de
        jr      nz, rt_deq_f
        ld      hl, (ix+6)
        ld      de, (ix+0)
        or      a
        sbc     hl, de
        jr      nz, rt_deq_f
        ld      hl, -1
        lea     ix, ix+9
        ret
rt_deq_f:
        ld      hl, 0
        lea     ix, ix+9
        ret
rt_dlt:
        ld      bc, 800000h             ; signed order onto unsigned: + 2^23 to the high cells
        add     hl, bc
        push    hl
        ld      hl, (ix+3)
        add     hl, bc
        ld      (ix+3), hl
        pop     hl
rt_dult:
        ex      de, hl
        ld      hl, (ix+6)
        ld      bc, (ix+0)
        or      a
        sbc     hl, bc
        ld      hl, (ix+3)
        sbc     hl, de
        sbc     hl, hl
        lea     ix, ix+9
        ret
; D2/
rt_d2slash:
        push    hl
        ld      iy, 0
        add     iy, sp
        sra     (iy+2)
        rr      (iy+1)
        rr      (iy+0)
        pop     hl
        rr      (ix+2)
        rr      (ix+1)
        rr      (ix+0)
        ret
