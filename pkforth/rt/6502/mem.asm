;! provides: rt_fetch rt_store rt_cstore rt_2fetch rt_2store rt_pstore rt_on rt_off rt_count
;! needs:
; Memory: cells low byte first. The address is the TOS, in zr0, reached as (zr0),Y.

; @ ( addr -- x )
rt_fetch:
        ldy     #0
        lda     (zr0),y
        sta     zw
        iny
        lda     (zr0),y
        sta     zr0+1
        lda     zw
        sta     zr0
        rts

; ! ( x addr -- )
rt_store:
        ldy     #0
        lda     rt_dlo,x
        sta     (zr0),y
        iny
        lda     rt_dhi,x
        sta     (zr0),y
        inx
        jmp     rt_pop

; C! ( c addr -- )
rt_cstore:
        ldy     #0
        lda     rt_dlo,x
        sta     (zr0),y
        inx
; the TOS popped from the stack
rt_pop:
        lda     rt_dlo,x
        sta     zr0
        lda     rt_dhi,x
        sta     zr0+1
        inx
        rts

; 2@ ( addr -- x1 x2 ): x2 at addr, x1 at addr+2
rt_2fetch:
        dex
        ldy     #2
        lda     (zr0),y
        sta     rt_dlo,x
        iny
        lda     (zr0),y
        sta     rt_dhi,x
        jmp     rt_fetch

; 2! ( x1 x2 addr -- )
rt_2store:
        ldy     #0
        lda     rt_dlo,x
        sta     (zr0),y
        iny
        lda     rt_dhi,x
        sta     (zr0),y
        iny
        lda     rt_dlo+1,x
        sta     (zr0),y
        iny
        lda     rt_dhi+1,x
        sta     (zr0),y
        inx
        inx
        jmp     rt_pop

; +! ( n addr -- )
rt_pstore:
        ldy     #0
        clc
        lda     (zr0),y
        adc     rt_dlo,x
        sta     (zr0),y
        iny
        lda     (zr0),y
        adc     rt_dhi,x
        sta     (zr0),y
        inx
        jmp     rt_pop

; ON OFF ( addr -- )
rt_on:
        lda     #$FF
        bne     rt_off_1
rt_off:
        lda     #0
rt_off_1:
        ldy     #0
        sta     (zr0),y
        iny
        sta     (zr0),y
        jmp     rt_pop

; COUNT ( addr -- addr+1 u )
rt_count:
        ldy     #0
        lda     (zr0),y
        sta     zw
        inc     zr0
        bne     rt_count_1
        inc     zr0+1
rt_count_1:
        dex
        lda     zr0
        sta     rt_dlo,x
        lda     zr0+1
        sta     rt_dhi,x
        lda     zw
        sta     zr0
        sty     zr0+1
        rts
