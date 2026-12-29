;! provides: rt_lshift rt_rshift
;! needs:
; LSHIFT RSHIFT: D = X shifted by D bits, 0 from 16 up. Keep Y.
rt_lshift:
        cmpd    #16
        bhs     rt_shift_0
        exg     d,x                     ; the value in D, the count in X
        cmpx    #8
        blo     rt_lshift_1
        tfr     b,a                     ; a byte at once
        clrb
        leax    -8,x
rt_lshift_1:
        leax    ,x
        beq     rt_lshift_3
rt_lshift_2:
        aslb
        rola
        leax    -1,x
        bne     rt_lshift_2
rt_lshift_3:
        rts
rt_shift_0:
        ldd     #0
        rts

rt_rshift:
        cmpd    #16
        bhs     rt_shift_0
        exg     d,x
        cmpx    #8
        blo     rt_rshift_1
        tfr     a,b
        clra
        leax    -8,x
rt_rshift_1:
        leax    ,x
        beq     rt_rshift_3
rt_rshift_2:
        lsra
        rorb
        leax    -1,x
        bne     rt_rshift_2
rt_rshift_3:
        rts
