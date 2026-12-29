;! provides: rt_uncaught
;! needs: rt_emit rt_exit rt_udiv
; An exception reached the top: show "ERROR n" (silent for -1 ABORT, -2 ABORT" and
; -56 QUIT, as in Forth850) and leave the program. D = n.
rt_uncaught:
        cmpd    #-1
        beq     rt_uncaught_q
        cmpd    #-2
        beq     rt_uncaught_q
        cmpd    #-56
        beq     rt_uncaught_q
        std     z2
        ldx     #rt_uncaught_msg
        lda     #6
rt_uncaught_1:
        ldb     ,x+
        bsr     rt_emit
        deca
        bne     rt_uncaught_1
        ldd     #0
        tst     z2
        bpl     rt_uncaught_2
        subd    z2
        std     z2
        ldb     #45                     ; -
        bsr     rt_emit
rt_uncaught_2:
        ldd     #10
        std     z3
        clr     z4
rt_uncaught_3:
        bsr     rt_udiv
        pshs    b                       ; a digit
        inc     z4
        ldd     z2
        bne     rt_uncaught_3
rt_uncaught_4:
        puls    b
        addb    #48
        bsr     rt_emit
        dec     z4
        bne     rt_uncaught_4
        ldb     #10
        bsr     rt_emit
rt_uncaught_q:
        bra     rt_exit
rt_uncaught_msg: fcc "ERROR "
