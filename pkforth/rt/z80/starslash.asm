;! provides: rt_starslash
;! needs: rt_mstar rt_smrem
; */ and */MOD: HL * DE / BC with a double-cell intermediate product, rounded toward zero.
; Out: BC = quotient, HL = remainder. Keeps IX.
rt_starslash:
        push    bc
        call    rt_mstar                ; DE:HL = HL * DE
        ld      b, h
        ld      c, l
        ex      de, hl                  ; HL:BC = product
        pop     de                      ; divisor
        jp      rt_smrem
