;! provides: rt_mul rt_umul rt_smul rt_dneg_hlde rt_umstar rt_mstar
;! needs:
; Multiplication, 24 bits.
; rt_mul: HL = HL * DE (the low cell). Uses A, BC.
; rt_umul: HL * DE unsigned -> HL = high cell, DE = low cell. Uses A and the alternate
;   registers BC' DE' HL'.
; rt_smul: the same, signed. Uses A, BC and the alternates.
; rt_dneg_hlde: HL:DE = -(HL:DE), HL the high cell. Uses BC.
; rt_umstar, rt_mstar: UM* and M* ( x1 x2 -- d ) on the data stack.
rt_mul:
        push    hl
        pop     bc                      ; BC = multiplicand
        or      a
        sbc     hl, hl
        ld      a, 24
rt_mul_1:
        add     hl, hl
        ex      de, hl
        add     hl, hl                  ; C = next bit of the multiplier, from the top
        ex      de, hl
        jr      nc, rt_mul_2
        add     hl, bc
rt_mul_2:
        dec     a
        jr      nz, rt_mul_1
        ret
rt_umstar:
        ld      de, (ix+0)
        call    rt_umul
        ld      (ix+0), de
        ret
rt_mstar:
        ld      de, (ix+0)
        call    rt_smul
        ld      (ix+0), de
        ret
rt_smul:
        ld      c, 0                    ; bit 0: the product is negative
        push    hl
        add     hl, hl
        pop     hl
        jr      nc, rt_smul_1
        inc     c
        push    de
        ex      de, hl
        or      a
        sbc     hl, hl
        sbc     hl, de
        pop     de
rt_smul_1:
        ex      de, hl
        push    hl
        add     hl, hl
        pop     hl
        jr      nc, rt_smul_2
        inc     c
        push    de
        ex      de, hl
        or      a
        sbc     hl, hl
        sbc     hl, de
        pop     de
rt_smul_2:
        ex      de, hl
        push    bc
        call    rt_umul
        pop     bc
        bit     0, c
        ret     z
rt_dneg_hlde:
        push    hl
        or      a
        sbc     hl, hl
        sbc     hl, de                  ; -low, C = borrow
        ex      de, hl
        pop     bc
        ld      hl, 0
        sbc     hl, bc                  ; -high - borrow
        ret
rt_umul:
        push    hl
        exx
        pop     de                      ; DE' = multiplier
        or      a
        sbc     hl, hl                  ; HL' = high cell of the product
        exx
        or      a
        sbc     hl, hl                  ; HL = low cell, DE = multiplicand
        ld      a, 24
rt_umul_1:
        add     hl, hl
        exx
        adc     hl, hl
        ex      de, hl
        add     hl, hl                  ; C = next bit of the multiplier
        ex      de, hl
        exx
        jr      nc, rt_umul_2
        add     hl, de
        exx
        jr      nc, rt_umul_3
        inc     hl
rt_umul_3:
        exx
rt_umul_2:
        dec     a
        jr      nz, rt_umul_1
        ex      de, hl                  ; DE = low cell
        exx
        push    hl
        exx
        pop     hl                      ; HL = high cell
        ret
