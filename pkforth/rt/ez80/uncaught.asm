;! provides: rt_uncaught
;! needs: rt_emit rt_exit rt_udiv
; An exception reached the top: show "ERROR n" (silent for -1 ABORT, -2 ABORT" and
; -56 QUIT, as in Forth850) and leave the program. DE = n.
rt_uncaught:
        ex      de, hl
        ld      de, -1
        or      a
        sbc     hl, de
        jr      z, rt_uncaught_q
        add     hl, de                  ; n again
        ld      de, -2
        or      a
        sbc     hl, de
        jr      z, rt_uncaught_q
        add     hl, de
        ld      de, -56
        or      a
        sbc     hl, de
        jr      z, rt_uncaught_q
        add     hl, de
        push    hl
        ld      de, rt_uncaught_msg
rt_uncaught_1:
        ld      a, (de)
        or      a
        jr      z, rt_uncaught_2
        call    rt_emit
        inc     de
        jr      rt_uncaught_1
rt_uncaught_2:
        pop     hl
        push    hl
        add     hl, hl
        pop     hl
        jr      nc, rt_uncaught_3
        ld      a, '-'
        call    rt_emit
        ex      de, hl
        or      a
        sbc     hl, hl
        sbc     hl, de
rt_uncaught_3:
        ld      b, 0                    ; digits pushed
rt_uncaught_4:
        push    bc
        push    hl
        pop     iy
        or      a
        sbc     hl, hl
        ld      de, 10
        call    rt_udiv                 ; IY = n / 10, HL = n mod 10
        ld      a, l
        add     a, '0'
        pop     bc
        push    af
        inc     b
        push    iy
        pop     hl
        ld      de, 0
        or      a
        adc     hl, de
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
