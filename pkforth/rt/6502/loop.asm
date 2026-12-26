;! provides: rt_ploop
;! needs:
; +LOOP ( n -- ): zw = the address of the loop's index, its limit 2 bytes after it (low bytes
; first). The loop is over when the index crosses the boundary between limit-1 and limit:
; with v = (index - limit) XOR 8000h, when v + n overflows. Returns Z set when it is over,
; with the TOS popped.
rt_ploop:
        ldy     #0
        sec
        lda     (zw),y
        ldy     #2
        sbc     (zw),y
        sta     zt
        ldy     #1
        lda     (zw),y
        ldy     #3
        sbc     (zw),y
        eor     #$80
        sta     zt+1                    ; v
        ldy     #0
        clc
        lda     (zw),y
        adc     zr0
        sta     (zw),y
        iny
        lda     (zw),y
        adc     zr0+1
        sta     (zw),y                  ; index + n
        clc
        lda     zt
        adc     zr0
        lda     zt+1
        adc     zr0+1                   ; V: crossed
        lda     rt_dlo,x                ; the TOS popped: LDA and INX keep V
        sta     zr0
        lda     rt_dhi,x
        sta     zr0+1
        inx
        bvs     rt_ploop_1
        lda     #1                      ; Z = 0: again
        rts
rt_ploop_1:
        lda     #0                      ; Z = 1: over
        rts
