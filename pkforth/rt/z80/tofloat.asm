;! provides: rt_tofloat
;! needs: rt_m_atof
; >FLOAT ( c-addr u -- r true | false ): HL = c-addr, A = u (its low byte, as Forth850).
; Leaves HL = the flag; when true, the float is pushed under the return address (low cell
; first, so that the high cell is on top). From Forth850 v1.4's >FLOAT, (c) 2022 Robert van
; Engelen, BSD 3-Clause.
rt_tofloat:
        call    rt_m_atof               ; [HL .. HL+A-1] -> BCDE, CF = not a number
        ld      hl, 0
        ret     c                       ; false
        pop     hl                      ; return address
        push    de                      ; low cell
        push    bc                      ; high cell
        push    hl
        ld      hl, -1                  ; true
        ret
