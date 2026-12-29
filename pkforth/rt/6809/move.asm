;! provides: rt_move rt_cmove rt_cmoveup rt_fill
;! needs:
; MOVE CMOVE CMOVE> ( src dst u -- ), FILL ( addr u char -- ). MOVE copies four bytes at a time
; when the parts do not overlap, with PULU, U reading the source.
rt_move:
        std     z1
        ldd     ,u
        subd    2,u                     ; dst - src, below u: the copy must start from the end
        cmpd    z1
        blo     rt_cmoveup_0
;! size
        bra     rt_cmove_0
;! end
;! speed
        ldy     ,u
        ldx     2,u
        leau    4,u
        stu     z2
        tfr     x,u
        ldd     z1                      ; u / 4, in two counters: the high one is 1 more when the
        lsra                            ; low one is not 0
        rorb
        lsra
        rorb
        tstb
        beq     rt_move_1
        inca
rt_move_1:
        std     z3
        beq     rt_move_3
rt_move_2:
        pulu    d,x
        std     ,y
        stx     2,y
        leay    4,y
        dec     z3+1
        bne     rt_move_2
        dec     z3
        bne     rt_move_2
rt_move_3:
        ldb     z1+1                    ; the last bytes
        andb    #3
        beq     rt_move_5
rt_move_4:
        lda     ,u+
        sta     ,y+
        decb
        bne     rt_move_4
rt_move_5:
        ldu     z2
        pulu    d
        rts
;! end

rt_cmove:
        std     z1
rt_cmove_0:
        ldy     ,u
        ldx     2,u
        bsr     rt_move_n
        beq     rt_cmove_2
rt_cmove_1:
        lda     ,x+
        sta     ,y+
        dec     z1+1
        bne     rt_cmove_1
        dec     z1
        bne     rt_cmove_1
rt_cmove_2:
        leau    4,u
        pulu    d
        rts

rt_cmoveup:
        std     z1
rt_cmoveup_0:
        ldd     ,u
        addd    z1
        tfr     d,y
        ldd     2,u
        addd    z1
        tfr     d,x
        bsr     rt_move_n
        beq     rt_cmove_2
rt_cmoveup_1:
        lda     ,-x
        sta     ,-y
        dec     z1+1
        bne     rt_cmoveup_1
        dec     z1
        bne     rt_cmoveup_1
        bra     rt_cmove_2

; the count z1 as two counters: the high one is 1 more when the low one is not 0. Z: it is 0
rt_move_n:
        ldd     z1
        tstb
        beq     rt_move_n1
        inca
rt_move_n1:
        std     z1
        rts

rt_fill:
        tfr     b,a
        std     z1
        pulu    d,x                     ; D = u, X = addr
;! speed
        lsra                            ; the odd byte, then the cells
        rorb
        std     z2
        ldd     z1
        bcc     rt_fill_1
        sta     ,x+
rt_fill_1:
        ldy     z2
        beq     rt_fill_3
rt_fill_2:
        std     ,x++
        leay    -1,y
        bne     rt_fill_2
rt_fill_3:
;! end
;! size
        tfr     d,y
        ldd     z1
        leay    ,y
        beq     rt_fill_3
rt_fill_2:
        sta     ,x+
        leay    -1,y
        bne     rt_fill_2
rt_fill_3:
;! end
        pulu    d
        rts
