;! provides: rt_frange rt_fdivzero rt_fdrange
;! needs: rt_throw
; The exceptions of the floating-point words, with Forth850's codes.
rt_frange:
        ld      hl, -43                 ; floating-point result out of range
        jp      rt_throw
rt_fdivzero:
        ld      hl, -42                 ; floating-point divide by zero
        jp      rt_throw
rt_fdrange:
        ld      hl, -11                 ; result out of range (F>D)
        jp      rt_throw
