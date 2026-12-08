;! provides: rt_represent
;! needs: rt_m_ftoa
; REPRESENT ( r c-addr u -- n flag true ): BCDE = r, HL = c-addr, A = u (its low byte, as
; Forth850). Writes the digits, then pushes n (the decimal exponent + 1) and the flag
; (true if r is negative) under the return address, and leaves HL = true.
; From Forth850 v1.4's REPRESENT, (c) 2022 Robert van Engelen, BSD 3-Clause.
rt_represent:
        call    rt_m_ftoa               ; digits at HL, E = exponent, D bit 7 = sign
        rl      d
        sbc     a, a
        ld      h, a
        ld      l, a                    ; flag
        inc     e                       ; exponent + 1
        ld      a, e
        rla
        sbc     a, a
        ld      d, a                    ; DE = n, sign-extended
        pop     bc                      ; return address
        push    de                      ; n
        push    hl                      ; flag
        push    bc
        ld      hl, -1                  ; true
        ret
