;! provides: rt_mul rt_umul rt_smul rt_dneg_hlde rt_umstar rt_mstar
;! needs:
; Multiplication, 24 bits.
; The products of bytes are MLT's. The operands' top bytes are reached in memory, under the
; data stack (IX-1 and below).
; With --size, loops of shifts and additions, shorter, in their place.
; rt_mul: HL = HL * DE (the low cell). Uses A, DE.
; rt_umul: HL * DE unsigned -> HL = high cell, DE = low cell. Uses A, BC.
; rt_smul: the same, signed. Uses A, BC.
; rt_dneg_hlde: HL:DE = -(HL:DE), HL the high cell. Uses BC.
; rt_umstar, rt_mstar: UM* and M* ( x1 x2 -- d ) on the data stack.
;! speed
rt_mul:
        push    bc
        ld      (ix-3), hl              ; a, and b below it: the memory under the data stack
        ld      (ix-6), de
        ld      b, (ix-1)               ; the product's top byte: a2*b0 + a0*b2 + a1*b1
        ld      c, e
        mlt     bc
        ld      a, c
        ld      b, (ix-4)
        ld      c, l
        mlt     bc
        add     a, c
        ld      b, h
        ld      c, d
        mlt     bc
        add     a, c
        ld      b, h                    ; the middle: a1*b0 + a0*b1
        ld      c, e
        mlt     bc
        ld      h, d
        ld      d, l
        mlt     hl
        mlt     de                      ; the low bytes: a0*b0
        add     hl, bc
        ld      b, a
        ld      a, d
        add     a, l
        ld      d, a
        ld      a, b
        adc     a, h
        ld      (ix-3), de
        ld      (ix-1), a
        ld      hl, (ix-3)
        pop     bc
        ret
;! size
rt_mul:
        push    bc
        push    hl
        pop     bc                      ; BC = multiplicand
        ld      a, 24                   ; (what HL holds is shifted out)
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
        pop     bc
        ret
;! end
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
;! speed
rt_umul:
        ld      (ix-3), hl              ; a at IX-3, b at IX-12; a byte that is 0 at IX-6, above
        ld      (ix-12), de             ; the sum's three at IX-9
        ld      bc, 0
        ld      (ix-6), c
        ld      b, l                    ; a0*b0
        ld      c, e
        mlt     bc
        push    bc
        pop     hl
        ld      (ix-9), hl
        ld      e, l
        ld      hl, (ix-8)              ; the sum >> 8
        ld      b, (ix-3)
        ld      c, (ix-11)
        mlt     bc
        add     hl, bc
        ld      b, (ix-2)
        ld      c, (ix-12)
        mlt     bc
        add     hl, bc
        ld      (ix-9), hl
        ld      d, l
        ld      hl, (ix-8)              ; the sum >> 8
        ld      (ix-15), de             ; the product's low 16 bits
        ld      b, (ix-3)
        ld      c, (ix-10)
        mlt     bc
        add     hl, bc
        ld      b, (ix-2)
        ld      c, (ix-11)
        mlt     bc
        add     hl, bc
        ld      b, (ix-1)
        ld      c, (ix-12)
        mlt     bc
        add     hl, bc
        ld      (ix-9), hl
        ld      (ix-13), l
        ld      hl, (ix-8)              ; the sum >> 8
        ld      b, (ix-2)
        ld      c, (ix-10)
        mlt     bc
        add     hl, bc
        ld      b, (ix-1)
        ld      c, (ix-11)
        mlt     bc
        add     hl, bc
        ld      e, l                    ; the high cell's low byte
        ld      (ix-9), hl
        ld      hl, (ix-8)
        ld      b, (ix-1)
        ld      c, (ix-10)
        mlt     bc
        add     hl, bc
        ld      (ix-8), hl              ; HL << 8 + E
        ld      (ix-9), e
        ld      hl, (ix-9)
        ld      de, (ix-15)
        ret
;! size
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
;! end
