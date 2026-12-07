;! provides: rt_umstar rt_mstar
;! needs: rt_dneg
; UM*: DE:HL = HL * DE unsigned (DE = high cell). Keeps IX. Uses A, BC.
; Algorithm from Forth850 v1.4 (UM*), (c) 2022 Robert van Engelen, BSD 3-Clause.
rt_umstar:
        ld      b, h
        ld      c, l                    ; BC = u1
        xor     a
        ld      l, a
        ld      h, a                    ; HL = 0, CF = 0
        ld      a, 17
rt_umstar_1:
        rr      h
        rr      l
        rr      d
        rr      e                       ; (CF + HL:DE) >> 1
        jr      nc, rt_umstar_2
        add     hl, bc
rt_umstar_2:
        dec     a
        jp      nz, rt_umstar_1
        ex      de, hl                  ; DE = high, HL = low
        ret

; M*: DE:HL = HL * DE signed.
rt_mstar:
        ld      a, h
        xor     d
        push    af                      ; sign of the result
        bit     7, h
        jr      z, rt_mstar_1
        xor     a
        sub     l
        ld      l, a
        sbc     a, a
        sub     h
        ld      h, a
rt_mstar_1:
        bit     7, d
        jr      z, rt_mstar_2
        xor     a
        sub     e
        ld      e, a
        sbc     a, a
        sub     d
        ld      d, a
rt_mstar_2:
        call    rt_umstar
        pop     af
        ret     p
        jp      rt_dneg
