;! provides: rt_uncaught
;! needs: rt_emit rt_exit
; An exception reached the top: show "ERROR n" (silent for -1 ABORT, -2 ABORT" and -56 QUIT,
; as in Forth850) and leave the program. zr0 = n. X is free: the program ends.
rt_uncaught:
        lda     zr0+1
        cmp     #$FF
        bne     rt_uncaught_1
        lda     zr0
        cmp     #$FF
        beq     rt_uncaught_q
        cmp     #$FE
        beq     rt_uncaught_q
        cmp     #$C8
        beq     rt_uncaught_q
rt_uncaught_1:
        ldy     #0
rt_uncaught_2:
        lda     rt_uncaught_msg,y
        beq     rt_uncaught_3
        jsr     rt_emit
        iny
        bne     rt_uncaught_2
rt_uncaught_3:
        lda     zr0+1
        bpl     rt_uncaught_4
        lda     #'-'
        jsr     rt_emit
        sec
        lda     #0
        sbc     zr0
        sta     zr0
        lda     #0
        sbc     zr0+1
        sta     zr0+1
rt_uncaught_4:
        ldy     #0                      ; the digits, on the processor's stack
rt_uncaught_5:
        ldx     #16                     ; zr0 / 10: the quotient in zr0, the remainder in A
        lda     #0
rt_uncaught_6:
        asl     zr0
        rol     zr0+1
        rol     a
        cmp     #10
        bcc     rt_uncaught_7
        sbc     #10
        inc     zr0
rt_uncaught_7:
        dex
        bne     rt_uncaught_6
        clc
        adc     #'0'
        pha
        iny
        lda     zr0
        ora     zr0+1
        bne     rt_uncaught_5
rt_uncaught_8:
        pla
        jsr     rt_emit
        dey
        bne     rt_uncaught_8
        lda     #10
        jsr     rt_emit
rt_uncaught_q:
        jmp     rt_exit
rt_uncaught_msg:
        .byte   "ERROR ",0
