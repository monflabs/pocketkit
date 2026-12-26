;! provides: rt_cmove rt_cmoveup rt_move rt_fill
;! needs: rt_pop
; MOVE CMOVE CMOVE> ( src dst u -- ), FILL ( addr u char -- ), a page at a time through Y:
; zw the source, zw+2 the destination, the count in zr0.

; zw = src, zw+2 = dst, both popped
rt_move_a:
        lda     rt_dlo+1,x
        sta     zw
        lda     rt_dhi+1,x
        sta     zw+1
        lda     rt_dlo,x
        sta     zw+2
        lda     rt_dhi,x
        sta     zw+3
        inx
        inx
        rts

; CMOVE: from the first byte up
rt_cmove:
        jsr     rt_move_a
rt_cmove_0:
        ldy     #0
        lda     zr0+1                   ; whole pages
        beq     rt_cmove_2
rt_cmove_1:
        lda     (zw),y
        sta     (zw+2),y
        iny
        bne     rt_cmove_1
        inc     zw+1
        inc     zw+3
        dec     zr0+1
        bne     rt_cmove_1
rt_cmove_2:
        cpy     zr0                     ; the rest
        beq     rt_cmove_3
        lda     (zw),y
        sta     (zw+2),y
        iny
        bne     rt_cmove_2
rt_cmove_3:
        jmp     rt_pop

; CMOVE>: from the last byte down: the part of a page at the top first, then whole pages
rt_cmoveup:
        jsr     rt_move_a
rt_cmoveup_0:
        clc                             ; the pointers to the top part's page
        lda     zw+1
        adc     zr0+1
        sta     zw+1
        clc
        lda     zw+3
        adc     zr0+1
        sta     zw+3
        ldy     zr0
        beq     rt_cmoveup_2
rt_cmoveup_1:
        dey
        lda     (zw),y
        sta     (zw+2),y
        tya
        bne     rt_cmoveup_1
rt_cmoveup_2:
        lda     zr0+1
        beq     rt_cmove_3
        dec     zw+1
        dec     zw+3
        ldy     #0
rt_cmoveup_3:
        dey
        lda     (zw),y
        sta     (zw+2),y
        tya
        bne     rt_cmoveup_3
        dec     zr0+1
        jmp     rt_cmoveup_2

; MOVE: up when the destination is above the source, else down
rt_move:
        jsr     rt_move_a
        lda     zw
        cmp     zw+2
        lda     zw+1
        sbc     zw+3
        bcc     rt_cmoveup_0
        jmp     rt_cmove_0

; FILL ( addr u char -- )
rt_fill:
        lda     rt_dlo+1,x
        sta     zw
        lda     rt_dhi+1,x
        sta     zw+1
        lda     rt_dlo,x
        sta     zw+2
        lda     rt_dhi,x
        sta     zw+3
        inx
        inx
        stx     zw+4                    ; X counts the pages, then comes back
        lda     zr0
        ldy     #0
        ldx     zw+3
        beq     rt_fill_2
rt_fill_1:
        sta     (zw),y
        iny
        bne     rt_fill_1
        inc     zw+1
        dex
        bne     rt_fill_1
rt_fill_2:
        cpy     zw+2
        beq     rt_fill_3
        sta     (zw),y
        iny
        bne     rt_fill_2
rt_fill_3:
        ldx     zw+4
        jmp     rt_pop
