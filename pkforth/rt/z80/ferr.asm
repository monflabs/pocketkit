;! provides: rt_fdrange
;! needs: rt_throw
; The exception of F>D: a float that is not an integer of 32 bits.
rt_fdrange:
        ld      hl, -11                 ; result out of range
        jp      rt_throw
