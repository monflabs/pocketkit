;! provides: rt_uncaught
;! needs: rt_emit rt_exit rt_umdiv
; An exception reached the top: show "ERROR n" (silent for -1 ABORT, -2 ABORT" and
; -56 QUIT, as in Forth850) and leave the program. DE = n.
rt_uncaught:
        ld      a, d
        inc     a
        jr      nz, rt_uncaught_0       ; not in -256..-1
        ld      a, e
        cp      0FFh                    ; -1
        jr      z, rt_uncaught_q
        cp      0FEh                    ; -2
        jr      z, rt_uncaught_q
        cp      0C8h                    ; -56
        jr      z, rt_uncaught_q
rt_uncaught_0:
        push    de
        ld      hl, rt_uncaught_msg
rt_uncaught_1:
        ld      a, (hl)
        or      a
        jr      z, rt_uncaught_2
        call    rt_emit
        inc     hl
        jr      rt_uncaught_1
rt_uncaught_2:
        pop     hl                      ; n
        bit     7, h
        jr      z, rt_uncaught_3
        ld      a, '-'
        call    rt_emit
        xor     a
        sub     l
        ld      l, a
        sbc     a, a
        sub     h
        ld      h, a
rt_uncaught_3:
        ld      b, 0                    ; digits pushed
rt_uncaught_4:
        push    bc
        ld      de, 10
        ld      b, h
        ld      c, l
        ld      hl, 0
        call    rt_umdiv                ; BC = n / 10, HL = n mod 10
        ld      a, l
        add     a, '0'
        ld      h, b
        ld      l, c
        pop     bc
        push    af
        inc     b
        ld      a, h
        or      l
        jr      nz, rt_uncaught_4
rt_uncaught_5:
        pop     af
        call    rt_emit
        djnz    rt_uncaught_5
        ld      a, 0Ah
        call    rt_emit
rt_uncaught_q:
        jp      rt_exit
rt_uncaught_msg:
        defm    "ERROR "
        defb    0
