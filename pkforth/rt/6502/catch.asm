;! provides: rt_catch rt_throw rt_handler
;! needs: rt_uncaught rt_execute
; CATCH and THROW. A CATCH frame lives on the processor's stack, under the return address of
; CATCH's caller: the previous handler, X (with the whole data stack in memory), then zfp (the
; frames of recursive words), its high byte last. rt_handler holds S below the newest frame,
; 0 when there is none.

; CATCH ( i*x xt -- j*x 0 | i*x n ): zr0 = xt, the rest at X.
rt_catch:
        lda     zr0                     ; the xt, for rt_execute
        sta     zw
        lda     zr0+1
        sta     zw+1
        lda     rt_handler
        pha
        txa                             ; the data stack without the xt: its TOS at X
        pha
        lda     zfp
        pha
        lda     zfp+1
        pha
        stx     zt
        tsx
        stx     rt_handler
        ldx     zt
        lda     rt_dlo,x                ; the TOS back
        sta     zr0
        lda     rt_dhi,x
        sta     zr0+1
        inx
        jsr     rt_execute              ; run xt
        pla                             ; returned normally: drop the frame
        pla
        pla
        pla
        sta     rt_handler
        dex                             ; result 0
        lda     zr0
        sta     rt_dlo,x
        lda     zr0+1
        sta     rt_dhi,x
        lda     #0
        sta     zr0
        sta     zr0+1
        rts

; THROW: zr0 = n, not 0 (callers test). Does not return.
rt_throw:
        lda     rt_handler
        bne     rt_throw_1
        jmp     rt_uncaught
rt_throw_1:
        tax
        txs
        pla                             ; zfp, X and the previous handler as they were at CATCH
        sta     zfp+1
        pla
        sta     zfp
        pla
        tax
        pla
        sta     rt_handler
        rts                             ; to the caller of CATCH, with n in zr0

rt_handler:
        .byte   0
